/* GPL-2.0-or-later. Pixels are opaque 0xAARRGGBB. */
#include "renderer.h"
#include <png.h>
#include <stdio.h>
#include <string.h>

void A2_Scale(const uint32_t *src, uint32_t *dst, int w, int h, int factor)
{
    int x, y, i;
    for (y = 0; y < h; ++y) {
        uint32_t *row = dst;
        for (x = 0; x < w; ++x) {
            uint32_t pixel = *src++;
            for (i = 0; i < factor; ++i)
                *dst++ = pixel;
        }
        for (i = 1; i < factor; ++i) {
            memcpy(dst, row, w * factor * sizeof(*dst));
            dst += w * factor;
        }
    }
}

/* Coverage of a diagonal crossing a source pixel. Work only on corners
   supported by a continuing edge, leaving isolated dots and grids intact. */
static uint32_t midpoint(uint32_t a, uint32_t b)
{
    return (a & b) + (((a ^ b) & 0xfefefefeu) >> 1);
}

/* A single fleck of background touching a solid corner should not
   carve into it. Require a continuous incoming contour on both axes. */
static int speck(const uint32_t *p, int u, int v, int more)
{
    int i,j;
    if (p[-u]!=*p || p[-v]!=*p || p[-u-v]!=*p) return 0;
    if (!more) return p[u+v]!=p[u];
    for (j=-1;j<=2;++j)
        for (i=-1;i<=2;++i) {
            uint32_t c=p[i*u+j*v];
            if (c!=*p && c!=p[u]) return p[u-v]!=*p || p[v-u]!=*p;
        }
    return 0;
}

static int scale_HD(const uint32_t *src, const uint32_t *paint,
                    const uint32_t *guard, uint32_t *dst,
          int w, int h, int factor)
{
    int x,y,dx,dy,changed=0, pitch=w*factor;
    A2_Scale(paint,dst,w,h,factor);
    if (factor<2) return 0;
    for (y=1; y<h-1; ++y) {
        for (x=1; x<w-1; ++x) {
            int k=y*w+x;
            const uint32_t *p=src+k;
            if (p[-1]==p[1] || p[-w]==p[w]) continue;
            if (guard && guard[k]==0xffffffffu) continue;
            for (dy=-1; dy<=1; dy+=2)
                for (dx=-1; dx<=1; dx+=2) {
                    int v=dy*w, i,j,base, sx,sy,wide;
                    uint32_t edge=p[dx];
                    if (edge==*p || edge!=p[v]) continue;
                    /* Reject junctions and square corners. Either the centre
                       or the opposite colour must continue diagonally. */
                    if (p[-dx]!=*p || p[-v]!=*p) continue;
                    if (p[dx-v]!=*p && p[v-dx]!=*p && p[dx+v]!=*p) continue;
                    if (!guard && speck(p,dx,v,x>=2 && x+2<w && y>=2 && y+2<h)) continue;
                    if (guard && (guard[k+dx]==0xffffffffu ||
                                  guard[k+v]==0xffffffffu)) continue;
                    /* Confirm a two-column step in the raster before
                       applying the shallower ANTIC colour-clock slope. */
                    wide=(!guard || guard[k]==0xff0000ffu) &&
                         p[v-dx]==edge && p[dx-v]==*p;
                    edge=paint[k+dx];
                    base=(y*factor+(dy>0 ? factor-1 : 0))*pitch+
                          x*factor+(dx>0 ? factor-1 : 0);
                    sx=-dx;
                    sy=-dy*pitch;
                    for (j=0; j<(factor+1)/2; ++j)
                        for (i=0; i+(wide ? 2 : 1)*j<(wide ? factor : (factor+1)/2); ++i) {
                            int pos=base+i*sx+j*sy;
                            int distance=wide ? 2*i+4*j+3-2*factor : 2*(i+j+1)-factor;
                            uint32_t c=distance<0 ? edge : midpoint(paint[k],edge);
                            if (distance==1) c=midpoint(paint[k],c);
                            else if (wide && distance==-1) c=midpoint(edge,midpoint(paint[k],edge));
                            changed+=dst[pos]!=c;
                            dst[pos]=c;
                        }
                }
        }
    }
    return changed;
}

/* Palette-preserving contour reconstruction. An Atari colour clock can
   cover two horizontal samples. Process the pair as a single rectangle
   only if all three surrounding rows confirm the same alignment. */
static int scale_Plus(const uint32_t *src, const uint32_t *paint,
                    const uint32_t *guard, uint32_t *dst,
            int w, int h, int factor, int curves)
{
    int x,y,changed=0,pitch=w*factor;
    if (factor<1 || factor>4) return 0;
    A2_Scale(paint,dst,w,h,factor);
    if (factor==1) return 0;
    for (y=1;y<h-1;++y) {
        int step;
        for (x=1;x<w-1;x+=step) {
            int k=y*w+x, dx, dy;
            const uint32_t *p=src+k;
            step=1;
            if (guard && guard[k]==0xffffffffu) continue;
            if (!(x&1) && x+3<w && p[0]==p[1] &&
                (!guard || (guard[k]==0xff0000ffu && guard[k+1]==guard[k]))) {
                int row;
                step=2;
                for (row=-1;row<=1;++row) {
                    const uint32_t *q=p+row*w;
                    if (q[-2]!=q[-1] || q[0]!=q[1] || q[2]!=q[3]) step=1;
                }
            }
            /* Preserve straight runs, checkerboards and isolated dots. */
            if (p[-step]==p[step] || p[-w]==p[w]) continue;
            for (dy=-1;dy<=1;dy+=2)
                for (dx=-1;dx<=1;dx+=2) {
                    int u=dx*step, v=dy*w, i,j,base;
                    int width=step*factor;
                    uint32_t edge=p[u];
                    int alongX,alongY,arc=0,ratio=2;
                    if (edge==*p || edge!=p[v]) continue;
                    if (!guard && speck(p,u,v,x>=2*step && x+2*step<w && y>=2 && y+2<h)) continue;
                    if (guard && (guard[k+u]==0xffffffffu ||
                                  guard[k+v]==0xffffffffu)) continue;
                    /* Follow the two arms beyond this junction. A continuous
                       arm extends the diagonal over the full long axis. */
                    alongX=p[v-u]==edge && p[-u]==*p;
                    alongY=p[u-v]==edge && p[-v]==*p;
                    /* Round only solid, two-colour convex corners. Longer
                       runs support a shallower tangent on staircase edges. */
                    if (curves && x>=2*step && x+2*step<w && y>=2 && y+2<h) {
                        arc=alongX && alongY && p[u+v]==edge && p[-u-v]==*p &&
                            p[-2*u]==*p && p[-2*v]==*p &&
                            p[v-2*u]==edge && p[u-2*v]==edge;
                        if ((alongX && !alongY && p[-2*u]==*p && p[v-2*u]==edge) ||
                            (alongY && !alongX && p[-2*v]==*p && p[u-2*v]==edge))
                            ratio=3;
                    }
                    if (!arc && alongX && alongY && p[u+v]!=*p) continue;
                    if (p[-u]!=*p && p[-v]!=*p && p[u+v]!=*p) continue;
                    base=(y*factor+(dy>0 ? factor-1 : 0))*pitch+
                        x*factor+(dx>0 ? width-1 : 0);
                    for (j=0;j<factor;++j)
                        for (i=0;i<width;++i) {
                            int a=2*i+1, b=(2*j+1)*step, pos;
                            int rx=2*width-a, ry=2*width-b;
                            int inside=arc ? rx*rx+ry*ry>4*width*width :
                                       alongX && !alongY ? 2*a+2*ratio*b<=(ratio+2)*width :
                                       alongY && !alongX ? 2*ratio*a+2*b<=(ratio+2)*width :
                                       a+b<width || (a+b==width && edge<*p);
                            if (!inside) break;
                            pos=base-dx*i-dy*j*pitch;
                            /* Select an adjacent painted sample of the
                               chosen material, never a post-scale overlay. */
                            {
                                int offset=i<j*step ? (dx<0 ? -1 : step) :
                                           v+(dx>0 ? step-1-i/factor : i/factor);
                                changed+=dst[pos]!=paint[k+offset];
                                dst[pos]=paint[k+offset];
                            }
                        }
                }
        }
    }
    return changed;
}

int A2_Render(const uint32_t *src, const uint32_t *paint, uint32_t *dst,
              int w, int h, int factor, int mode)
{
    if (mode==2 || mode==3) return scale_Plus(src,paint,NULL,dst,w,h,factor,mode==3);
    if (mode==1) return scale_HD(src,paint,NULL,dst,w,h,factor);
    A2_Scale(paint,dst,w,h,factor);
    return 0;
}

/* Explicit masks remain supported only for replaying historical dumps. */
int A2_HD(const uint32_t *src, const uint32_t *guard, uint32_t *dst,
          int w, int h, int factor)
{
    return scale_HD(src,src,guard,dst,w,h,factor);
}

int A2_Plus(const uint32_t *src, const uint32_t *guard, uint32_t *dst,
            int w, int h, int factor)
{
    return scale_Plus(src,src,guard,dst,w,h,factor,0);
}

int A2_Save(const char *path, const uint32_t *pixels, int w, int h)
{
    png_image image = {0};
    image.version = PNG_IMAGE_VERSION;
    image.width = w;
    image.height = h;
    image.format = PNG_FORMAT_BGRA;
    if (!png_image_write_to_file(&image, path, 0, pixels, 0, NULL)) {
        fprintf(stderr, "%s: %s\n", path, image.message);
        return 0;
    }
    return 1;
}
