/* GPL-2.0-or-later. Native-resolution height field and directional light. */
#include "materials.h"
#include <string.h>

enum { CAPACITY = 384*240 };
static uint8_t elevation[CAPACITY], distance_to_edge[CAPACITY];

/* Styles are palette hints, independent of title or object identity. */
int A2_ColourKind(uint32_t c)
{
    int r=(c>>16)&255, g=(c>>8)&255, b=c&255;
    int high=r>g ? r : g, low=r<g ? r : g;
    if (b>high) high=b;
    if (b<low) low=b;
    if (high<32 || (b>=r && b>=g && g>=192 && r>=96 && b-r>=30))
        return A2_NONE;
    if (high-low<30) return high>=144 ? A2_STONE : A2_METAL;
    if (b>=r && b>=g) return A2_WATER;
    if (g>r && g>b) return A2_LEAVES;
    if (r>=156 && g*4>=r*3 && b*2<r) return A2_GOLD;
    if (r>g && g>=b && r<180 && g*5>=r) return A2_EARTH;
    if (r>g && r>b && b*2<r) return A2_FIRE;
    return A2_STONE;
}

/* Reproducible lattice values, independent of emulation and host RNGs. */
static int grain(unsigned x, unsigned y)
{
    uint32_t n=x*0x9e3779b1u + y*0x85ebca77u;
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return (int)((n^(n>>16))&63u);
}

static int noise(int x, int y, int sx, int sy)
{
    int u=x/sx, v=y/sy, a=x%sx, b=y%sy;
    int u1=(u+1)%(A2_PERIOD/sx), v1=(v+1)%(A2_PERIOD/sy);
    int row0=grain(u,v)*(sx-a)+grain(u1,v)*a;
    int row1=grain(u,v1)*(sx-a)+grain(u1,v1)*a;
    return (row0*(sy-b)+row1*b)/(sx*sy);
}

static int kind(uint8_t cell) { return cell & 15; }
static int support(uint8_t cell)
{
    int dominant=(cell>>4)&7;
    return dominant ? dominant : kind(cell);
}

static int minimum(int a, int b) { return a<b ? a : b; }

/* Bright contiguous hot ink emits even when moving too fast to settle.
   Two sweeps propagate the strongest source, with bounded falloff. */
static uint8_t heat[CAPACITY];
static int hot(uint32_t c)
{
    int r=(c>>16)&255, g=(c>>8)&255, b=c&255;
    return r>=212 && g<204 && b<96 && r-g>=40;
}

static void lighting(const uint32_t *src, int w, int h)
{
    int i,x,y,any=0;
    memset(heat,0,w*h);
    for (y=1;y<h-1;++y)
        for (x=1;x<w-1;++x) {
            i=y*w+x;
            if (hot(src[i]) && (hot(src[i-1]) || hot(src[i+1])) &&
                (hot(src[i-w]) || hot(src[i+w]))) {
                heat[i]=36;
                any=1;
            }
        }
    if (!any) return;
    for (i=0;i<w*h;++i) {
        if (i%w && heat[i-1]>heat[i]+2) heat[i]=heat[i-1]-2;
        if (i>=w && heat[i-w]>heat[i]+3) heat[i]=heat[i-w]-3;
    }
    for (i=w*h-1;i>=0;--i) {
        if ((i+1)%w && heat[i+1]>heat[i]+2) heat[i]=heat[i+1]-2;
        if (i+w<w*h && heat[i+w]>heat[i]+3) heat[i]=heat[i+w]-3;
    }
}

static unsigned lit(unsigned c, int amount)
{
    return amount<0 ? c*(100+amount)/100 : c+(255-c)*amount/100;
}

int A2_Materials(const uint32_t *src, const uint8_t *map, uint32_t *dst,
                 int w, int h, int left, int top, int direction, A2_MaterialStats *stats)
{
    int x,y,i,changed=0;
    int dx=(direction&1) ? 1 : -1, dy=(direction&2) ? 1 : -1;
    *stats=(A2_MaterialStats){0};
    if (w<1 || w>384 || h<1 || h>240) return 0;
    memcpy(dst,src,w*h*sizeof(*dst));
    memset(elevation,0,w*h);
    lighting(src,w,h);
    /* Two passes give a four-pixel bevel. The support includes stipple
       holes, but only ink pixels receive colour in the final pass. */
    for (y=0;y<h;++y)
        for (x=0;x<w;++x) {
            i=y*w+x;
            distance_to_edge[i]=!map[i] ? 0 : 1+minimum(
                x && support(map[i-1])==support(map[i]) ? distance_to_edge[i-1] : 0,
                y && support(map[i-w])==support(map[i]) ? distance_to_edge[i-w] : 0);
        }
    for (y=h-1;y>=0;--y)
        for (x=w-1;x>=0;--x) {
            int d,z,px=(x+left)%A2_PERIOD,py=(y+top)%A2_PERIOD;
            i=y*w+x;
            if (!map[i]) continue;
            d=minimum(distance_to_edge[i],1+minimum(
                x+1<w && support(map[i+1])==support(map[i]) ? distance_to_edge[i+1] : 0,
                y+1<h && support(map[i+w])==support(map[i]) ? distance_to_edge[i+w] : 0));
            distance_to_edge[i]=d=minimum(d,4);
            switch (kind(map[i])) {
            case A2_METAL: z=112+noise(px,py,32,8)/2+grain(px/8,py)/3; break;
            case A2_EARTH: z=48+noise(px,py,16,8)+noise(px,py,4,4)/2+grain(px/2,py)/2; break;
            case A2_WATER: z=92+noise(px,py,12,3)/2; break;
            case A2_FIRE: z=68+noise(px,py,3,9)+grain(px,py/4)/3; break;
            case A2_LEAVES: z=48+noise(px,py,8,4)+noise(px,py,3,3)+grain(px/2,py/3)/2; break;
            case A2_GOLD: z=132+noise(px,py,8,8)/3; break;
            default: z=36+noise(px,py,16,16)+noise(px,py,6,6)+noise(px,py,3,3)/2+grain(px/2,py)/4;
            }
            if (map[i]&A2_GAP) z-=28;
            elevation[i]=(uint8_t)(z*d/4);
        }
    for (y=1;y<h-1;++y)
        for (x=1;x<w-1;++x) {
            int slope,shade,shadow=0,r,warm,fade;
            uint32_t c;
            i=y*w+x;
            c=src[i];
            if (!map[i] || (map[i]&A2_GAP)) continue;
            slope=(elevation[i-dx]-elevation[i+dx])+
                  (elevation[i-dy*w]-elevation[i+dy*w]);
            /* Trace towards the light, never across a material boundary. */
            for (r=1;r<=5;++r) {
                int xx=x+r*dx, yy=y+r*dy, k=yy*w+xx, excess;
                if (xx<0 || xx>=w || yy<0 || yy>=h || support(map[k])!=support(map[i])) break;
                excess=elevation[k]-elevation[i]-r*10;
                if (excess>shadow) shadow=excess;
            }
            if (shadow) ++stats->shadow;
            ++stats->pixels[kind(map[i])];
            if (kind(map[i])==A2_METAL || kind(map[i])==A2_GOLD) {
                stats->metal+=kind(map[i])==A2_METAL;
                shade=slope/3+(slope>18 && slope<52 ? 21 : 0);
            } else {
                stats->stone+=kind(map[i])==A2_STONE;
                shade=slope/3+(elevation[i]-112)/5;
            }
            shade-=minimum(24,shadow/2);
            if (kind(map[i])==A2_FIRE) shade=10+elevation[i]/7+slope/8;
            if (kind(map[i])==A2_WATER) shade=shade/2+(slope>8 ? 12 : 0);
            if (kind(map[i])==A2_GOLD) shade+=7;
            if (shade>38) shade=38;
            if (shade< -58) shade=-58;
            /* Ease in at crop boundaries where the tracking grid is incomplete. */
            fade=minimum(12,minimum(minimum(x,w-1-x),minimum(y,h-1-y)));
            shade=shade*fade/12;
            warm=heat[i]*fade/12;
            if (warm) ++stats->local;
            dst[i]=0xff000000u | (lit(lit((c>>16)&255,shade),warm)<<16)
                   | (lit(lit((c>>8)&255,shade),warm/2)<<8) | lit(c&255,shade);
            changed+=dst[i]!=c;
        }
    return changed;
}

void A2_HeightMap(uint32_t *dst, int w, int h)
{
    int i;
    for (i=0;i<w*h;++i) dst[i]=0xff000000u | elevation[i]*0x010101u;
}
