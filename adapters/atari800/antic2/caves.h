/* GPL-2.0-or-later. Optional offline-calibrated 4x artwork compositor. */
#ifndef A2_CAVES_H
#define A2_CAVES_H
#include <stdlib.h>
#include <stdio.h>
#include <png.h>
#include "style.h"
ArsStyle ars_style;
static int load_style(void)
{
    const char *path=getenv("ARS_STYLE");
    FILE *f=path ? fopen(path,"rb") : NULL;
    if (!f) return 0;
    int ok=fread(&ars_style,sizeof ars_style,1,f)==1 && fgetc(f)==EOF;
    fclose(f);
    return ok && ars_style.wall[0][0]>0 && ars_style.wall[1][0]>0 && ars_style.wall[1][0]<=24 && ars_style.first<ars_style.last && ars_style.last<=240;
}
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { CW=336, CH=240, CP=1344, CT=1254 };
#include "core/environment.h"
typedef struct {
    uint32_t magic,w,h,n,flash;
    ArsRegion regions[3];
    uint32_t blank,modes[CH],anchor[2][3],rect[4][4];
    uint32_t channel,score,height,width;
} CaveProfile;
static CaveProfile cave;
#include "bump.h"
static const uint8_t *bump_rock;
#include "suits.h"
static uint32_t *rock;
static int cave_load(const char *file,const char *asset)
{
    FILE *f=fopen(file,"rb");
    png_image im={0};
    int j,ok;
    if (!f) return 0;
    ok=fread(&cave,1,sizeof cave,f)==sizeof cave && cave.magic==0x31564e45 &&
       cave.w==CW && cave.h==CH && cave.n==3 && cave.flash<=100 &&
       cave.channel<=7 && cave.height<=CH && cave.width<=CW && fgetc(f)==EOF;
    fclose(f);
    if (!ok) return 0;
    for (j=0;j<2;j++)
        if (cave.anchor[j][0]>=CW || cave.anchor[j][1]>=CH) return 0;
    for (j=0;j<4;j++)
        if (cave.rect[j][2]>CW || cave.rect[j][3]>CH) return 0;
    for (j=0;j<3;j++) {
        const ArsRegion *r=cave.regions+j;
        if (r->start>=CH || r->end!=r->start+40 || r->end>CH ||
            (j && r->start<cave.regions[j-1].end) || r->count<1 || r->count>16 ||
            !r->lo || r->hi>64 || r->lo>r->hi || r->ambient>255 ||
            r->floor_boost>255 || r->limit>512) return 0;
    }
    im.version=PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&im,asset)) return 0;
    if (im.width!=CT || im.height!=CT) { png_image_free(&im); return 0; }
    im.format=PNG_FORMAT_BGRA;
    if (!load_style()) return 0;
    rock=malloc(PNG_IMAGE_SIZE(im));
    if (!rock) { png_image_free(&im); return 0; }
    if (!png_image_finish_read(&im,NULL,rock,0,NULL)) {
        free(rock); rock=NULL; return 0;
    }
    return 1;
}

static unsigned cave_mix(unsigned a,unsigned b,int t)
{
    return (a*(256-t)+b*t)>>8;
}

/* Shade the reconstructed silhouette. A different visible colour always
   wins over an occluded hardware pixel. Never enlarge a projectile. */
static void cave_detail(uint32_t *out,const uint8_t *obj)
{
    uint32_t rows[2][CP];
    int x,y;
    for (y=0;y<CH*4;y++) {
        uint32_t *strip=rows[y%2],*above=rows[1-y%2];
        const uint8_t *row=obj+y/4*CW;
        int first=0,last=CW-1;
        while (first<CW && row[first]<3) first++;
        if (first==CW) continue;
        while (row[last]<3) last--;
        memcpy(strip,out+y*CP,sizeof rows[0]);
        for (x=first*4;x<(last+1)*4;x++) {
            int k=y*CP+x,role=row[x/4];
            if (role<3) continue;
            uint32_t c=out[k]&0xffffffu,lo,hi;
            int left=0,right=0,t;
            if (role==5) {
                if (c==ars_style.ink[1][0]) out[k]=(y%4==1 || y%4==2)?ars_style.beam[0]:ars_style.beam[1];
                continue;
            }
            int index=role==3 ? 0 : 4;
            int stop=index+4;
            while (index<stop && c!=ars_style.ink[index][0]) index++;
            if (index==stop) continue;
            lo=ars_style.ink[index][1];
            hi=ars_style.ink[index][2];
            /* High byte is kept opaque. Sample from an unchanged strip. */
            while (left<24 && x>left && strip[x-left-1]==out[k]) left++;
            while (right<24 && x+right+1<CP && strip[x+right+1]==out[k]) right++;
            t=256*left/(left+right+1);
            t=t<88 ? 50+2*t : 226-(t-88);
            if (right==0) t=16;
            if (left==0) t=124;
            if (!y || obj[(y-1)/4*CW+x/4]<3 || above[x]!=out[k]) t=245;
            out[k]=0xff000000u|(cave_mix(lo>>16,hi>>16,t)<<16)|
                (cave_mix((lo>>8)&255,(hi>>8)&255,t)<<8)|cave_mix(lo&255,hi&255,t);
        }
    }
}

static int mine_enabled;
static uint32_t rubble[96*160];

/* Coverage comes from actual painted edges, including chipped corners. */
typedef struct { int16_t first[CP],last[CP]; uint32_t face[CP]; } MineSpan;

static inline void mine_mark(MineSpan *span,int x,int y,int start)
{
    if (y-start<32) span->face[x]|=1u<<(y-start);
    if (!span->first[x] || span->first[x]>y+1) span->first[x]=y+1;
    if (span->last[x]<y+1) span->last[x]=y+1;
}

/* Use the native ink as the midtone. Highlights approach white along
   the same hue, so a neutral room remains neutral at every light level. */
static inline int mine_tone(int channel,int exposure)
{
    if (exposure<128) return channel*exposure/128;
    return channel+(255-channel)*(exposure-128)/256;
}

static void mine_contacts(const uint32_t *p,uint32_t *out,const uint8_t *objects,
                          const MineSpan spans[3])
{
    for (int b=1;b<3;b++) {
        int upper=cave.regions[b-1].end*4,lower=cave.regions[b].start*4;
        if (lower-upper!=8) continue;
        for (int x=0;x<CP;x++) {
            int from=spans[b-1].last[x],to=spans[b].first[x]-1;
            if (from<upper-8 || to<lower || to>lower+8) continue;
            int y;
            for (y=from;y<to;y++) {
                int i=y/4*CW+x/4;
                if (objects[i] || (p[i]!=cave.blank && out[y*CP+x]!=cave.blank)) break;
            }
            if (y!=to) continue;
            /* Continue the lower stone into the two blank scanlines.
               Fade the occlusion down its face, leaving open shafts alone. */
            uint32_t mask=spans[b].face[x];
            for (y=from;y<to+19;y++) {
                int pos=y*CP+x;
                if (y>=to && !(mask&(1u<<(y-lower)))) break;
                if (y<to) {
                    int row=lower+12+(to-y);
                    if (row-lower>=32 || !(mask&(1u<<(row-lower)))) row=to;
                    int src=row*CP+x;
                    out[pos]=out[src];
                    if (bump_field) bump_field[pos]=bump_field[src];
                }
                int dist=y-from;
                int gain=dist<10 ? 128+dist*8 : 208+48*(dist-10)/(to+9-from);
                uint32_t c=out[pos];
                out[pos]=0xff000000u|((((c&0xff00ff)*gain)>>8)&0xff00ff)|
                    ((((c&0xff00)*gain)>>8)&0xff00);
            }
        }
    }
}



/* Keep the tapered rubble silhouette even when it shares the wall ink. */
typedef struct { int left,width; uint32_t ink; } MineWall;

/* Narrow rectangular walls use 16 columns. */
enum { WALL_LIMIT=2*(CW/16) };
static int mine_walls(const uint32_t *p,const uint8_t *objects,uint32_t middle,int flash,
                      MineWall *walls,uint8_t *reserved)
{
    int top=cave.regions[1].start,found=0;
    for (int pass=0;pass<2;pass++) {
        if (pass && (middle==ars_style.neutral || middle==cave.blank)) break;
        uint32_t ink=pass ? middle : ars_style.neutral;
        int left=0,count=0,cols[CW];
        for (int x=0;x<=CW;x++) {
            int n=0;
            if (x<CW) {
                for (int y=top;y<top+40;y++) {
                    int i=y*CW+x;
                    n+=p[i]==ink && !objects[i];
                }
                cols[x]=n;
            }
            if (n) { count+=n; continue; }
            int width=x-left;
            const uint32_t *a=ars_style.wall[0],*z=ars_style.wall[1];
            int pillar=width>=a[0] && width<=a[1] && count>=a[2] && count<=a[3] &&
                (!pass || (cols[left]<=a[4] && cols[x-1]<=a[4] && cols[left+width/2]>=a[5]));
            /* Distinguish the straight wall from a two-tile rock column.
               The original blast deliberately exposes native graphics. */
            int slab=!flash && width==z[0] && count>=z[2] && count<=z[3] &&
                     cols[left]>=z[4] && cols[x-1]>=z[4];
            if ((pillar || slab) && found<WALL_LIMIT) {
                walls[found++]=(MineWall){left,width,ink};
                memset(reserved+left,1,width);
            }
            count=0; left=x+1;
        }
    }
    return found;
}

static void mine_barrier(const uint32_t *p,uint32_t *out,const uint8_t *objects,
                         MineSpan *span,const MineWall *wall)
{
    int top=cave.regions[1].start,left=wall->left,width=wall->width;
    uint32_t ink=wall->ink;
    for (int j=0;j<160;j++) for (int k=0;k<width*4;k++) {
        int i=(top+j/4)*CW+left+k/4;
        if (objects[i] || (p[i]!=cave.blank && p[i]!=ink)) continue;
        int pos=(top*4+j)*CP+left*4+k;
        /* Crop the centre of the pile to keep both sides straight. */
        int u=width==(int)ars_style.wall[1][0] ? (96-4*width)/2+k : k*24/width;
        uint32_t c=rubble[j*96+u];
        if (ink!=ars_style.neutral && (c>>24)>=128) {
            int light=((c>>8)&255)+36;
            int r=mine_tone((ink>>16)&255,light);
            int g=mine_tone((ink>>8)&255,light);
            int b=mine_tone(ink&255,light);
            c=0xff000000u|(r<<16)|(g<<8)|b;
        }
        out[pos]=(c>>24)>=128 ? c|0xff000000u : cave.blank;
        if ((c>>24)>=128) mine_mark(span,left*4+k,top*4+j,top*4);
        bump_sprite(pos,c);
    }
}

/* Piecewise linear fractures at two scales. Use continuous screen
   coordinates so a ledge never restarts at an 8-pixel tile boundary. */
static int mine_noise(int pos,int span,unsigned seed)
{
    unsigned i=pos/span+seed, f=pos%span;
    unsigned a=i*2654435761u,b=a+2654435761u;
    a=((a^(a>>16))*2246822519u)>>24;
    b=((b^(b>>16))*2246822519u)>>24;
    return (a*(span-f)+b*f)/span;
}

static int mine_chip(int pos,unsigned seed)
{
    return (mine_noise(pos,23,seed)*3+mine_noise(pos,6,seed+57)*2+
            mine_noise(pos,2,seed+13))/256;
}

/* Return a soft bevel in artwork space, staying inside confirmed tiles. */
static int cave_draw(const uint32_t *p,uint32_t *out,const uint8_t *modes,
                     const uint8_t *objects,int *dark)
{
    enum { COL=42, CELLS=210 };
    int x,y,i,j,k,t,b,painted=0;
    uint8_t graphics[CW*CH]={0};
    for (y=0;y<CH;y++) if (cave.modes[y]!=modes[y]) return -1;
    for (j=0;j<2;j++) {
        const uint32_t *a=cave.anchor[j];
        if (p[a[1]*CW+a[0]]!=a[2]) return -1;
    }
    for (j=0;j<4;j++) {
        const uint32_t *r=cave.rect[j];
        for (y=(int)r[1];y>=0 && y<(int)r[3];y++)
            if (r[0]<r[2]) memset(graphics+y*CW+r[0],1,r[2]-r[0]);
    }
    for (i=0;i<CW*CH;i++) {
        if (graphics[i] && objects[i]!=2) continue;
        int pos=(i/CW)*4*CP+(i%CW)*4;
        for (j=0;j<4;j++) for (k=0;k<4;k++) out[pos+j*CP+k]=p[i];
    }
    uint32_t inks[3];
    cave_detail(out,objects);
    suit_draw(p,out,objects);
    for (b=0;b<3;b++) inks[b]=ars_ink(cave.regions+b,p,objects,CW,cave.blank,mine_enabled);
    /* Unlit ceiling and floor must not reveal a lit gallery. The middle
       band can still carry visible hazards and destructible walls. */
    *dark=ars_dark(cave.regions,inks,3,cave.blank);
    int bright=0;
    for (x=0;x<CW;x++) bright+=p[cave.regions[0].end*CW+x]!=cave.blank;
    int flash=(unsigned)bright*100>CW*cave.flash;
    MineWall walls[WALL_LIMIT];
    uint8_t reserved[CW]={0};
    int wall_count=mine_enabled ? mine_walls(p,objects,inks[1],flash,walls,reserved) : 0;
    MineSpan spans[3]={0};
    for (b=0;b<3;b++) {
        int start=cave.regions[b].start;
        uint32_t ink=inks[b];
        if (ink==cave.blank) continue;
        uint8_t tile[CELLS]={0};
        int queue[CELLS];
        for (t=0;t<CELLS;t++) {
            unsigned n=0;
            int base=(start+t/COL*8)*CW+t%COL*8;
            for (j=0;j<8;j++) for (k=0;k<8;k++) {
                i=base+j*CW+k;
                n+=p[i]==ink && !objects[i] && (b!=1 || !reserved[i%CW]);
            }
            tile[t]=n>=cave.regions[b].lo && n<=cave.regions[b].hi;
        }
        for (t=0;t<CELLS;t++) if (tile[t]==1) {
            int head=0,tail=1;
            queue[0]=t; tile[t]=2;
            while (head<tail) {
                int q=queue[head++],near[4]={q-1,q+1,q-COL,q+COL};
                for (j=0;j<4;j++) {
                    int r=near[j];
                    if (r<0 || r>=CELLS || (j<2 && q/COL!=r/COL) || tile[r]!=1) continue;
                    queue[tail++]=r; tile[r]=2;
                }
            }
            if ((unsigned)tail<cave.regions[b].cluster)
                for (j=0;j<tail;j++) tile[queue[j]]=0;
        }
        /* In open shafts a dithered lip can protrude two samples
           beyond a confirmed platform. Clear only isolated ink pairs
           along its edge, never tracked objects or blast fragments. */
        if (b==2 && inks[1]==cave.blank && !flash) {
            for (t=0;t<CELLS;t++) if (!tile[t]) {
                int lo=t%COL*8,hi=lo+8,n=0;
                int a=t%COL && tile[t-1],z=t%COL<COL-1 && tile[t+1];
                if (!a && !z) continue;
                int row=start+t/COL*8;
                for (y=row;y<row+8;y++) for (x=lo;x<hi;x++)
                    n+=p[y*CW+x]==ink;
                if (n!=2) continue;
                for (y=row;y<row+8;y++) for (x=lo;x<hi;x++) {
                    if (!(a && x<lo+2) && !(z && x>=hi-2)) continue;
                    if (objects[y*CW+x] || p[y*CW+x]!=ink) continue;
                    for (int v=0;v<4;v++) for (int u=0;u<4;u++)
                        out[(4*y+v)*CP+4*x+u]=cave.blank;
                }
            }
        }
        for (t=0;t<CELLS;t++) if (tile[t]) {
            int left=t%COL==0 || !tile[t-1],right=t%COL==COL-1 || !tile[t+1];
            int up=t<COL || !tile[t-COL],down=t>=CELLS-COL || !tile[t+COL];
            for (j=0;j<32;j++) {
                y=start*4+t/COL*32+j;
                int sy=y+(b*97);
                for (k=0;k<32;k++) {
                    x=t%COL*32+k; i=y/4*CW+x/4;
                    if ((b==1 && reserved[x/4]) || objects[i] || (p[i]!=ink && p[i]!=cave.blank)) continue;
                    int sx=x*11/12;
                    uint32_t c=rock[(sy%CT)*CT+sx];
                    int l=(int)((c>>8)&255);
                    int light=mine_enabled ? 201+b*25 : 150+b*24;
                    int tread=0;
                    if (!mine_enabled) {
                        if (up && j<10) light+=(10-j)*13;
                        if (down && j>18) light-=(j-18)*8;
                        if (left && k<9) light+=(9-k)*8;
                        if (right && k>22) light-=(k-22)*9;
                        if (light<42) light=42;
                    }
                    if (mine_enabled && ((up && j<20) || (down && j>=16) ||
                                         (left && k<16) || (right && k>=16))) {
                        /* Exposed faces only. Bevel inward and keep the original
                           collision plane and the width of every opening. */
                        int side=left && k<16 ? k : right && k>=16 ? 31-k : 64;
                        int d=side<16 ? side-mine_chip(y,17+x/32) : 64;
                        int top=up && j<20 ? j-mine_chip(x,41+b*31) : 64;
                        int bottom=down && j>=16 ? 31-j-mine_chip(x,97+b*31) : 64;
                        /* Keep the original coloured outer trim attached. */
                        if (!b && top<16 && y-j>=4 && p[i-(j/4+1)*CW]!=cave.blank)
                            top=j;
                        if (b==2 && bottom<16 && y+32-j<CH*4 && p[i+(8-j/4)*CW]!=cave.blank)
                            bottom=31-j;
                        if (x<16 || x>=CP-16) d=64;
                        int end=top<bottom ? top : bottom;
                        if (d<0 || end<0 || d+end<4) {
                            out[y*CP+x]=cave.blank;
                            continue;
                        }
                        if (top<16) {
                            /* Sample a compressed strip across the grain for
                               the worn tread. A broken lip shades the face. */
                            int lip=4+mine_chip(x,135+b*19)+(b==2 ? 2 : 0);
                            if (top<lip) {
                                int v=(sy+379+top*4)%CT;
                                c=rock[v*CT+sx];
                                tread=1;
                                l=(c>>8)&255;
                                light=245+mine_noise(x,17,29)/4;
                                if (!top || top==lip-1) light+=56;
                            } else if (top<lip+3) light-=42-(top-lip)*14;
                        }
                        if (d<7) light+=(left && k<16 ? 12 : -13)*(7-d);
                        if (bottom<9) light+=(bottom<2 ? 28 : -9*(9-bottom));
                        if (light<60) light=60;
                    }
                    l=l*light/256;
                    int r=l*(116+(int)((ink>>16)&255))/160;
                    int g=l*(116+(int)((ink>>8)&255))/160;
                    int z=l*(116+(int)(ink&255))/160;
                    if (mine_enabled) {
                        int exposure=ars_exposure(cave.regions+b,l,tread);
                        r=mine_tone((ink>>16)&255,exposure);
                        g=mine_tone((ink>>8)&255,exposure);
                        z=mine_tone(ink&255,exposure);
                        mine_mark(&spans[b],x,y,start*4);
                    }
                    out[y*CP+x]=0xff000000u|((r>255?255:r)<<16)|((g>255?255:g)<<8)|(z>255?255:z);
                    if (bump_field) {
                        int height=bump_rock ? bump_rock[(sy%CT)*CT+sx] : (int)((c>>8)&255);
                        bump_field[y*CP+x]=256+height;
                    }
                    painted++;
                }
            }
        }
    }
    if (mine_enabled) {
        for (int w=0;w<wall_count;w++) mine_barrier(p,out,objects,&spans[1],&walls[w]);
        mine_contacts(p,out,objects,spans);
    }
    return painted ? painted : wall_count;
}
#endif
