/* GPL-2.0-or-later. Read-only raster evidence for the SDL2 front end. */
#include "observer.h"
#include "materials.h"
#include <string.h>
#include <stdlib.h>
#include <limits.h>

enum { HEIGHT = 240, WIDTH = 384, BAND = 8, HISTORY = 64, LIMIT = 16384 };
typedef struct {
    int dl, ir, mode, row, h, v, dma, source;
} Line;
typedef struct { int y, x, reg, value; } Event;
typedef struct { int dx, dy, valid; } Motion;
static Line lines[HEIGHT];
static Event events[LIMIT];
static Event graf[LIMIT];
static int dma_pm[HEIGHT][8],dma_used,graf_used,graf_dropped;
void A2_Dma(int y,int base,int single,int a,int b,int c,int d,int m)
{
    int row[8]={y,base,single,a,b,c,d,m};
    if (y>=8 && y<HEIGHT+8 && dma_used<HEIGHT)
        memcpy(dma_pm[dma_used++],row,sizeof row);
}
void A2_Graf(int y,int x,int reg,int value)
{
    if (graf_used<LIMIT) graf[graf_used++]=(Event){y,x,reg,value};
    else graf_dropped++;
}
static int current, used, dropped, dl, source, width, height, left, top;
static uint32_t previous[WIDTH * HEIGHT];
static Motion history[HISTORY][HEIGHT/BAND];
static int next, samples, have_previous;
int A2_Recording;


/* Only accept a material if four adjacent 8x8 cells agree. Each cell
   must contain the same stable ink over a dark, neutral background. */
enum { GRID = WIDTH/8, CELLS = GRID*(HEIGHT/8) };
static uint32_t ink[CELLS], surface[CELLS];
static unsigned char age[CELLS];

/* One GTIA byte describes two screen pixels. Copy only the rendered span:
   a mid-line register write can replace the rest of the PM buffer. */
static uint8_t pm[HEIGHT][WIDTH/2], fixed[HEIGHT/BAND], scrolling[HEIGHT/BAND];
typedef struct { int channel, x, y, right, bottom, dx, dy, age, id; } Track;
enum { MAX_TRACKS = 128 };
static Track tracks[MAX_TRACKS], old[MAX_TRACKS];
static int count, overflow, serial;
int A2_Overflow(void) { return overflow || graf_dropped; }

void A2_PM(const uint8_t *row, int start, int end)
{
    if (start < 0) start = 0;
    if (end > WIDTH/2) end = WIDTH/2;
    if (current >= 0 && current < HEIGHT && end > start)
        memcpy(pm[current]+start,row+start,end-start);
}

static int mask(int x, int y)
{
    return pm[top+y][(left+x)/2];
}

/* Exact post-expansion occupancy, before RGB and priority composition.
   One bit per native raster sample, row-major, most significant bit first. */
int A2_GetPattern(int index,A2_Pattern *out)
{
    int x,y,k=0;
    Track t;
    if (index<0 || index>=count) return 0;
    t=tracks[index];
    *out=(A2_Pattern){.channel=t.channel,.x=t.x,.y=t.y,
                      .w=t.right-t.x+1,.h=t.bottom-t.y+1};
    if (out->w>64 || out->h>64) return -1;
    for (y=t.y;y<=t.bottom;y++)
        for (x=t.x;x<=t.right;x++,k++) {
            int bits=mask(x,y);
            if (bits & ~(1<<t.channel)) {
                out->overlap=1;
                out->other[k/8]|=128>>(k%8);
            }
            if (bits & (1<<t.channel)) out->bits[k/8]|=128>>(k%8);
        }
    return 1;
}

void A2_Patterns(FILE *out)
{
    A2_Pattern p;
    int i,j,n=0;
    fputc('[',out);
    for (i=0;i<count;i++) {
        if (A2_GetPattern(i,&p)!=1) continue;
        fprintf(out,"%s[%d,%d,%d,%d,%d,%d,\"",n++?",":"",p.channel,p.x,p.y,p.w,p.h,p.overlap);
        for (j=0;j<(p.w*p.h+7)/8;j++) fprintf(out,"%02x",p.bits[j]);
        fputs("\"]",out);
    }
    fputc(']',out);
}

static void track_objects(void)
{
    int last[8], n = count, x, y, c, i;
    memcpy(old,tracks,n*sizeof(*old));
    count = overflow = 0;
    for (c=0; c<8; ++c) last[c] = -1;
    for (y=0; y<height; ++y) {
        for (x=0; x<width; ++x) {
            int bits = mask(x,y);
            for (c=0; bits; ++c, bits>>=1) {
                Track *t;
                if (!(bits&1)) continue;
                t = last[c]<0 ? NULL : &tracks[last[c]];
                if (!t || y-t->bottom>2 || x<t->x-16 || x>t->right+16) {
                    if (count == MAX_TRACKS) { overflow = 1; continue; }
                    last[c] = count++;
                    tracks[last[c]] = (Track){c,x,y,x,y,0,0,1,0};
                } else {
                    if (x<t->x) t->x=x;
                    if (x>t->right) t->right=x;
                    t->bottom=y;
                }
            }
        }
    }
    for (i=0; i<count; ++i) {
        Track *t = &tracks[i];
        int j, best = 17, index = -1;
        for (j=0; j<n; ++j) {
            int d;
            if (!old[j].id || old[j].channel != t->channel) continue;
            d = abs(t->x-old[j].x)+abs(t->y-old[j].y);
            if (d<best) { best=d; index=j; }
            else if (d==best) index = -1;
        }
        if (index<0) {
            if (serial==INT_MAX) serial=0;
            t->id=++serial;
        } else {
            Track *a = &old[index];
            t->id=a->id;
            a->id=0;
            t->dx=t->x-a->x;
            t->dy=t->y-a->y;
            t->age=a->age<65535 ? a->age+1 : 65535;
        }
    }
}

/* A stable strip at the edge of a scrolling scene may be a status panel. */
static void panels(void)
{
    int i, j, bands=(height+BAND-1)/BAND, moving=0;
    memset(fixed,0,sizeof fixed);
    memset(scrolling,0,sizeof scrolling);
    if (samples<16) return;
    for (i=0; i<bands; ++i) {
        int still=0, scroll=0;
        for (j=0; j<16; ++j) {
            Motion m=history[(next+HISTORY-1-j)%HISTORY][i];
            if (!m.valid) continue;
            if (m.dx || m.dy) ++scroll;
            else ++still;
        }
        scrolling[i]=scroll>=3;
        /* Ignore tickers and other edge-only motion. */
        if (scroll>=3 && i>=bands/4 && i<bands-bands/4) ++moving;
        fixed[i]=(i<bands/4 || i>=bands-bands/4) && still>=14 && !scroll;
    }
    if (moving<2) memset(fixed,0,sizeof fixed);
}

void A2_Map(const uint32_t *src, uint32_t *dst)
{
    int x,y;
    for (y=0; y<height; ++y)
        for (x=0; x<width; ++x) {
            int i=y*width+x, bits=mask(x,y);
            uint32_t c=0xff000000u|((src[i]&0xfcfcfcu)>>2);
            if (bits&15) c=0xff00e5ffu;
            else if (bits) c=0xffff5080u;
            else if (fixed[y/BAND]) c=0xff805600u+((src[i]&0xfefefeu)>>1);
            else if (surface[(y/8)*GRID+x/8]==src[i]) c=0xff45d885u;
            else if (scrolling[y/BAND]) c=0xff302080u+((src[i]&0xfefefeu)>>1);
            dst[i]=c;
        }
}

static uint32_t material(const uint32_t *p, int x, int y)
{
    int i, j, count = 0;
    uint32_t colour = 0;
    for (j=y; j<y+8; ++j) {
        Line l = lines[top+j];
        if (l.mode < 4 || l.source < 0) return 0;
        for (i=x; i<x+8; ++i) {
            uint32_t c = p[j*width+i];
            if (c == previous[j*width+i] && !(c & 0x00e0e0e0u)) continue;
            if (c != previous[j*width+i] || (colour && c != colour)) return 0;
            colour = c;
            ++count;
        }
    }
    return count >= 24 && count <= 60 ? colour : 0;
}

static void segment(const uint32_t *p)
{
    int x, y;
    memset(surface,0,sizeof surface);
    for (y=0; y<height/8; ++y)
        for (x=0; x<width/8; ++x) {
            int k = y*GRID+x;
            uint32_t c = material(p,x*8,y*8);
            if (!c || ink[k] != c) age[k] = 0;
            ink[k] = c;
            if (c && age[k] < 4) ++age[k];
            if (x && y && age[k] == 4 && age[k-1] == 4 &&
                age[k-GRID] == 4 && age[k-GRID-1] == 4 &&
                c == ink[k-1] && c == ink[k-GRID] && c == ink[k-GRID-1])
                surface[k] = surface[k-1] = surface[k-GRID] = surface[k-GRID-1] = c;
        }
}

/* Vote on translated patches in the central playfield. Repetitive
   textures can match many offsets, so require a distinct winner. */
enum { BLOCK=4, STRIDE=WIDTH/BLOCK, BLOCKS=STRIDE*(HEIGHT/BLOCK), RANGE=16 };
static uint8_t settled[BLOCKS];
static int phase_x,phase_y,shift_x,shift_y;

static void estimate_shift(const uint32_t *p)
{
    int votes[2][2*RANGE+1]={{0}};
    int x,y,axis,d,changed=0,total=0,best=0,second=0;
    shift_x=shift_y=0;
    for (y=RANGE;y+RANGE+4<=height;y+=8)
        for (x=RANGE;x+RANGE+12<=width;x+=16) {
            int k=y*width+x;
            ++total;
            if (!memcmp(p+k,previous+k,12*sizeof(*p)) &&
                !memcmp(p+k+3*width,previous+k+3*width,12*sizeof(*p))) continue;
            ++changed;
            for (axis=0;axis<2;++axis)
                for (d=-RANGE;d<=RANGE;++d) {
                    int q=k-d*(axis ? width : 1);
                    if (d && !memcmp(p+k,previous+q,12*sizeof(*p)) &&
                        !memcmp(p+k+3*width,previous+q+3*width,12*sizeof(*p)))
                        ++votes[axis][d+RANGE];
                }
        }
    for (axis=0;axis<2;++axis)
        for (d=-RANGE;d<=RANGE;++d) {
            int n=votes[axis][d+RANGE];
            if (n>best) {
                second=best; best=n;
                shift_x=axis ? 0 : d;
                shift_y=axis ? d : 0;
            } else if (n>second) second=n;
        }
    if (best<4 || best*6<total || best*2<changed || best-second<2) {
        shift_x=shift_y=0;
        /* Discard an unrelated scene's origin after a hard cut. */
        if (total && changed*5>total*4 && best*8<total) {
            phase_x=phase_y=0;
            memset(settled,0,sizeof settled);
        }
    }
}

void A2_Origin(int *x, int *y)
{
    *x=phase_x;
    *y=phase_y;
}

static int grid_start(int phase)
{
    return (BLOCK-phase%BLOCK)%BLOCK;
}

static void settle(const uint32_t *p)
{
    uint8_t now[BLOCKS]={0};
    int x,y,j;
    estimate_shift(p);
    /* Keep phase bounded; the procedural textures wrap at this period. */
    phase_x=(phase_x-shift_x+A2_PERIOD)%A2_PERIOD;
    phase_y=(phase_y-shift_y+A2_PERIOD)%A2_PERIOD;
    for (y=grid_start(phase_y);y+BLOCK<=height;y+=BLOCK)
        for (x=grid_start(phase_x);x+BLOCK<=width;x+=BLOCK) {
            int k=(y/BLOCK)*STRIDE+x/BLOCK;
            int ox=x-shift_x,oy=y-shift_y,prior;
            if (ox<0 || oy<0 || ox+BLOCK>width || oy+BLOCK>height) continue;
            prior=(oy/BLOCK)*STRIDE+ox/BLOCK;
            for (j=0;j<BLOCK;++j)
                if (memcmp(p+(y+j)*width+x,previous+(oy+j)*width+ox,
                           BLOCK*sizeof(*p))) break;
            if (j==BLOCK) now[k]=settled[prior]<4 ? settled[prior]+1 : 4;
        }
    memcpy(settled,now,sizeof settled);
}

/* A stippled skyline can border an uninterrupted flat fill. Reject the
   connected style as a whole instead of embossing just its ragged rim. */
static void reject_flat_fields(uint8_t *candidate, const uint8_t *solid)
{
    enum { REJECTED=128 };
    uint16_t queue[BLOCKS];
    int k,run=0,head=0,tail=0;
    for (k=0;k<BLOCKS;++k) {
        if (k%STRIDE==0 || candidate[k]!=candidate[k-1]) run=0;
        run=solid[k] ? run+1 : 0;
        if (run==6) queue[tail++]=k;
    }
    for (k=0;k<tail;++k) candidate[queue[k]]|=REJECTED;
    while (head<tail) {
        int i=queue[head++], j;
        int near[4]={i-1,i+1,i-STRIDE,i+STRIDE};
        uint8_t style=candidate[i]&15;
        for (j=0;j<4;++j) {
            int n=near[j];
            if (n<0 || n>=BLOCKS || (j<2 && n/STRIDE!=i/STRIDE)) continue;
            if (candidate[n]==style) {
                candidate[n]|=REJECTED;
                queue[tail++]=n;
            }
        }
    }
    for (k=0;k<BLOCKS;++k)
        if (candidate[k]&REJECTED) candidate[k]=0;
}

void A2_SurfaceMask(const uint32_t *src, uint8_t *map, int w, int h)
{
    uint8_t candidate[BLOCKS]={0}, textured[BLOCKS]={0}, solid[BLOCKS]={0};
    uint8_t eligible[HEIGHT]={0};
    uint32_t bg;
    int x,y;
    memset(map,0,w*h);
    if (!samples || w!=width || h!=height) return;
    /* A uniform dark border can be chromatic. Never infer the backdrop
       from a bright or ambiguous pair of corners. */
    bg=src[0];
    if (bg!=src[w-1] || (bg&0x00c0c0c0u)) bg=0;
    for (y=0;y<h;) {
        int start=y,mode=lines[top+y].mode;
        do { ++y; } while (y<h && lines[top+y].mode==mode);
        /* Exclude short, detached character panels from lighting only. */
        if (mode<4 || y-start<16) continue;
        if (mode<=7 && y-start<=32 && (start==0 || lines[top+start-1].mode<2)
            && (y==h || lines[top+y].mode<2)) continue;
        memset(eligible+start,1,y-start);
    }
    for (y=grid_start(phase_y);y+BLOCK<=h;y+=BLOCK)
        for (x=grid_start(phase_x);x+BLOCK<=w;x+=BLOCK) {
            int k=(y/BLOCK)*STRIDE+x/BLOCK;
            int i,j,n=0,valid=1, votes[A2_KINDS]={0}, winner=0;
            int uniform=1;
            if (fixed[y/BAND]) continue;
            for (j=y;j<y+BLOCK;++j) {
                if (!eligible[j] || lines[top+j].source<0) { valid=0; break; }
                for (i=x;i<x+BLOCK;++i) {
                    uint32_t c=src[j*w+i];
                    int kind=A2_ColourKind(c);
                    if (c!=src[y*w+x]) uniform=0;
                    if (mask(i,j) || c==bg || !kind) continue;
                    if (++votes[kind]>votes[winner]) winner=kind;
                    ++n;
                }
            }
            if (valid && n>=5) {
                candidate[k]=winner;
                textured[k]=n<16;
                solid[k]=uniform && n==16;
            }
        }
    reject_flat_fields(candidate,solid);
    for (x=0;x<BLOCKS;++x) if (settled[x]<4) candidate[x]=0;
    for (y=grid_start(phase_y);y+BLOCK<=h;y+=BLOCK)
        for (x=grid_start(phase_x);x+BLOCK<=w;x+=BLOCK) {
            int k=(y/BLOCK)*STRIDE+x/BLOCK;
            int a,b,i,j,group=0;
            uint8_t kind=candidate[k];
            if (!kind) continue;
            /* Reject thin runs. Require an adjacent matching 2x2 group. */
            for (a=-1;a<=1;a+=2)
                for (b=-1;b<=1;b+=2) {
                    int other=k+b*STRIDE;
                    if (x+a*BLOCK<0 || x+a*BLOCK>=w || other<0 || other>=BLOCKS) continue;
                    if (candidate[k+a]==kind && candidate[other]==kind &&
                        candidate[other+a]==kind &&
                        (textured[k] || textured[k+a] || textured[other] || textured[other+a]))
                        group=1;
                }
            if (!group) continue;
            for (j=y;j<y+BLOCK;++j)
                for (i=x;i<x+BLOCK;++i) {
                    uint32_t c=src[j*w+i];
                    if (!mask(i,j)) {
                        int actual=c==bg ? A2_NONE : A2_ColourKind(c);
                        /* Shared bevel across a dithered block, per-ink shading. */
                        map[j*w+i]=!actual ? kind|A2_GAP :
                            actual==kind ? kind : actual|(kind<<4);
                    }
                }
        }
}

static unsigned light(unsigned c, int amount)
{
    return amount > 0 ? c + ((255-c)*amount)/100 : c*(100+amount)/100;
}

int A2_Relief(const uint32_t *src, uint32_t *dst, int w, int h)
{
    int x, y, changed = 0;
    memcpy(dst,src,w*h*sizeof(*dst));
    if (!samples || width != w || height != h) return 0;
    for (y=1; y<h-1; ++y)
        for (x=1; x<w-1; ++x) {
            int i = y*w+x, k = (y/8)*GRID+x/8;
            uint32_t c = src[i];
            int shade;
            if (surface[k] != c || fixed[y/BAND] || mask(x,y)) continue;
            /* Directional light from upper left, confined to original ink. */
            shade = 4 + 16*(src[i-w]!=c) + 8*(src[i-1]!=c)
                      - 17*(src[i+w]!=c) - 9*(src[i+1]!=c);
            dst[i] = 0xff000000u | (light((c>>16)&255,shade)<<16)
                   | (light((c>>8)&255,shade)<<8) | light(c&255,shade);
            changed += dst[i] != c;
        }
    return changed;
}

void A2_Clear(void)
{
    count = overflow = 0;
    memset(fixed,0,sizeof fixed);
    memset(scrolling,0,sizeof scrolling);
    phase_x=phase_y=shift_x=shift_y=0;
    memset(settled,0,sizeof settled);
    memset(age,0,sizeof age);
    memset(surface,0,sizeof surface);
    next = samples = have_previous = A2_Recording = 0;
}

void A2_Begin(int drawing)
{
    if (!drawing || !A2_Wanted()) {
        A2_Clear();
        return;
    }
    dma_used=graf_used=graf_dropped=0;
    memset(pm,0,sizeof pm);
    A2_Recording = 1;
    used = dropped = 0;
    current = dl = source = -1;
}

void A2_Instruction(int address)
{
    dl = address;
}

void A2_Line(int y, int ir, int mode, int row, int h, int v, int dma)
{
    if (y < 8 || y >= HEIGHT + 8) return;
    current = y-8;
    if (mode < 2) source = -1;
    lines[y-8] = (Line){dl, ir, mode, row, h, v, dma, (dma & 3) ? source : -1};
}

void A2_Load(int address)
{
    source = address;
    /* The cycle-exact path can increment ypos before finishing this line. */
    if (current >= 0) lines[current].source = address;
}

void A2_Colour(int y, int x, int reg, int value)
{
    if (used == LIMIT) { ++dropped; return; }
    events[used++] = (Event){y, x, reg, value};
}

/* Compare the same interior for every candidate. Reject ambiguous motion. */
static Motion match(const uint32_t *p, int y, int rows)
{
    Motion result = {0,0,0};
    int axis, shift, r;
    /* Leave room for both the display border and the candidate shift. */
    int margin = width>=128 ? 16 : 8;
    if (width <= 16) return result;
    for (axis = 0; axis < 2; ++axis) {
        for (shift = -8; shift <= 8; ++shift) {
            int dx = axis ? 0 : shift, dy = axis ? shift : 0;
            if ((axis && !shift) || y-dy < 0 || y+rows-dy > height) continue;
            for (r = y; r < y+rows; ++r)
                if (memcmp(p+r*width+margin, previous+(r-dy)*width+margin-dx,
                           (width-2*margin)*sizeof(*p))) break;
            if (r != y+rows) continue;
            if (!shift) return (Motion){0,0,1};
            if (result.valid) {
                /* A stationary match still takes precedence on periodic images. */
                result.valid = -1;
            } else result = (Motion){dx,dy,1};
        }
    }
    return result.valid == 1 ? result : (Motion){0,0,0};
}

void A2_Analyse(const uint32_t *p, int w, int h, int x, int y)
{
    int r;
    if (!A2_Recording) { A2_Clear(); return; }
    A2_Recording = 0;
    if (w != width || h != height || x != left || y != top) A2_Clear();
    width = w; height = h; left = x; top = y;
    if (have_previous) {
        settle(p);
        segment(p);
        for (r = 0; r < h; r += BAND)
            history[next][r/BAND] = match(p, r, h-r < BAND ? h-r : BAND);
        next = (next+1)%HISTORY;
        if (samples < HISTORY) ++samples;
    }
    track_objects();
    panels();
    memcpy(previous,p,w*h*sizeof(*p));
    have_previous = 1;
}

void A2_Write(FILE *out)
{
    int i, j;
    fprintf(out,",\"scroll\":[%d,%d],\"texture_origin\":[%d,%d]",shift_x,shift_y,phase_x,phase_y);
    fprintf(out,",\"left\":%d,\"top\":%d,\"lines\":[",left,top);
    for (i=0; i<height; ++i) {
        Line l = lines[top+i];
        fprintf(out,"%s[%d,%d,%d,%d,%d,%d,%d,%d,%d]",i?",":"",
                top+i+8,l.dl,l.ir,l.mode,l.row,l.h,l.v,l.dma,l.source);
    }
    fprintf(out,"],\"dropped\":%d,\"colours\":[",dropped);
    for (i=0; i<used; ++i) {
        Event e = events[i];
        fprintf(out,"%s[%d,%d,%d,%d]",i?",":"",e.y,e.x,e.reg,e.value);
    }
    fprintf(out,"],\"samples\":%d,\"bands\":[",samples);
    for (i=0; i<height; i+=BAND) {
        int still=0, moving=0;
        Motion last = {0,0,0};
        for (j=0; j<samples; ++j) {
            last = history[(next+HISTORY-samples+j)%HISTORY][i/BAND];
            if (last.valid) {
                if (last.dx || last.dy) ++moving;
                else ++still;
            }
        }
        fprintf(out,"%s[%d,%d,%d,%d,%d,%d]",i?",":"",i,still,moving,
                last.valid,last.dx,last.dy);
    }
    fprintf(out,"],\"tracks_truncated\":%d,\"tracks\":[",overflow);
    for (i=0; i<count; ++i) {
        Track t=tracks[i];
        fprintf(out,"%s[%d,%d,%d,%d,%d,%d,%d,%d,%d]",i?",":"",
                t.id,t.channel,t.x,t.y,t.right-t.x+1,t.bottom-t.y+1,t.dx,t.dy,t.age);
    }
    fputs("],\"pm_patterns\":",out);
    A2_Patterns(out);
    fputs(",\"pm_dma\":[",out);
    for (i=0;i<dma_used;i++) {
        int *v=dma_pm[i];
        fprintf(out,"%s[%d,%d,%d,%d,%d,%d,%d,%d]",i?",":"",v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]);
    }
    fprintf(out,"],\"graf_dropped\":%d,\"graf_writes\":[",graf_dropped);
    for (i=0;i<graf_used;i++) {
        Event e=graf[i];
        fprintf(out,"%s[%d,%d,%d,%d]",i?",":"",e.y,e.x,e.reg,e.value);
    }
    fprintf(out,"],\"protected_bands\":[");
    for (i=0,j=0; i<height; i+=BAND)
        if (fixed[i/BAND]) fprintf(out,"%s%d",j++?",":"",i);
    fputc(']',out);
}

#include "costume.h"
/* Export only already observed geometry. 2 marks temporary score text. */
void A2_CaveObjects(const uint32_t *p, uint8_t *modes, uint8_t *objects,
                    unsigned channel, uint32_t ink, unsigned rows, unsigned columns)
{
    int i,x,y;
    memset(objects,0,width*height);
    for (y=0;y<height;y++) modes[y]=lines[top+y].mode;
    for (i=0;i<count;i++) {
        const Track *t=&tracks[i];
        int text=(unsigned)t->channel==channel && (unsigned)(t->bottom-t->y+1)==rows &&
            (unsigned)(t->right-t->x+1)>=columns;
        for (y=t->y;text && y<=t->bottom;y++) {
            for (x=t->x;x<=t->right;x++) if (p[y*width+x]==ink) break;
            if (x>t->right) text=0;
        }
        int role=width==336 ? cave_role(p,t->channel,t->x,t->y,
                    t->right-t->x+1,t->bottom-t->y+1) : 1;
        for (y=t->y-text;y<=t->bottom+text;y++)
            for (x=t->x-text;x<=t->right+text;x++)
                if (y>=0 && y<height && x>=0 && x<width && objects[y*width+x]!=2 &&
                    (text || role==3 || role==4 || (mask(x,y)&(1<<t->channel))))
                    objects[y*width+x]=text ? 2 : role;
    }
}
