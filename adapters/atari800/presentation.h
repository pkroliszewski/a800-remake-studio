#ifndef ARS_PRESENTATION_H
#define ARS_PRESENTATION_H
#include <stdint.h>
#include <string.h>

enum { SPLASH_MS=1800, FADE_IN_MS=150, FADE_OUT_MS=250,
       STABLE_MS=250, REVEAL_MS=2000, REPORT_MS=10000, EDGE_PERCENT=25 };
typedef enum { AUTO_VIEW, WANT_ORIGINAL, WANT_ENHANCED } ViewIntent;
typedef enum { NATIVE_VIEW, ARMING, REVEAL, ENHANCED_VIEW } ViewPhase;
typedef struct {
    uint32_t frame, room, generation;
    int playable, map, assets, valid;
    const char *reason;
} ViewEvidence;
typedef struct {
    ViewIntent intent;
    ViewPhase phase;
    uint32_t room, generation, frame;
    uint64_t clock, visible, stable, elapsed;
    int running, playing, complete, finished, reported;
} View;

static void view_switch(View *v)
{
    if (v->phase==REVEAL || v->phase==ENHANCED_VIEW || v->intent==WANT_ENHANCED) {
        v->intent=WANT_ORIGINAL;
        v->phase=NATIVE_VIEW;
    } else v->intent=WANT_ENHANCED;
    v->elapsed=0;
}

/* Room fades belong to the package, even when the map is momentarily empty. */
static void view_package(View *v)
{
    v->phase=v->intent==WANT_ORIGINAL ? NATIVE_VIEW : ENHANCED_VIEW;
}

/* Evidence is synchronous. The expected frame and epoch belong to the caller,
   not to a potentially stale compositor result. Return true once per timeout. */
static int view_step(View *v, ViewEvidence e, uint32_t frame, uint32_t generation,
                     uint64_t now, int visible)
{
    if (v->finished) {
        view_package(v);
        return 0;
    }
    uint64_t dt=visible && v->running && now>=v->clock ? now-v->clock : 0;
    v->clock=now;
    v->running=visible;
    int fresh=e.frame==frame && e.generation==generation;
    int playing=fresh && e.playable;
    int same=playing && v->playing && v->generation==generation && v->room==e.room;
    int complete=playing && e.map && e.assets && e.valid;
    int continuous=same && v->complete && complete && v->frame+1u==frame;
    v->frame=frame;
    v->generation=generation;
    v->room=e.room;
    v->playing=playing;
    v->complete=complete;
    if (!same) {
        v->visible=0;
        v->reported=0;
    } else v->visible+=dt;
    if (!continuous) {
        v->stable=v->elapsed=0;
        v->phase=NATIVE_VIEW;
    } else v->stable+=dt;
    if (!playing || v->intent==WANT_ORIGINAL) v->phase=NATIVE_VIEW;
    else if (!complete) v->phase=ARMING;
    else if (v->intent==WANT_ENHANCED) {
        if (v->stable<STABLE_MS) v->phase=ARMING;
        else {
            v->phase=ENHANCED_VIEW;
            v->finished=1;
        }
    } else {
        /* Start on the first complete frame. The wipe itself provides
           the time to compare the original with the new artwork. */
        if (v->phase==REVEAL) v->elapsed+=dt;
        v->phase=REVEAL;
        if (v->elapsed>=REVEAL_MS) {
            v->phase=ENHANCED_VIEW;
            v->finished=1;
        }
    }
    if (!v->reported && v->visible>=REPORT_MS && v->phase==ARMING)
        return v->reported=1;
    return 0;
}

static double view_smooth(double t)
{
    return t<=0 ? 0 : t>=1 ? 1 : t*t*(3-2*t);
}

/* Both inputs are expanded from this frame, including the same viewport.
   Only the moving overlap needs per-channel interpolation. */
static const uint32_t *view_pixels(const View *v, const uint32_t *native,
    const uint32_t *art, uint32_t *mix, unsigned w, unsigned h)
{
    if (v->phase==ENHANCED_VIEW) return art;
    if (v->phase!=REVEAL || !v->elapsed) return native;
    if (v->elapsed>=REVEAL_MS) return art;
    double band=EDGE_PERCENT/100.0;
    double end=(1+band)*v->elapsed/REVEAL_MS;
    unsigned left=end>band ? (unsigned)((end-band)*w) : 0;
    unsigned right=end>=1 ? w : (unsigned)(end*w)+1;
    for (unsigned row=0;row<h;row++) {
        unsigned start=row*w;
        memcpy(mix+start,art+start,left*sizeof *mix);
        memcpy(mix+start+right,native+start+right,(w-right)*sizeof *mix);
        for (unsigned x=left;x<right;x++) {
            unsigned i=start+x;
            unsigned a=(unsigned)(256*view_smooth((end-(x+0.5)/w)/band)+0.5);
            uint32_t n=native[i], c=art[i];
            if (n==c || !a) mix[i]=n;
            else if (a==256) mix[i]=c;
            else {
                unsigned rb=((n&0xff00ff)*(256-a)+(c&0xff00ff)*a)>>8;
                unsigned g=((n&0xff00)*(256-a)+(c&0xff00)*a)>>8;
                mix[i]=0xff000000|(rb&0xff00ff)|(g&0xff00);
            }
        }
    }
    return mix;
}
#endif
