/* Included once by the SDL adapter after both synchronous compositors. */
#include "sdl/video.h"
#include "sound.h"
#include "ui.h"
#include "movie.h"
#include "studio_ui.h"
#include "pokeysnd.h"
#include <unistd.h>

/* Replace only the setting the user changed, even with multiple games open. */
static void studio_save(const char *key,const char *value)
{
    const char *path=getenv(key);
    if (!path) return;
    size_t size=strlen(path)+sizeof ".XXXXXX";
    char *tmp=malloc(size);
    if (!tmp) return;
    snprintf(tmp,size,"%s.XXXXXX",path);
    int fd=mkstemp(tmp);
    int saved=0;
    if (fd>=0) {
        size_t len=strlen(value);
        int written=write(fd,value,len)==(ssize_t)len;
        saved=close(fd)==0 && written && rename(tmp,path)==0;
        if (!saved) unlink(tmp);
    }
    if (!saved) fprintf(stderr,"Studio: cannot save preference %s\n",path);
    free(tmp);
}

static int menu_requested,studio_presented,settings_page,record_ui;
#ifndef ARS_ANDROID
static const uint32_t *last_game;
static unsigned game_width,game_height;
static Uint64 ui_time;

static void studio_pause_start(void)
{
    ui_time=SDL_GetTicks64();
    Movie_PauseAudio(0);
}

static void studio_capture_ui(int kind)
{
    Uint64 now=SDL_GetTicks64();
    if (!record_ui || !Movie_Active() || !last_game) { ui_time=now; return; }
    if (now-ui_time<16) return;
    Movie_PauseAudio((unsigned)SDL_min(now-ui_time,1000));
    ui_time=now;
    Movie_Frame(Studio_Compose(kind,last_game,game_width,game_height),game_width,game_height);
}
#endif
static struct {
    uint16_t room;
    uint8_t patterns,count;
    struct { uint16_t addr; uint8_t lo,hi; } check[16];
} evidence;

int A2_StudioLive(void) { return studio_live; }
void A2_LostFocus(void) { studio_view.running=0; }
int A2_MenuRequested(void) { return menu_requested; }
static int studio_package(void) { return scene_cart || ars_active; }

static int view_load(const char *path)
{
    if (!path) {
        if (scene_cart) fprintf(stderr,"Studio: Original only, no readiness policy\n");
        return 1;
    }
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    unsigned char magic[4];
    int ok=fread(magic,1,4,f)==4 && !memcmp(magic,"ARV1",4) &&
        fread(&evidence.room,2,1,f)==1 && (evidence.room==65535 || evidence.room<RAM_LIMIT) &&
        fread(&evidence.patterns,1,1,f)==1 && evidence.patterns<=MAX_PM &&
        fread(&evidence.count,1,1,f)==1 && evidence.count && evidence.count<=16;
    for (unsigned i=0;ok && i<evidence.count;i++) {
        ok=fread(&evidence.check[i],4,1,f)==1 && evidence.check[i].addr<RAM_LIMIT &&
            evidence.check[i].lo<=evidence.check[i].hi;
        for (unsigned j=0;j<i;j++)
            if (evidence.check[i].addr==evidence.check[j].addr) ok=0;
    }
    ok=ok && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    return ok;
}

static int studio_chord(const SDL_KeyboardEvent *key)
{
    return key->keysym.sym==SDLK_F1 && (key->keysym.mod&KMOD_CTRL) && (key->keysym.mod&KMOD_SHIFT);
}

static uint64_t studio_ms(void)
{
    return SDL_GetTicks64();
}

static void studio_record(void)
{
    if (Movie_Active()) {
        Movie_Stop();
        return;
    }
    Movie_Start(getenv("ARS_ROM_NAME"),VIDEOMODE_src_width*scale,VIDEOMODE_src_height*scale,
                Atari800_tv_mode==Atari800_TV_PAL ? Atari800_FPS_PAL : Atari800_FPS_NTSC);
    if (Movie_Active() && !Sound_enabled)
        POKEYSND_Init(POKEYSND_FREQ_17_EXACT,48000,POKEYSND_stereo_enabled ? 2 : 1,POKEYSND_BIT16);
}

static int studio_matches(void)
{
    int matches=evidence.count>0;
    for (unsigned i=0;i<evidence.count;i++) {
        unsigned b=MEMORY_mem[evidence.check[i].addr];
        if (b<evidence.check[i].lo || b>evidence.check[i].hi) matches=0;
    }
    return matches;
}

static void studio_startup(View *v)
{
    static unsigned generation=1;
    unsigned frame=Atari800_nframes;
    int replaced=scene_saved && scene_replaced;
    unsigned room=evidence.room<RAM_LIMIT && evidence.count ? MEMORY_mem[evidence.room] :
                  ars_captured ? ars_live.slot : 0;
    int matches=studio_matches();
    int playing=evidence.count ? matches : ars_captured && ars_live.slot && art_pixels>0;
    if (replaced || room!=v->room || playing!=v->playing) generation++;
    ViewEvidence e={frame,room,generation,playing,0,studio_package(),0,"no package"};
    if (scene_saved) {
        e.frame=current.frame;
        e.map=matches && !replaced && current.count>=evidence.patterns;
        e.valid=1;
        for (unsigned i=0;i<current.observations;i++)
            if (!current.valid[i]) e.valid=0;
    } else if (ars_captured) {
        e.frame=ars_live.data.frame;
        e.map=ars_live.slot && art_pixels>0 && ars_live.data.count>=evidence.patterns;
        e.valid=ars_live.data.generation==ars_live.session.generation;
    }
    if (studio_package()) {
        e.reason=!e.playable ? "waiting for gameplay" : !e.map ? "incomplete map or sprites" :
                 !e.valid ? "invalid observation or render" : "ready";
    }
    if (A2_Overflow()) { e.valid=0; e.reason="P/M overflow"; }
    Uint32 flags=SDL_GetWindowFlags(SDL_VIDEO_wnd);
    int visible=!(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED));
    uint64_t now=studio_ms();
    ViewPhase old=v->phase;
    int old_ready=v->complete;
    int timeout=view_step(v,e,frame,generation,now,visible);
    if (timeout || (stats && (old!=v->phase || old_ready!=v->complete || replaced)))
        fprintf(stderr,"Studio %llu ms frame=%u room=%u epoch=%u phase=%d %s%s\n",
            (unsigned long long)now,frame,room,generation,v->phase,
            timeout ? "waiting 10s: " : "",e.reason);
}

static const uint32_t *studio_pixels(void)
{
    static uint32_t native[1344*960],mix[1344*960];
    View *v=&studio_view;
    if (v->finished) view_package(v);
    else studio_startup(v);
    if (v->phase!=ENHANCED_VIEW)
        ars_expand((ArsSurface){native,1344,960,1344},original,CW,CH,CW,4);
    return view_pixels(v,native,output,mix,1344,960);
}

static SDL_Texture *studio_logo(SDL_Renderer *r)
{
    png_image im={0};
    im.version=PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&im,getenv("ARS_LOGO"))) return NULL;
    SDL_Texture *t=NULL;
    if (im.width && im.height && im.width<=4096 && im.height<=2048) {
        im.format=PNG_FORMAT_RGBA;
        void *data=malloc(PNG_IMAGE_SIZE(im));
        if (data && png_image_finish_read(&im,NULL,data,0,NULL)) {
            t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,im.width,im.height);
            if (t && SDL_UpdateTexture(t,NULL,data,im.width*4)) { SDL_DestroyTexture(t); t=NULL; }
            if (t) {
                SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(t,SDL_ScaleModeLinear);
            }
        }
        free(data);
    }
    png_image_free(&im);
    return t;
}

static void studio_overlay(SDL_Renderer *r,int splash,SDL_Texture *logo,Uint64 age,int selected,int armed)
{
    int w,h;
    SDL_GetRendererOutputSize(r,&w,&h);
    int size=w/360;
    if (size>h/132) size=h/132;
    if (size<1) size=1;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,7,12,36,255);
    SDL_RenderClear(r);
    if (splash) {
        int bottom=h/2+6*size;
        if (logo) {
            int lw,lh;
            SDL_QueryTexture(logo,NULL,NULL,&lw,&lh);
            int width=w*56/100;
            if (width*lh>h*lw/2) width=h*lw/(2*lh);
            int height=width*lh/lw;
            SDL_Rect dst={(w-width)/2,(h-height)/2,width,height};
            SDL_RenderCopy(r,logo,NULL,&dst);
            bottom=dst.y+height;
        } else Studio_Label(r,UI_HINT,"A800 Remake Studio",h/2-12*size);
        Studio_Label(r,UI_HINT,armed ? "Recording ready   ·   Ctrl+R to cancel" :
                     "Ctrl + Shift + F1   ·   Menu",bottom+6*size);
        unsigned alpha=age<FADE_IN_MS ? 255-255*age/FADE_IN_MS :
            age>SPLASH_MS-FADE_OUT_MS ? 255*(age+FADE_OUT_MS-SPLASH_MS)/FADE_OUT_MS : 0;
        SDL_SetRenderDrawColor(r,7,12,36,alpha);
        SDL_RenderFillRect(r,NULL);
    } else {
        SDL_Rect dst={VIDEOMODE_dest_offset_left,VIDEOMODE_dest_offset_top,
                      VIDEOMODE_dest_width,VIDEOMODE_dest_height};
        if (texture) SDL_RenderCopy(r,texture,NULL,&dst);
        SDL_SetRenderDrawColor(r,7,12,36,209);
        SDL_RenderFillRect(r,NULL);
        const char *mode=studio_view.phase==ENHANCED_VIEW || studio_view.phase==REVEAL ?
            "Enhanced" : studio_view.intent==WANT_ENHANCED ? "Pending" : "8bit";
        Studio_Card(r,selected,studio_package() ? mode : NULL,!VIDEOMODE_windowed,Movie_Active(),settings_page,record_ui);
#ifndef ARS_ANDROID
        studio_capture_ui(UI_CARD);
#endif
    }
    SDL_RenderPresent(r);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r,0,0,0,255);
}

/* No emulation steps occur in this loop. Reconfigure the viewport once
   after dismissal so the menu texture survives a resize. */
#include "console.h"

static int studio_modal(int splash)
{
    int resume=!Sound_IsPaused();
    if (resume) Sound_Pause();
    SDL_Renderer *r=SDL_VIDEO_renderer;
    SDL_Texture *logo=splash ? studio_logo(r) : NULL;
    int quit=0,done=0,resize=0;
    int first=studio_package() ? STUDIO_DISPLAY : STUDIO_FULLSCREEN;
    int selected=first,toggle_fullscreen=0,armed=0;
    settings_page=0;
#ifndef ARS_ANDROID
    studio_pause_start();
#endif
    studio_overlay(r,splash,logo,0,selected,armed);
    uint64_t start=studio_ms();
    while (!done) {
        SDL_Event e;
        while (!done && SDL_PollEvent(&e)) {
            if (e.type==SDL_QUIT || (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_CLOSE))
                quit=done=1;
            if (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) resize=1;
            if (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) A2_ClearKeys();
            if (e.type!=SDL_KEYDOWN || e.key.repeat) continue;
            SDL_Keycode key=e.key.keysym.sym;
            if (studio_chord(&e.key)) { menu_requested=splash; done=1; }
            else if (settings_page && (key==SDLK_ESCAPE || key==SDLK_LEFT ||
                     (selected==1 && (key==SDLK_RETURN || key==SDLK_KP_ENTER)))) {
                settings_page--;
                selected=settings_page ? 0 : STUDIO_SETTINGS;
            }
            else if (key==SDLK_ESCAPE || (splash && key==SDLK_SPACE)) done=1;
            else if (key==SDLK_r && (e.key.keysym.mod&KMOD_CTRL)) {
                if (splash) armed=!armed;
                else { studio_record(); done=1; }
            }
            else if (!splash && (key==SDLK_UP || key==SDLK_DOWN)) {
                if (settings_page) { selected=1-selected; continue; }
                selected+=key==SDLK_UP ? -1 : 1;
                if (selected<first) selected=STUDIO_ROWS-1;
                if (selected>=STUDIO_ROWS) selected=first;
            }
            else if (key==SDLK_RETURN || key==SDLK_KP_ENTER) {
                if (splash) done=1;
                else if (settings_page==2) {
                    record_ui=!record_ui;
                    studio_save("ARS_PREF_OVERLAYS",record_ui ? "on" : "off");
                }
                else if (settings_page==1 || selected==STUDIO_SETTINGS) {
                    settings_page++;
                    selected=0;
                }
                else if (selected==STUDIO_RECORD) { studio_record(); done=1; }
                else if (selected==STUDIO_QUIT) quit=done=1;
                else if (selected==STUDIO_FULLSCREEN) toggle_fullscreen=done=1;
                else {
                    view_switch(&studio_view);
                    studio_save("ARS_PREF_DISPLAY",studio_view.intent==WANT_ORIGINAL ? "8bit" : "Enhanced");
                    done=1;
                }
            }
        }
        uint64_t age=studio_ms()-start;
        if (done || (splash && age>=SPLASH_MS)) break;
        studio_overlay(r,splash,logo,age,selected,armed);
        SDL_Delay(10);
    }
    if (logo) SDL_DestroyTexture(logo);
    if (resize && !quit) {
        int w,h;
        SDL_GetWindowSize(SDL_VIDEO_wnd,&w,&h);
        VIDEOMODE_SetWindowSize(w,h);
    }
    if (toggle_fullscreen && VIDEOMODE_ToggleWindowed())
        studio_save("ARS_PREF_FULLSCREEN",VIDEOMODE_windowed ? "off" : "on");
    if (armed && !quit) studio_record();
    A2_ClearKeys();
    studio_view.running=0;
    if (resume && !quit) Sound_Continue();
    return !quit;
}

int A2_Splash(void)
{
    if (!studio_live || !SDL_VIDEO_renderer) return 1;
    record_ui=getenv("ARS_RECORD_UI")!=NULL;
    if (studio_package() && getenv("ARS_START_8BIT")) studio_view.intent=WANT_ORIGINAL;
    return studio_modal(1);
}

int A2_Menu(void)
{
    if (!menu_requested || !studio_presented) return 1;
    menu_requested=0;
#ifndef ARS_ANDROID
    if (console_requested) return console_modal();
#endif
    return studio_modal(0);
}
