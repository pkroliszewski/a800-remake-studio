/* GPL-2.0-or-later. A2P1: bounded, data-only sprite packs. */
#ifndef A2_PACK_H
#define A2_PACK_H
#include <png.h>
#include "observer.h"
#include "bump.h"
#include <stdlib.h>
#include <string.h>
enum { PACK_MAX=512, PACK_BYTES=64*1024*1024 };
typedef struct {
    uint32_t channel,w,h,matte,source;
    uint8_t bits[A2_PATTERN_LIMIT/8];
    uint32_t *rgba;
} PackSprite;
typedef struct { unsigned count; PackSprite sprite[PACK_MAX]; } Pack;
static Pack pack;
/* Optional per-frame matte behind transparent sprite pixels. */
static const uint32_t *pack_backdrop;
static int pack_begin,pack_end;
static inline uint32_t pack_matte(const PackSprite *s,int pos)
{
    return pack_backdrop && pos>=pack_begin && pos<pack_end ? pack_backdrop[pos] : s->matte;
}
typedef struct { uint32_t pc,zp,page,length,channel; } CopyRule;
typedef struct { unsigned source,base,left,top,next,frame,first_x; } CopyTag;
static CopyRule rule;
static CopyTag pending,ready;
static int source_hits;

/* One descending STA abs,X copy loop. Index is the source offset in Y.
   Observe only values already used by the CPU, keeping RAM untouched. */
static void pack_note(unsigned addr,unsigned index,unsigned value,unsigned pointer,unsigned frame,unsigned x)
{
    if (index+1==rule.length)
        pending=(CopyTag){pointer,addr-index,8,rule.length,rule.length,frame,x};
    /* X wraps at zero. STA absolute,X then lands one page higher
       for the clipped rows, even though Y still walks the same pose. */
    unsigned offset=rule.length-1-index;
    unsigned wrapped=offset>pending.first_x ? 256u : 0u;
    if (index>=rule.length || pending.next!=index+1 ||
        x!=((pending.first_x-offset)&255u) || pending.base+index+wrapped!=addr ||
        pending.source!=pointer || pending.frame!=frame || pending.base<rule.page ||
        pending.base+rule.length>rule.page+256) {
        pending=(CopyTag){0};
        return;
    }
    pending.next=index;
    if (value) {
        unsigned x=0;
        while (x<8 && !(value&(128u>>x))) x++;
        if (x<pending.left) pending.left=x;
        pending.top=index;
    }
}

static void pack_latch(unsigned frame)
{
    ready=(CopyTag){0};
    if (pending.source && !pending.next && pending.frame+1==frame && pending.left<8)
        ready=pending;
    pending=(CopyTag){0};
}
static void pack_clear(void)
{
    while (pack.count) free(pack.sprite[--pack.count].rgba);
}
static int pack_load(const char *path)
{
    FILE *f=fopen(path,"rb");
    uint32_t header[2],sum=0;
    int success=0;
    if (!f) return 0;
    pack_clear();
    rule=(CopyRule){0};
    if (fread(header,1,8,f)!=8 || (memcmp(header,"A2P1",4) && memcmp(header,"A2P2",4)) ||
        header[1]>PACK_MAX || !header[1]) goto done;
    if (!memcmp(header,"A2P2",4)) {
        if (fread(&rule,4,5,f)!=5 || !rule.pc || rule.pc>65535 || rule.zp>254 ||
            rule.page>65280 || (rule.page&255) || !rule.length || rule.length>64 ||
            rule.channel>3) goto done;
    }
    while (pack.count<header[1]) {
        PackSprite *s=&pack.sprite[pack.count];
        uint32_t a[5],size;
        uint8_t *png;
        png_image im={0};
        if (fread(a,4,5,f)!=5 || a[0]>7 || !a[1] || !a[2] ||
            a[1]>64 || a[2]>64 || a[3]>0xffffff || !a[4] || a[4]>1048576) goto done;
        s->channel=a[0]; s->w=a[1]; s->h=a[2]; s->matte=0xff000000u|a[3];
        s->source=0;
        if (rule.pc && (fread(&s->source,4,1,f)!=1 || s->source>65535 ||
            (s->source && s->channel!=rule.channel))) goto done;
        size=(a[1]*a[2]+7)/8;
        if (fread(s->bits,1,size,f)!=size) goto done;
        png=malloc(a[4]);
        if (!png) goto done;
        im.version=PNG_IMAGE_VERSION;
        if (fread(png,1,a[4],f)!=a[4] || !png_image_begin_read_from_memory(&im,png,a[4]) ||
            im.width!=s->w*4 || im.height!=s->h*4 ||
            (sum+=s->w*s->h*64)>PACK_BYTES || !(s->rgba=malloc(s->w*s->h*64))) {
            png_image_free(&im); free(png); goto done;
        }
        pack.count++;
        im.format=PNG_FORMAT_BGRA;
        if (!png_image_finish_read(&im,NULL,s->rgba,0,NULL)) { free(png); goto done; }
        free(png);
    }
    success=fgetc(f)==EOF && !ferror(f);
done:
    fclose(f);
    if (!success) pack_clear();
    return success;
}

static uint32_t pack_blend(uint32_t src,uint32_t dst)
{
    unsigned a=src>>24,b=255-a,j;
    uint32_t c=0xff000000u;
    if (!a) return dst;
    if (a==255) return src;
    for (j=0;j<=16;j+=8)
        c|=((((src>>j)&255)*a+((dst>>j)&255)*b+127)/255)<<j;
    return c;
}

/* Use the frame-start tag for identity. The observed hardware span
   supplies position and clipping, including partial vertical entry. */
static const PackSprite *pack_select(const A2_Pattern *p,int crop,int *dx,int *dy)
{
    if (!ready.source || (unsigned)p->channel!=rule.channel) return NULL;
    for (unsigned n=0;n<pack.count;n++) {
        const PackSprite *s=&pack.sprite[n];
        if (s->source!=ready.source) continue;
        *dy=p->y+crop+8-(int)(ready.base-rule.page+ready.top);
        if (*dy<0 || *dy+p->h>(int)s->h || p->w>(int)s->w) return NULL;
        *dx=0;
        if (p->w<(int)s->w) {
            *dx=s->w;
            for (int i=*dy*s->w;i<(int)((*dy+p->h)*s->w);i++)
                if ((s->bits[i/8]&(128>>(i%8))) && i%(int)s->w<*dx) *dx=i%s->w;
        }
        if (*dx+p->w>(int)s->w) return NULL;
        return s;
    }
    return NULL;
}

/* The terrain pass and final compositor must select the same replacement. */
static const PackSprite *pack_match(const A2_Pattern *p,int crop,int *dx,int *dy,int *direct)
{
    const PackSprite *tag=pack_select(p,crop,dx,dy);
    *direct=tag!=NULL;
    if (tag) return tag;
    if (p->overlap) return NULL;
    *dx=*dy=0;
    for (unsigned n=0;n<pack.count;n++) {
        const PackSprite *s=&pack.sprite[n];
        if ((int)s->channel==p->channel && (int)s->w==p->w && (int)s->h==p->h &&
            !memcmp(s->bits,p->bits,(p->w*p->h+7)/8)) return s;
    }
    return NULL;
}

static int pack_layered;
static int pack_draw(uint32_t *out,int width,int crop)
{
    int hits=0;
    for (int i=0;;i++) {
        A2_Pattern p;
        int dx,dy,direct,status=A2_GetPattern(i,&p);
        if (!status) break;
        if (status<0) continue;
        const PackSprite *s=pack_match(&p,crop,&dx,&dy,&direct);
        if (!s) continue;
        int layered=pack_layered && p.y>=VIEW_TOP && p.y+p.h<=VIEW_END;
        for (int y=0;y<p.h*4;y++) for (int x=0;x<p.w*4;x++) {
            int bit=y/4*p.w+x/4;
            unsigned mask=128u>>(bit%8);
            if (p.other[bit/8]&mask) continue;
            uint32_t *d=out+(p.y*4+y)*width*4+p.x*4+x;
            uint32_t bg=(!layered && (p.bits[bit/8]&mask)) ? pack_matte(s,(int)(d-out)) : *d;
            uint32_t color=s->rgba[(dy*4+y)*s->w*4+dx*4+x];
            *d=pack_blend(color,bg);
            if (!layered || (color>>24)>=128) bump_sprite((int)(d-out),color);
        }
        source_hits+=direct;
        hits++;
    }
    return hits;
}
#endif
