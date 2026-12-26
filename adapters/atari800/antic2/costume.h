/* GPL-2.0-or-later. Require each reference ink in its declared row range. */
#include "style.h"
static int cave_role(const uint32_t *p,int ch,int x,int y,int w,int h)
{
    if (y<VIEW_TOP || y+h>VIEW_END || x<0 || x+w>336 || h>64) return 1;
    const uint32_t *line=ars_style.line;
    if (ch==line[0] && w==line[1] && h==line[2]) return 5;
    for (unsigned r=0;r<2;r++) {
        const TrackRule *t=ars_style.track+r;
        if (ch!=t->channel || w<t->w0 || w>t->w1 || h<t->h0 || h>t->h1) continue;
        unsigned seen=0;
        for (int j=0;j<h;j++) for (int i=0;i<w;i++) {
            uint32_t c=p[(y+j)*336+x+i]&0xffffffu;
            for (unsigned k=0;k<4;k++)
                if (c==ars_style.ink[4*r+k][0] && j>=t->range[k][0] && j<t->range[k][1])
                    seen|=1u<<k;
        }
        if (seen==15) return 3+r;
    }
    return 1;
}
