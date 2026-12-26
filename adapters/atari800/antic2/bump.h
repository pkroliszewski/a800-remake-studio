/* GPL-2.0-or-later. Height and surface label at final output resolution.
   Compositors share this optional buffer within one translation unit. */
#ifndef A2_BUMP_H
#define A2_BUMP_H
#include <stdint.h>
static uint16_t *bump_field;

static inline void bump_sprite(int pos,uint32_t color)
{
    if (bump_field) {
        unsigned l=(((color>>16)&255)+2*((color>>8)&255)+(color&255))/4;
        bump_field[pos]=(color>>24)>=128 ? 512+l : 0;
    }
}
static inline int bump_delta(int a,int c)
{
    return ((a^c)&0xff00) ? 0 : a-c;
}
static inline unsigned bump_lit(unsigned v,int gain)
{
    unsigned val=(v*gain+128)>>8;
    return val>255 ? 255 : val;
}
static inline int bump_render(uint32_t *out,int w,int h,int direction)
{
    int dx=(direction&1)?1:-1,dy=(direction&2)?w:-w,changed=0;
    for (int y=1;y<h-1;y++) for (int x=1;x<w-1;x++) {
        int i=y*w+x;
        const uint16_t *p=bump_field+i;
        int c=*p;
        if (!c) continue;
        /* A rising slope toward the light faces away from it. Never
           sample an adjacent object, transparent pixel or unpainted HUD. */
        int slope=bump_delta(p[-dx],c)-bump_delta(p[dx],c)
                 +bump_delta(p[-dy],c)-bump_delta(p[dy],c);
        if (c<512) slope*=3;
        else slope/=3;
        if (slope>132) slope=132;
        if (slope< -108) slope=-108;
        if (!slope) continue;
        uint32_t v=out[i];
        int gain=256+slope;
        out[i]=(v&0xff000000u)|(bump_lit((v>>16)&255,gain)<<16)|
               (bump_lit((v>>8)&255,gain)<<8)|bump_lit(v&255,gain);
        changed+=out[i]!=v;
    }
    return changed;
}
#endif
