/* Desktop debugger. Only explicit commands can mutate the paused machine. */
#ifndef ARS_ANDROID
#include "statesav.h"
#include <stdarg.h>
#include <ctype.h>
#include <strings.h>

static int console_requested;
static char console_lines[6][128],console_history[16][64];
static int console_count,watch_count,watch_addr[4];

static int console_toggle(const SDL_KeyboardEvent *key)
{
    return !(key->keysym.mod&(KMOD_CTRL|KMOD_GUI|KMOD_ALT)) &&
        (key->keysym.sym==SDLK_BACKQUOTE || key->keysym.scancode==SDL_SCANCODE_GRAVE);
}

static void console_print(const char *format,...)
{
    memmove(console_lines,console_lines+1,5*sizeof console_lines[0]);
    va_list ap;
    va_start(ap,format);
    vsnprintf(console_lines[5],sizeof console_lines[5],format,ap);
    va_end(ap);
}

static int console_number(const char *arg,int limit)
{
    int base=10;
    if (*arg=='$') { base=16; arg++; }
    else if (!strncasecmp(arg,"0x",2)) { base=16; arg+=2; }
    if (!isxdigit((unsigned char)*arg)) return -1;
    char *end;
    long n=strtol(arg,&end,base);
    return *end || n<0 || n>limit ? -1 : (int)n;
}

static int console_state(const char *slot,int save)
{
    const char *dir=getenv("ARS_STATES");
    char path[FILENAME_MAX];
    if (!dir || !*slot || strlen(slot)>32 || strspn(slot,
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(slot) ||
        snprintf(path,sizeof path,"%s/%s.a8s",dir,slot)>=(int)sizeof path) return 0;
    if (!save) return StateSav_ReadAtariState(path,"rb");
    char tmp[FILENAME_MAX];
    if (snprintf(tmp,sizeof tmp,"%s.XXXXXX",path)>=(int)sizeof tmp) return 0;
    int fd=mkstemp(tmp);
    if (fd<0) return 0;
    close(fd);
    /* The Mac launcher stages a temporary cart. Keep the current, digest-matched
       cartridge on restore instead of reopening a stale path. */
    char first=CARTRIDGE_main.filename[0];
    CARTRIDGE_main.filename[0]=0;
    int ok=StateSav_SaveAtariState(tmp,"wb",TRUE);
    CARTRIDGE_main.filename[0]=first;
    if (ok && rename(tmp,path)==0) return 1;
    unlink(tmp);
    return 0;
}

static void console_watch(SDL_Renderer *renderer)
{
    if (!watch_count) return;
    char line[96]="";
    for (int i=0;i<watch_count;i++) {
        int a=watch_addr[i];
        char part[24];
        snprintf(part,sizeof part,"%s$%04X  %02X",i?"    ":"",a,MEMORY_mem[a]);
        SDL_strlcat(line,part,sizeof line);
    }
    Studio_Label(renderer,UI_WATCH,line,10);
}

static int console_command(const char *input)
{
    char buf[64],*v[6],*next;
    SDL_strlcpy(buf,input,sizeof buf);
    int n=0;
    for (char *p=strtok_r(buf," ",&next);p && n<6;p=strtok_r(NULL," ",&next)) v[n++]=p;
    if (!n) return 0;
    if (console_count==16) {
        memmove(console_history,console_history+1,15*sizeof console_history[0]);
        console_count--;
    }
    SDL_strlcpy(console_history[console_count++],input,sizeof console_history[0]);
    console_print("> %s",input);
    if (n==1 && !strcasecmp(v[0],"resume")) return 1;
    if (n==1 && !strcasecmp(v[0],"help")) {
        console_print("peek $80   /   poke $80 $09   /   watch $80 $81   /   watch off");
        console_print("save NAME   /   load NAME   /   warp [NAME]   /   resume");
        console_print("Decimal or $hex. Poke changes live RAM. Save before editing.");
    } else if (n==2 && !strcasecmp(v[0],"peek")) {
        int a=console_number(v[1],65535);
        if (a<0 || MEMORY_attrib[a]==MEMORY_HARDWARE) console_print("Expected RAM or ROM address.");
        else console_print("$%04X = $%02X  (%u)",a,MEMORY_mem[a],MEMORY_mem[a]);
    } else if (n==3 && !strcasecmp(v[0],"poke")) {
        int a=console_number(v[1],65535),b=console_number(v[2],255);
        if (a<0 || b<0 || MEMORY_attrib[a]!=MEMORY_RAM) console_print("Expected writable RAM and a byte (0-255).");
        else {
            console_print("$%04X   $%02X -> $%02X",a,MEMORY_mem[a],b);
            MEMORY_mem[a]=b;
        }
    } else if (n>=2 && n<=5 && !strcasecmp(v[0],"watch")) {
        int addr[4];
        if (n==2 && !strcasecmp(v[1],"off")) n=1;
        for (int i=1;i<n;i++) {
            int a=console_number(v[i],65535);
            if (a<0 || MEMORY_attrib[a]==MEMORY_HARDWARE) {
                console_print("Expected up to four RAM or ROM addresses.");
                return 0;
            }
            addr[i-1]=a;
        }
        watch_count=n-1;
        memcpy(watch_addr,addr,watch_count*sizeof(int));
        console_print("Watching %d addresses.",watch_count);
    } else if (n==2 && (!strcasecmp(v[0],"save") || !strcasecmp(v[0],"load"))) {
        int save=!strcasecmp(v[0],"save");
        if (!console_state(v[1],save)) console_print("State unavailable. Use a local name (letters, digits, - or _).");
        else {
            console_print("%s %s",save?"Saved":"Loaded",v[1]);
            if (!save) return 1;
        }
    } else if (n<=2 && !strcasecmp(v[0],"warp")) {
        int pairs[16][2];
        char names[416]="";
        int count=Studio_Warp(n==2?v[1]:NULL,pairs,names,sizeof names);
        if (!count) {
            if (!names[0]) console_print("No warps in this package.");
            for (char *p=names;*p;p+=strlen(p)>78?78:strlen(p)) console_print("%.78s",p);
            return 0;
        }
        for (int i=0;i<count;i++) if (MEMORY_attrib[pairs[i][0]]!=MEMORY_RAM) {
            console_print("Warp blocked: target outside writable RAM.");
            return 0;
        }
        if (!console_state("prewarp",1)) { console_print("Cannot save prewarp. Warp cancelled."); return 0; }
        for (int i=0;i<count;i++) MEMORY_mem[pairs[i][0]]=pairs[i][1];
        console_print("Warped to %s. Use load prewarp to return.",v[1]);
        return 1;
    } else console_print("Unknown command or arguments. Type help.");
    return 0;
}

static int console_modal(void)
{
    console_requested=0;
    int resume=!Sound_IsPaused(),text=SDL_IsTextInputActive();
    if (resume) Sound_Pause();
    if (!text) SDL_StartTextInput();
    if (!console_lines[5][0]) console_print("Type help for commands or warp to list destinations.");
    SDL_Renderer *r=SDL_VIDEO_renderer;
    char input[64]="";
    int done=0,quit=0,resize=0,pos=console_count;
    studio_pause_start();
    Uint64 start=studio_ms();
    while (!done) {
        int w,h;
        SDL_GetRendererOutputSize(r,&w,&h);
        SDL_RenderClear(r);
        SDL_Rect dst={VIDEOMODE_dest_offset_left,VIDEOMODE_dest_offset_top,
                      VIDEOMODE_dest_width,VIDEOMODE_dest_height};
        if (texture) SDL_RenderCopy(r,texture,NULL,&dst);
        char lines[800]="";
        for (int i=0;i<6;i++) {
            if (i) SDL_strlcat(lines,"\n",sizeof lines);
            SDL_strlcat(lines,console_lines[i],sizeof lines);
        }
        Uint64 age=studio_ms()-start;
        int height=SDL_min(w*244/760,h*244/480);
        Studio_Console(r,lines,input,age<120 ? -(int)(height*(120-age)/120) : 0);
        studio_capture_ui(UI_CONSOLE);
        SDL_RenderPresent(r);
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e,age<120 ? 8 : 80)) continue;
        do {
            if (e.type==SDL_QUIT || (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_CLOSE))
                done=quit=1;
            if (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) resize=1;
            if (e.type==SDL_TEXTINPUT) {
                for (const char *p=e.text.text;*p;p++)
                    if (*p>=32 && *p<=126 && *p!=96 && *p!=126) {
                        size_t len=strlen(input);
                        if (len<sizeof input-1) { input[len]=*p; input[len+1]=0; }
                    }
            }
            if (e.type!=SDL_KEYDOWN) continue;
            SDL_Keycode k=e.key.keysym.sym;
            if (k==SDLK_ESCAPE || (console_toggle(&e.key) && !e.key.repeat)) done=1;
            else if (k==SDLK_BACKSPACE && *input) input[strlen(input)-1]=0;
            else if (k==SDLK_UP || k==SDLK_DOWN) {
                pos=SDL_clamp(pos+(k==SDLK_UP?-1:1),0,console_count);
                SDL_strlcpy(input,pos==console_count?"":console_history[pos],sizeof input);
            } else if ((k==SDLK_RETURN || k==SDLK_KP_ENTER) && !e.key.repeat) {
                done=console_command(input);
                *input=0;
                pos=console_count;
            }
        } while (!done && SDL_PollEvent(&e));
    }
    if (!text) SDL_StopTextInput();
    if (resize && !quit) {
        int w,h;
        SDL_GetWindowSize(SDL_VIDEO_wnd,&w,&h);
        VIDEOMODE_SetWindowSize(w,h);
    }
    A2_ClearKeys();
    studio_view.running=0;
    if (resume && !quit) Sound_Continue();
    return !quit;
}
#endif
