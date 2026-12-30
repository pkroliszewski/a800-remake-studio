/* GPL-2.0-or-later. SDL2 output only, little-endian hosts. */
#include "config.h"
#include "antic2.h"
#include "renderer.h"
#include "observer.h"
#include "materials.h"
#include "caves.h"
#include "pack.h"
#include "ars_mine.h"
static FILE *pm_trace;
static const char *pack_cart;
static int pack_hits;
#include "cartridge.h"
static const char *art_cart;
static int artwork,art_pixels;
static int bump,bump_direction,bump_pixels;
static uint16_t heights[384*240*16];

static int load_bump(const char *file)
{
    static uint8_t map[CT*CT];
    png_image im={0};
    im.version=PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&im,file)) return 0;
    if (im.width!=CT || im.height!=CT) { png_image_free(&im); return 0; }
    im.format=PNG_FORMAT_GRAY;
    if (!png_image_finish_read(&im,NULL,map,0,NULL)) return 0;
    bump_rock=map;
    return 1;
}
#include "atari.h"
#include "colours.h"
#include "screen.h"
#include "videomode.h"
#include "cpu.h"
#include "memory.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { CAP = Screen_WIDTH * Screen_HEIGHT, MAX_SCALE = 4 };
static uint32_t original[CAP], output[CAP * MAX_SCALE * MAX_SCALE];
static uint32_t shaded[CAP];
static int hd, reconstructed;
static int relief, changed, materials, direction;
static uint8_t material_map[CAP];
static A2_MaterialStats material_stats;
static const char *const lights[]={"upper-left","upper-right","lower-left","lower-right"};
static int enabled, stats, dump, scale = 2, test, toggle;
static unsigned frames, shown, count;
static SDL_Texture *texture;
static double capture_ms, scale_ms, display_ms;

unsigned A2_WatchPC;
void A2_ObserveStore(unsigned addr,unsigned index,unsigned value,unsigned x)
{
    /* Zero-page RAM only. No I/O reads. */
    unsigned ptr=MEMORY_mem[rule.zp]+256u*MEMORY_mem[rule.zp+1];
    pack_note(addr,index,value,ptr,Atari800_nframes,x);
}

#include "adapters/atari800/presentation.h"
static int studio_live;
static View studio_view;
#include "adapters/atari800/scene_live.h"
#include "adapters/atari800/live.h"
#include "adapters/atari800/studio_view.h"
void A2_Init(int *argc, char **argv)
{
    const char *pillar=NULL,*pilot=NULL,*miner=NULL,*background=NULL,*deep=NULL;
    int i, n = 1;
    for (i = 1; i < *argc; ++i) {
        if (!strcmp(argv[i], "-antic2")) enabled = 1;
        else if (!strcmp(argv[i], "-antic2-deep") && i+1<*argc) deep=argv[++i];
        else if (!strcmp(argv[i], "-antic2-gallery") && i+1<*argc) background=argv[++i];
        else if (!strcmp(argv[i], "-antic2-miner") && i+1<*argc) miner=argv[++i];
        else if (!strcmp(argv[i], "-antic2-mine") && i+2<*argc) {
            pillar=argv[++i]; pilot=argv[++i];
        }
        else if (!strcmp(argv[i], "-antic2-bump")) bump=1;
        else if (!strcmp(argv[i], "-antic2-bump-map") && i+1<*argc) {
            if (!load_bump(argv[++i])) {
                fprintf(stderr,"Expected a %dx%d cave height PNG\n",CT,CT);
                exit(2);
            }
            bump=1;
        }
        else if (!strcmp(argv[i], "-antic2-trace") && i+1<*argc) {
            pm_trace=fopen(argv[++i],"wx");
            if (!pm_trace) { perror("ANTIC-II trace"); exit(2); }
            enabled=1;
        }
        else if (!strcmp(argv[i], "-antic2-pack") && i+2<*argc) {
            A2_WatchPC=0;
            if (pack_load(argv[i+1])) {
                A2_WatchPC=rule.pc;
                pack_cart=argv[i+2];
                artwork=enabled=1;
            } else fprintf(stderr,"ANTIC-II pack rejected, using normal display\n");
            i+=2;
        }
        else if (!strcmp(argv[i], "-antic2-art") && i+3<*argc) {
            if (!rock && cave_load(argv[i+1],argv[i+2])) {
                art_cart=argv[i+3];
                artwork=enabled=1;
            } else fprintf(stderr,"ANTIC-II artwork unavailable\n");
            i+=3;
        }
        else if (!strcmp(argv[i], "-antic2-hd-plus-plus")) { hd=3; enabled=1; }
        else if (!strcmp(argv[i], "-antic2-hd-plus")) { hd=2; enabled=1; }
        else if (!strcmp(argv[i], "-antic2-hd")) hd = enabled = 1;
        else if (!strcmp(argv[i], "-antic2-materials")) materials = enabled = 1;
        else if (!strcmp(argv[i], "-antic2-relief")) relief = enabled = 1;
        else if (!strcmp(argv[i], "-antic2-debug")) stats = 1;
        else if (!strcmp(argv[i], "-antic2-dump")) dump = 1;
        else if (!strcmp(argv[i], "-antic2-test")) test = 1;
        else if (!strcmp(argv[i], "-antic2-toggle-test")) test = toggle = 1;
        else if (!strcmp(argv[i], "-antic2-scale")) {
            if (++i >= *argc || strlen(argv[i]) != 1 || argv[i][0] < '1' || argv[i][0] > '4') {
                fprintf(stderr, "Expected -antic2-scale 1..4\n");
                exit(2);
            }
            scale = argv[i][0] - '0';
        }
        else argv[n++] = argv[i];
    }
    /* Artwork uses an exact pixel grid even when the overlay is hidden. */
    if (rock || pack.count) hd=0;
    if (rock && pillar) mine_init(pillar,pilot);
    if (rock && background) gallery=gallery_init(background,ars_gain("ARS_GAIN_A"));
    if (gallery && deep) deep_gallery=gallery_init(deep,ars_gain("ARS_GAIN_B"));
    if (rock && miner) miner_init(miner);
    const char *plan=getenv("ARS_PLAN");
    if (plan) {
        ars_active=ars_load(&ars_live.session.plan,plan);
        if (!ars_active || !gallery || !deep_gallery || !pack.count || !mine_enabled || !miner_ready) {
            fprintf(stderr,"Studio initialization failed\n");
            exit(1);
        }
    }
    if (getenv("ARS_SCENE")) {
        scene_cart=getenv("ARS_CART");
        if (plan || !scene_cart || !load_scene(getenv("ARS_SCENE"))) {
            fprintf(stderr,"Scene initialization failed\n");
            exit(1);
        }
        for (unsigned k=0;k<scene.observations;k++) A2_SceneWatch|=scene.obs[k].type;
        artwork=enabled=1;
        hd=0;
    }
    studio_live=getenv("ARS_LOGO")!=NULL;
    if (studio_live && !view_load(getenv("ARS_VIEW"))) {
        fprintf(stderr,"Invalid ARV1 presentation policy\n");
        exit(1);
    }
    *argc = n;
    argv[n] = NULL;
}

int A2_Key(const SDL_KeyboardEvent *key)
{
#ifndef ARS_ANDROID
    if (studio_live && !UI_is_active && console_toggle(key)) {
        if (!key->repeat) console_requested=menu_requested=1;
        return 1;
    }
#endif
    if (!(key->keysym.mod & KMOD_CTRL)) return 0;
    if (studio_live && !UI_is_active) {
#ifndef ARS_ANDROID
        if (key->keysym.sym==SDLK_r) {
            if (!key->repeat) studio_record();
            return 1;
        }
        if (studio_chord(key)) {
            if (!key->repeat) menu_requested=1;
            return 1;
        }
#endif
        if (key->keysym.sym==SDLK_F1 || key->keysym.sym==SDLK_F2) {
            if (!key->repeat && studio_package()) {
                studio_view.intent=key->keysym.sym==SDLK_F1 ? WANT_ORIGINAL : WANT_ENHANCED;
                studio_view.phase=NATIVE_VIEW;
            }
            return 1;
        }
        if (key->keysym.sym==SDLK_F5 && studio_package()) {
            if (!key->repeat) view_switch(&studio_view);
            return 1;
        }
    }
    switch (key->keysym.sym) {
    case SDLK_F1: case SDLK_F2:
        enabled = key->keysym.sym == SDLK_F2;
        if (!key->repeat) fprintf(stderr, "ANTIC-II %s\n", enabled ? "ON" : "OFF");
        break;
    case SDLK_F6:
        if (key->repeat) break;
        if (!rock && !pack.count) {
            relief = materials ? 1 : !relief;
            materials = 0;
            enabled = 1;
            fprintf(stderr, "ANTIC-II relief %s\n", relief ? "ON" : "OFF");
        } else {
            if (key->keysym.mod & KMOD_SHIFT) {
                bump_direction=(bump_direction+1)%4;
                bump=1;
            } else bump=!bump;
            fprintf(stderr,"ANTIC-II artwork bump %s, light %s\n",
                    bump?"ON":"OFF",lights[bump_direction]);
        }
        break;
    case SDLK_F5:
        if (!rock && !pack.count && !scene_cart) return 0;
        if (!key->repeat) {
            artwork=!artwork;
            enabled=1;
            fprintf(stderr,"ANTIC-II artwork %s\n",artwork?"ON":"OFF");
        }
        break;
    case SDLK_F11:
        if (rock || pack.count) break;
        if (!key->repeat) {
            hd = (key->keysym.mod & KMOD_SHIFT) ? (hd==3 ? 2 : 3) : (hd==2 ? 1 : 2);
            enabled = 1;
            fprintf(stderr, "ANTIC-II %s (%dx)\n", hd==3 ? "HD++" : hd==2 ? "HD+" : "HD", scale);
        }
        break;
    case SDLK_F10:
        if (rock || pack.count) break;
        if (!key->repeat) {
            hd = !hd;
            enabled = 1;
            fprintf(stderr, "ANTIC-II HD %s (%dx)\n", hd ? "ON" : "OFF", scale);
        }
        break;
    case SDLK_F7:
        if (!key->repeat) {
            if (key->keysym.mod & KMOD_SHIFT) {
                direction=(direction+1)%4;
                materials=1;
            } else materials=!materials;
            enabled=1;
            fprintf(stderr,"ANTIC-II materials %s, light %s\n",
                    materials ? "ON" : "OFF",lights[direction]);
        }
        break;
    case SDLK_F8: if (!key->repeat) stats = !stats; break;
    case SDLK_F9: dump = 1; break;
    default: return 0;
    }
    return 1;
}

int A2_Wanted(void)
{
    pack_latch(Atari800_nframes);
    return enabled || dump;
}

void A2_Reset(void)
{
    Studio_ClearUI();
    memset(event_seen,0,sizeof event_seen);
    pending=ready=(CopyTag){0};
    ars_reset(&ars_live.session);
    A2_Clear();
    if (texture) SDL_DestroyTexture(texture);
    texture = NULL;
}

static int save_pair(int w, int h, double capture, double render)
{
    char dir[96], path[128];
    unsigned id = frames;
    FILE *f;
    if (mkdir("debug", 0755) && errno != EEXIST) return 0;
    do {
        snprintf(dir, sizeof dir, "debug/frame_%06u", id++);
        if (!mkdir(dir, 0755)) break;
        if (errno != EEXIST) return 0;
    } while (1);
    if (!ars_save_frame(dir)) return 0;
    snprintf(path, sizeof path, "%s/original.png", dir);
    if (!A2_Save(path, original, w, h)) return 0;
    snprintf(path, sizeof path, "%s/enhanced.png", dir);
    if (!A2_Save(path, output, w*scale, h*scale)) return 0;
    if (changed) {
        snprintf(path, sizeof path, "%s/shaded.png", dir);
        if (!A2_Save(path, shaded, w, h)) return 0;
    }
    if (materials && enabled) {
        A2_HeightMap(shaded,w,h);
        snprintf(path,sizeof path,"%s/height.png",dir);
        if (!A2_Save(path,shaded,w,h)) return 0;
    }
    A2_Map(original,shaded);
    snprintf(path, sizeof path, "%s/analysis.png", dir);
    if (!A2_Save(path, shaded, w, h)) return 0;
    snprintf(path, sizeof path, "%s/metadata.json", dir);
    f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "{\"frame\":%u,\"width\":%d,\"height\":%d,\"scale\":%d,"
               "\"capture_us\":%ld,\"scale_us\":%ld",
            frames,w,h,scale,(long)(capture*1000),(long)(render*1000));
    fprintf(f,",\"relief\":%d,\"changed_pixels\":%d",relief && !materials && enabled,changed);
    fprintf(f,",\"hd\":%d,\"hd_pixels\":%d",hd && enabled,reconstructed);
    fprintf(f,",\"hd_plus\":%d",hd==2 && enabled);
    fprintf(f,",\"hd_plus_plus\":%d,\"local_light_pixels\":%d",hd==3 && enabled,material_stats.local);
    fprintf(f,",\"pack_hits\":%d,\"source_hits\":%d,\"pm_source\":%u",pack_hits,source_hits,ready.source);
    fprintf(f,",\"art_bump\":%d,\"bump_pixels\":%d,\"bump_light\":\"%s\"",
            bump_field!=NULL,bump_pixels,lights[bump_direction]);
    fprintf(f,",\"full_frame\":1,\"art_pixels\":%d",art_pixels);
    fprintf(f,",\"materials\":%d,\"light\":\"%s\",\"stone_pixels\":%d,"
              "\"metal_pixels\":%d,\"shadow_pixels\":%d",materials && enabled,
              lights[direction],material_stats.stone,material_stats.metal,material_stats.shadow);
    fprintf(f,",\"earth_pixels\":%d,\"water_pixels\":%d,\"fire_pixels\":%d,"
              "\"leaves_pixels\":%d,\"gold_pixels\":%d",material_stats.pixels[A2_EARTH],
              material_stats.pixels[A2_WATER],material_stats.pixels[A2_FIRE],
              material_stats.pixels[A2_LEAVES],material_stats.pixels[A2_GOLD]);
    A2_Write(f);
    fputs("}\n", f);
    if (fclose(f)) return 0;
    fprintf(stderr, "Saved %s\n", dir);
    return 1;
}

int A2_Display(SDL_Renderer *renderer)
{
    int w = VIDEOMODE_src_width, h = VIDEOMODE_src_height, x, y;
    SDL_Rect dst = { VIDEOMODE_dest_offset_left, VIDEOMODE_dest_offset_top,
                     VIDEOMODE_dest_width, VIDEOMODE_dest_height };
#ifdef ARS_ANDROID
    /* Fit the full canvas between touch controls on wide displays. */
    int width, height;
    if (w>0 && h>0 && SDL_GetRendererOutputSize(renderer,&width,&height)==0) {
        dst.w = SDL_min(width,height*w/h);
        dst.h = dst.w*h/w;
        dst.x = (width-dst.w)/2;
        dst.y = (height-dst.h)/2;
    }
#endif
    Uint64 a,b,c,d;
    double ms;
    ++frames;
    if (!enabled && !dump) return 0;
    if (w <= 0 || h <= 0 || w > Screen_WIDTH || h > Screen_HEIGHT ||
        VIDEOMODE_src_offset_left > (unsigned)(Screen_WIDTH-w) ||
        VIDEOMODE_src_offset_top > (unsigned)(Screen_HEIGHT-h)) return 0;
    ms = 1000.0 / SDL_GetPerformanceFrequency();
    a = SDL_GetPerformanceCounter();
    for (y=0; y<h; ++y) {
        const UBYTE *row = (const UBYTE *)Screen_atari +
            (y + VIDEOMODE_src_offset_top)*Screen_WIDTH + VIDEOMODE_src_offset_left;
        for (x=0; x<w; ++x)
            original[y*w+x] = 0xff000000u | (uint32_t)Colours_table[row[x]];
    }
    const char *shots=getenv("ARS_SHOTS");
    if (shots) {
        char needle[32];
        snprintf(needle,sizeof needle,",%u,",frames);
        if (strstr(shots,needle)) dump=1;
    }
    A2_Analyse(original,w,h,VIDEOMODE_src_offset_left,VIDEOMODE_src_offset_top);
    b = SDL_GetPerformanceCounter();
    material_stats=(A2_MaterialStats){0};
    if (materials && enabled) {
        int ox,oy;
        A2_Origin(&ox,&oy);
        A2_SurfaceMask(original,material_map,w,h);
        changed=A2_Materials(original,material_map,shaded,w,h,
                             VIDEOMODE_src_offset_left+ox,VIDEOMODE_src_offset_top+oy,
                             direction,&material_stats);
    } else changed = relief && enabled ? A2_Relief(original,shaded,w,h) : 0;
    ars_captured=0;
    scene_saved=0;
    int compose=!studio_live || !UI_is_active;
    if (compose && scene_cart && artwork && enabled && !materials && !relief && scale==4 &&
        w==CW && h==CH && !strcmp(scene_cart,CARTRIDGE_main.filename) && scene_present()) {
        reconstructed=art_pixels=pack_hits=bump_pixels=0;
    } else if (!(compose && ars_active && enabled && artwork && !materials && !relief &&
          w==CW && h==CH && scale==4 && !strcmp(pack_cart,CARTRIDGE_main.filename) &&
          !strcmp(art_cart,CARTRIDGE_main.filename) && ars_present_frame())) {
        /* Unrecognized data, a changed cartridge or a disabled package:
           never apply a partial scene to the native raster. */
        reconstructed=A2_Render(original,changed ? shaded : original,output,
                               w,h,scale,enabled ? hd : 0);
        art_pixels=-1;
        source_hits=pack_hits=bump_pixels=0;
    }
    c = SDL_GetPerformanceCounter();
    if (enabled) {
        const uint32_t *pixels=output;
        if (studio_live && UI_is_active) studio_view.running=0;
        if (studio_live && scale==4 && w==CW && h==CH && !UI_is_active)
            pixels=studio_pixels();
        if (!texture)
            texture = SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,
                          SDL_TEXTUREACCESS_STREAMING,w*scale,h*scale);
        if (!texture || SDL_UpdateTexture(texture,NULL,pixels,4*w*scale) ||
            SDL_RenderClear(renderer) || SDL_RenderCopy(renderer,texture,NULL,&dst)) {
            fprintf(stderr,"ANTIC-II fallback: %s\n",SDL_GetError());
            enabled = 0;
            A2_Reset();
            return 0;
        }
        if (studio_live && !UI_is_active) {
            studio_presented=1;
#ifndef ARS_ANDROID
            last_game=pixels;
            game_width=w*scale;
            game_height=h*scale;
            console_watch(renderer);
            if (Movie_Active()) Movie_Frame(record_ui && watch_count ?
                Studio_Compose(UI_WATCH,pixels,game_width,game_height) : pixels,game_width,game_height);
#endif
            if (Movie_Active())
                Studio_Label(renderer,UI_RECORDING,"Recording - CTRL+R to stop",0);
            else if (Movie_Message())
                Studio_Label(renderer,UI_NOTICE,Movie_Message(),0);
            else if (studio_view.intent==WANT_ENHANCED && studio_view.phase!=ENHANCED_VIEW)
                Studio_Label(renderer,UI_NOTICE,"Enhanced pending",0);
        }
        SDL_RenderPresent(renderer);
        ++shown;
    }
    d = SDL_GetPerformanceCounter();
    if (pm_trace) {
        fprintf(pm_trace,"{\"frame\":%u,\"pm_patterns\":",frames);
        A2_Patterns(pm_trace);
        fprintf(pm_trace,",\"pack_hits\":%d,\"source_hits\":%d,\"pm_source\":%u}\n",pack_hits,source_hits,ready.source);
        if (ferror(pm_trace)) {
            fclose(pm_trace); pm_trace=NULL;
            fprintf(stderr,"ANTIC-II trace error\n");
        }
    }
    if (dump) {
        dump = 0;
        if (!save_pair(w,h,(b-a)*ms,(c-b)*ms))
            fprintf(stderr,"ANTIC-II dump failed\n");
    }
    if (stats) {
        capture_ms += (b-a)*ms;
        scale_ms += (c-b)*ms;
        display_ms += (d-c)*ms;
        if (++count == 60) {
            fprintf(stderr,"A2 mean ms capture=%.3f scale=%.3f present=%.3f\n",
                    capture_ms/count,scale_ms/count,display_ms/count);
            capture_ms = scale_ms = display_ms = count = 0;
        }
    }
    return enabled;
}

/* Explicit headless smoke test. Inject shortcuts through the SDL queue. */
void A2_TestFrame(void)
{
    static unsigned n;
    unsigned i;
    uint32_t sum = 2166136261u;
    if (!test) return;
    ++n;
    if (toggle && (n == 30 || n == 100 || n == 150)) {
        SDL_Event e;
        SDL_zero(e);
        e.type = SDL_KEYDOWN;
        e.key.keysym.mod = KMOD_LCTRL;
        e.key.keysym.sym = n == 30 ? SDLK_F2 : n == 100 ? SDLK_F9 : SDLK_F1;
        if (SDL_PushEvent(&e) != 1) exit(4);
    }
    if (n % 30 == 0) {
        for (i=0; i<65536; ++i) sum = (sum ^ MEMORY_mem[i])*16777619u;
        fprintf(stderr,"STATE %u %08x %04x %02x %02x %02x %02x %02x\n",
                n,sum,CPU_regPC,CPU_regA,CPU_regX,CPU_regY,CPU_regS,CPU_regP);
    }
    if (n == 180) {
        fprintf(stderr,"A2 presented=%u\n",shown);
        i = toggle && (enabled || !shown || shown >= n);
        A2_Reset();
        Atari800_Exit(0);
        exit(i ? 5 : 0);
    }
}
