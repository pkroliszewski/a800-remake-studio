/* ARF1 frame for the bands4 compositor. Native ABI only. */
#ifndef ARS_FRAME_H
#define ARS_FRAME_H
#include "core/scene.h"
#include "renderer/layers.h"
#include "observer.h"
#include "caves.h"
#include "pack.h"

enum { ARS_TRACKS=128 };
typedef struct {
    char magic[4];
    uint32_t size,frame,generation,crop,count,lighting,direction;
    ArsSample sample;
    CopyTag tag;
    uint8_t modes[CH],objects[CW*CH];
    uint32_t native[CW*CH];
    A2_Pattern patterns[ARS_TRACKS];
} ArsCapture;

typedef struct {
    ArsSession session;
    ArsCapture data;
    uint32_t scratch[CW*CH];
    int tiles,hits,lit;
    unsigned slot;
} ArsBridge;

/* Legacy modules call A2_GetPattern. Bind it to captured data in replay.
   The live path still calls the observer against this same frame. */
static int ars_valid_capture(const ArsCapture *f)
{
    if (memcmp(f->magic,"ARF1",4) || f->size!=sizeof *f || f->crop>240 ||
        f->count>ARS_TRACKS || f->lighting>1 || f->direction>3 ||
        f->tag.base>65535 || f->tag.top>256 || f->tag.source>65535) return 0;
    for (unsigned i=0;i<f->count;i++) {
        const A2_Pattern *p=f->patterns+i;
        if (p->channel<0 || p->channel>7 || p->w<1 || p->h<1 ||
            p->w>64 || p->h>64 || p->x<0 || p->x>CW-p->w || p->y<0 || p->y>CH-p->h) return 0;
    }
    return 1;
}

static void ars_compose(ArsBridge *b,uint32_t *out,uint16_t *height)
{
    const ArsCapture *f=&b->data;
    uint8_t objects[CW*CH];
    memcpy(objects,f->objects,sizeof objects);
    b->session.frame=f->frame;
    b->slot=ars_resolve(&b->session,&f->sample);
    ArsSurface surface={out,CP,CH*4,CP};
    b->tiles=-1; b->hits=b->lit=source_hits=0;
    pack_layered=0; pack_backdrop=NULL;
    bump_field=f->lighting ? height : NULL;
    if (bump_field) memset(height,0,CP*CH*4*sizeof *height);
    if (!b->slot) {
        ars_expand(surface,f->native,CW,CH,CW,4);
        return;
    }
    ready=f->tag;
    const uint32_t *base=mine_background(f->native,b->scratch,f->crop);
    /* P/M occupancy is measured before GTIA priority resolution.
       Keep foreground rock where it already hid the native player. */
    if (base!=f->native) {
        for (unsigned n=0;n<f->count;n++) {
            const A2_Pattern *p=f->patterns+n;
            if (p->channel!=(int)rule.channel) continue;
            for (int j=0;j<p->h;j++) {
                int y=p->y+j;
                int band=y>=(int)cave.regions[2].start ? 2 : 0;
                if (y<(int)cave.regions[band].start || y>=(int)cave.regions[band].end) continue;
                for (int k=0;k<p->w;k++) {
                    int i=y*CW+p->x+k;
                    if (base[i]==f->native[i]) continue;
                    if (ars_known(cave.regions+band,f->native[i]))
                            b->scratch[i]=f->native[i];
                }
            }
        }
    }
    ars_expand(surface,base,CW,CH,CW,4);
    if (base!=f->native) {
        for (unsigned i=0;i<f->count;i++) {
            const A2_Pattern *p=f->patterns+i;
            int dx,dy,direct;
            if (p->y<VIEW_TOP || p->y+p->h>VIEW_END || !pack_match(p,f->crop,&dx,&dy,&direct)) continue;
            for (int j=0;j<p->w*p->h;j++) {
                int pos=(p->y+j/p->w)*CW+p->x+j%p->w;
                if (!(p->other[j/8]&(128u>>(j%8)))) objects[pos]=0;
                else if (!objects[pos] || objects[pos]==3) objects[pos]=1;
            }
        }
    }
    int dark=0;
    b->tiles=cave_draw(base,out,f->modes,objects,&dark);
    pack_layered=base!=f->native && b->tiles>0;
    const uint32_t *back=b->slot==1 ? gallery : deep_gallery;
    if (back && b->tiles>0 && !dark) {
        ars_backdrop(surface,back,GALLERY_END/CP,GALLERY_TOP/CP,GALLERY_END/CP,cave.blank);
        pack_backdrop=back; pack_begin=GALLERY_TOP; pack_end=GALLERY_END;
    }
    b->hits=pack_draw(out,CW,f->crop);
    if (bump_field && (b->tiles>=0 || b->hits))
        b->lit=bump_render(out,CP,4*CH,f->direction);
}
#endif
