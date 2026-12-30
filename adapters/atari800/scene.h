/* ASC1 through ASC9 carries data only. ASR1 saves only requested RAM cells. */
#ifndef ARS_SCENE_RUNTIME_H
#define ARS_SCENE_RUNTIME_H
#include "observer.h"
#include "renderer/layers.h"
#include <png.h>
#include <stdlib.h>
#include <string.h>
enum { RAM_LIMIT=49152,MAX_OBS=64,MAX_LAYERS=256,MAX_PM=128 };
typedef struct { uint32_t type,address; } Observation;
typedef struct { uint32_t index,low,high; } Condition;
typedef struct {
    uint32_t kind;
    int32_t x,y;
    uint32_t w,h,px,py,addr,cols,rows,stride,code,mask,key,period,tests,frames;
} LayerSpec;
typedef struct {
    uint32_t w,h,frame,mirror;
    unsigned char bits[128];
} AtlasPose;
typedef struct {
    AtlasPose poses[32];
    LayerSpec s;
    Condition when[MAX_OBS];
    unsigned char bits[512];
    unsigned char tiles[20],ledges[256];
    uint32_t erasures,erase[16][2];
    uint32_t colors,keys[16],nx,ny;
    uint32_t samples,source,row,color,columns[64];
    uint32_t sets,sample_x,sample_y,swatch[16],selected;
    uint32_t *art[64*17];
} SceneLayer;
typedef struct {
    uint32_t observations,count;
    Observation obs[MAX_OBS];
    SceneLayer layer[MAX_LAYERS];
    unsigned char requested[RAM_LIMIT];
} ScenePlan;
typedef struct {
    char magic[4];
    uint32_t frame,count,observations;
    Observation obs[MAX_OBS];
    unsigned char requested[RAM_LIMIT];
    unsigned char ram[RAM_LIMIT],sample[MAX_OBS],valid[MAX_OBS];
    A2_Pattern pm[MAX_PM];
    uint32_t raster[336*240];
} SceneFrame;
typedef struct {
    uint32_t start,length,threshold,quiet,out_frames,in_frames,limit,count;
    uint32_t areas[4][4];
} SceneTransition;
static SceneTransition fade;
static ScenePlan scene;
static SceneFrame current;
#include "panorama.h"

static int load_scene(const char *path)
{
    FILE *f=fopen(path,"rb");
    unsigned char magic[4];
    size_t budget=64*1024*1024,work=4000000;
    if (!f) return 0;
#define TAKE(ptr,len) do { if (fread(ptr,1,len,f)!=(len)) goto fail; } while (0)
    TAKE(magic,4);
    TAKE(&scene.observations,4);
    TAKE(&scene.count,4);
    int lit=!memcmp(magic,"ASC9",4);
    int panorama=lit || !memcmp(magic,"ASC8",4);
    int atlas=panorama || !memcmp(magic,"ASC7",4);
    int erase_plan=atlas || !memcmp(magic,"ASC6",4);
    int materials=erase_plan || !memcmp(magic,"ASC5",4);
    int probes=materials || !memcmp(magic,"ASC4",4);
    int texture_plan=probes || !memcmp(magic,"ASC3",4);
    int version2=!memcmp(magic,"ASC2",4);
    if ((!texture_plan && !version2 && memcmp(magic,"ASC1",4)) || scene.observations>64 || scene.count>256) goto fail;
    if (texture_plan) {
        uint32_t has_transition;
        TAKE(&has_transition,4);
        if (has_transition>1) goto fail;
        version2=has_transition;
    }
    uint32_t ranges;
    TAKE(&ranges,4);
    if (ranges>64) goto fail;
    memset(&fade,0,sizeof fade);
    if (version2) {
        TAKE(&fade,8*sizeof(uint32_t));
        if (fade.start>=RAM_LIMIT || !fade.length || fade.length>RAM_LIMIT-fade.start ||
            !fade.threshold || fade.threshold>fade.length || !fade.quiet || fade.quiet>30 ||
            !fade.out_frames || fade.out_frames>60 || !fade.in_frames || fade.in_frames>60 ||
            fade.limit<fade.out_frames || fade.limit>120 || !fade.count || fade.count>4) goto fail;
        memset(scene.requested+fade.start,1,fade.length);
        for (unsigned i=0;i<fade.count;i++) {
            uint32_t *r=fade.areas[i];
            TAKE(r,4*sizeof(uint32_t));
            if (r[0]>=336 || r[1]>=240 || !r[2] || r[2]>336-r[0] ||
                !r[3] || r[3]>240-r[1]) goto fail;
        }
    }
    for (unsigned i=0;i<ranges;i++) {
        uint32_t start,length;
        TAKE(&start,4);
        TAKE(&length,4);
        if (start>=RAM_LIMIT || !length || length>RAM_LIMIT-start) goto fail;
        memset(scene.requested+start,1,length);
    }
    for (unsigned i=0;i<scene.observations;i++) {
        Observation *o=scene.obs+i;
        TAKE(o,sizeof *o);
        if (o->type>1 || o->address>65535 || (!o->type && o->address>=RAM_LIMIT)) goto fail;
    }
    for (unsigned n=0;n<scene.count;n++) {
        SceneLayer *layer=scene.layer+n;
        LayerSpec *s=&layer->s;
        TAKE(s,sizeof *s);
        if (s->kind>(atlas?6:texture_plan?5:4) || !s->w || !s->h || s->w>336 || s->h>240 ||
            s->x < -336 || s->x>=336 || s->y < -240 || s->y>=240 ||
            !s->cols || !s->rows || s->cols>336/s->w || s->rows>240/s->h ||
            s->px>scene.observations || s->py>scene.observations ||
            s->tests>64 || !s->frames || s->frames>64 || !s->period) goto fail;
        for (unsigned i=0;i<s->tests;i++) {
            Condition *c=layer->when+i;
            TAKE(c,sizeof *c);
            if (c->index>=scene.observations || c->low>c->high || c->high>255) goto fail;
        }
        if (s->kind==1 || s->kind==3 || s->kind==5) {
            if (s->stride<s->cols || s->stride>RAM_LIMIT || s->addr>=RAM_LIMIT ||
                s->addr+(s->rows-1)*s->stride+s->cols>RAM_LIMIT) goto fail;
            for (unsigned y=0;y<s->rows;y++)
                memset(scene.requested+s->addr+y*s->stride,1,s->cols);
        }
        if (s->kind==3) {
            TAKE(layer->tiles,20);
            TAKE(layer->ledges,256);
            TAKE(&layer->colors,4);
            if (layer->colors>16) goto fail;
            TAKE(layer->keys,4*layer->colors);
            for (int j=0;j<20;j++)
                if (layer->tiles[j]>=s->frames && !(j>=16 && layer->tiles[j]==255)) goto fail;
        }
        /* Count the base tile and only the corner overlays present in the plan. */
        size_t passes=(s->kind==2 || s->kind==4) ? MAX_PM : 1;
        if (s->kind==3)
            for (int j=16;j<20;j++) passes+=layer->tiles[j]!=255;
        size_t cost=s->w*s->h*s->rows*s->cols*passes;
        layer->nx=layer->ny=1;
        if (s->kind==6) {
            /* addr is a channel bitmap, stride bounds the number of instances. */
            TAKE(&layer->nx,4);
            if (!layer->nx || layer->nx>64 || s->frames!=1 || s->w>64 || s->h>64 ||
                s->cols!=1 || s->rows!=1 || !s->stride || s->stride>MAX_PM ||
                !s->addr || s->addr>255 || !s->code || s->code>32 ||
                s->mask>1 || s->key>0xffffff) goto fail;
            unsigned area=0;
            for (unsigned j=0;j<s->code;j++) {
                AtlasPose *p=layer->poses+j;
                TAKE(&p->w,4); TAKE(&p->h,4); TAKE(&p->frame,4); TAKE(&p->mirror,4);
                if (!p->w || p->w>32 || !p->h || p->h>32 || p->frame>=layer->nx || p->mirror>1) goto fail;
                unsigned n=p->w*p->h,bytes=(n+7)/8,any=0;
                if (n>area) area=n;
                TAKE(p->bits,bytes);
                for (unsigned k=0;k<bytes;k++) any|=p->bits[k];
                if (!any || (p->bits[bytes-1]&((1u<<((8-n%8)%8))-1))) goto fail;
                for (unsigned k=0;k<j;k++) {
                    AtlasPose *q=layer->poses+k;
                    if (p->w==q->w && p->h==q->h && !memcmp(p->bits,q->bits,bytes)) goto fail;
                }
            }
            cost=s->stride*(area+s->w*s->h);
        }
        if (cost>work) goto fail;
        work-=cost;
        if (s->kind==2 || s->kind==4) {
            if (s->addr>7 || s->w>64 || s->h>64) goto fail;
            TAKE(layer->bits,(s->w*s->h+7)/8);
        }
        if (s->kind==5) {
            TAKE(&layer->nx,4);
            TAKE(&layer->ny,4);
            if (!layer->nx || layer->nx>336/s->w || !layer->ny || layer->ny>240/s->h) goto fail;
        }
        if (s->kind==4 || s->kind==5) {
            TAKE(&s->key,4);
            TAKE(&layer->colors,4);
            if (s->key>0xffffff || !layer->colors || layer->colors>16) goto fail;
            TAKE(layer->keys,4*layer->colors);
        }
        layer->samples=0;
        if (probes && s->kind==5) {
            TAKE(&layer->samples,4);
            if (layer->samples) {
                if (layer->samples!=1 && layer->samples!=s->frames) goto fail;
                TAKE(&layer->source,4);
                TAKE(&layer->row,4);
                TAKE(&layer->color,4);
                if (layer->source>255 || layer->row>=s->h || layer->color>0xffffff) goto fail;
                TAKE(layer->columns,4*layer->samples);
                for (unsigned j=0;j<layer->samples;j++)
                    if (layer->columns[j]>=s->w) goto fail;
            }
        }
        layer->sets=0;
        if (materials && (s->kind==0 || s->kind==1 || s->kind==3)) {
            TAKE(&layer->sets,4);
            if (layer->sets>16) goto fail;
            if (layer->sets) {
                TAKE(&layer->sample_x,4);
                TAKE(&layer->sample_y,4);
                if (s->kind && (layer->sample_x>=s->w || layer->sample_y>=s->h)) goto fail;
                TAKE(layer->swatch,4*layer->sets);
                for (unsigned j=0;j<layer->sets;j++) {
                    if (layer->swatch[j]>0xffffff) goto fail;
                    for (unsigned k=0;k<j;k++) if (layer->swatch[j]==layer->swatch[k]) goto fail;
                }
            }
        }
        layer->erasures=0;
        if (erase_plan && s->kind==1) {
            TAKE(&layer->erasures,4);
            if (layer->erasures>16 || (layer->erasures && (layer->sets || s->key!=0x1000000))) goto fail;
            TAKE(layer->erase,8*layer->erasures);
            for (unsigned i=0;i<layer->erasures;i++) {
                unsigned src=layer->erase[i][0],dst=layer->erase[i][1];
                if (src>0xffffff || dst>0xffffff || src==dst) goto fail;
                for (unsigned j=0;j<i;j++)
                    if (src==layer->erase[j][0] || src==layer->erase[j][1] || dst==layer->erase[j][0]) goto fail;
            }
        }
        for (unsigned i=0;i<s->frames*(1+layer->sets);i++) {
            uint32_t size;
            TAKE(&size,4);
            size_t bytes=s->w*s->h*64*layer->nx*layer->ny;
            if (size>8388608 || bytes>budget) goto fail;
            budget-=bytes;
            unsigned char *buf=malloc(size);
            if (!buf) goto fail;
            png_image img={0};
            img.version=PNG_IMAGE_VERSION;
            int ok=fread(buf,1,size,f)==size && png_image_begin_read_from_memory(&img,buf,size)
                && img.width==4*s->w*layer->nx && img.height==4*s->h*layer->ny;
            img.format=PNG_FORMAT_BGRA;
            ok=ok && (layer->art[i]=malloc(bytes)) && png_image_finish_read(&img,NULL,layer->art[i],0,NULL);
            free(buf);
            png_image_free(&img);
            if (!ok) goto fail;
        }
    }
    for (unsigned i=0;i<scene.count;i++) {
        const SceneLayer *l=scene.layer+i;
        if (l->s.kind || !l->sets) continue;
        if (l->s.addr>=scene.count) goto fail;
        const LayerSpec *g=&scene.layer[l->s.addr].s;
        if ((g->kind!=1 && g->kind!=3 && g->kind!=5) || g->px || g->py ||
            l->sample_x>=g->w || l->sample_y>=g->h) goto fail;
    }
    if (panorama && !pano_load(f,&budget,lit)) goto fail;
    if (lit && !load_light(f,&budget)) goto fail;
    if (fgetc(f)!=EOF || ferror(f)) goto fail;
    fclose(f);
    return 1;
fail:
    fclose(f);
    return 0;
#undef TAKE
}

static int compatible_scene(void)
{
    if (memcmp(current.magic,"ASR1",4) || current.count>MAX_PM ||
        current.observations!=scene.observations ||
        memcmp(current.obs,scene.obs,scene.observations*sizeof(Observation))) return 0;
    for (unsigned i=0;i<RAM_LIMIT;i++)
        if (scene.requested[i] && !current.requested[i]) return 0;
    return 1;
}

/* Only remove visible inks of positively matched sprites. Never modify ASR1. */
static uint32_t base_raster[336*240];
enum { RESTORED_PM=1, RESTORED_GRID=2 };
static unsigned char restored[336*240];

static int grid_ink(const SceneLayer *layer,unsigned ink,int prepare,unsigned pos)
{
    for (unsigned i=0;i<layer->erasures;i++) {
        const uint32_t *pair=layer->erase[i];
        if (ink==pair[0]) {
            if (prepare) {
                base_raster[pos]=0xff000000|pair[1];
                restored[pos]|=RESTORED_GRID;
            }
            return 1;
        }
        if (ink==pair[1]) return 1;
    }
    return 0;
}

static int owns_ink(const SceneLayer *layer,unsigned ink)
{
    for (unsigned i=0;i<layer->colors;i++)
        if (layer->keys[i]==ink) return 1;
    return 0;
}

static void scene_draw(const SceneLayer *layer,const uint32_t *art,uint32_t *out,int x,int y,int mirror)
{
    const LayerSpec *s=&layer->s;
    Glint g=light.energy>0 ? light_glint(layer,x,y) : (Glint){-1,0,0,0};
    unsigned pitch=4*s->w*(s->kind>=5 ? layer->nx : 1);
    for (int j=0;j<(int)s->h*4;j++) {
        int row=y*4+j;
        if ((unsigned)row>=960) continue;
        for (int k=0;k<(int)s->w*4;k++) {
            int col=x*4+k;
            if ((unsigned)col>=1344) continue;
            unsigned pos=row/4*336+col/4;
            unsigned ink=current.raster[pos]&0xffffff;
            if (layer->erasures) {
                if (!grid_ink(layer,ink,0,pos)) continue;
            } else if (!s->kind && restored[pos]) {
                if (s->key<0x1000000 && (base_raster[pos]&0xffffff)!=s->key) continue;
            } else if (s->kind==4) {
                /* A masked glyph now belongs to the replacement layer below
                   this sprite. Its original flashing ink cannot gate the sprite. */
                if (!(restored[pos]&RESTORED_GRID) && ink!=s->key && !owns_ink(layer,ink)) continue;
            } else if ((base_raster[pos]==current.raster[pos] || s->kind==2) &&
                       !(s->kind && layer->selected && ink==layer->swatch[layer->selected-1])) {
                if (s->key<0x1000000 && ink!=s->key) continue;
                if (s->kind!=5 && layer->colors && !owns_ink(layer,ink)) continue;
            }
            uint32_t c=art[j*pitch+(mirror ? 4*s->w-1-k : (unsigned)k)],alpha=c>>24,*dst=out+row*1344+col;
            if (g.x>=0 && alpha) c=light_band(c,&g,k,j);
            if (alpha==255) *dst=c;
            else if (alpha) {
                uint32_t result=0xff000000;
                for (int shift=0;shift<24;shift+=8)
                    result|=((((c>>shift)&255)*alpha+((*dst>>shift)&255)*(255-alpha)+127)/255)<<shift;
                *dst=result;
            }
            if (g.star>=.005) *dst=light_star(*dst,&g,k,j);
        }
    }
}

static void scene_blit(const SceneLayer *layer,const uint32_t *art,uint32_t *out,int x,int y)
{
    scene_draw(layer,art,out,x,y,0);
}

/* Exact occupancy, independent of the changing GTIA inks. Only remove an
   overlap after both patterns have been matched. Keep the left edge and baseline fixed across poses. */
static unsigned char atlas_coverage[336*240];

static void scene_atlas(const SceneLayer *layer,uint32_t *out,int x,int y,int prepare)
{
    const LayerSpec *s=&layer->s;
    unsigned used=0;
    for (unsigned i=0;i<current.count && used<s->stride;i++) {
        const A2_Pattern *p=current.pm+i;
        if ((unsigned)p->channel>=8 || !(s->addr&(1u<<p->channel)) ||
            (unsigned)p->x>=336 || (unsigned)p->y>=240) continue;
        const AtlasPose *pose=NULL;
        for (unsigned j=0;j<s->code;j++) {
            const AtlasPose *q=layer->poses+j;
            if ((unsigned)p->w==q->w && (unsigned)p->h==q->h &&
                !memcmp(p->bits,q->bits,(q->w*q->h+7)/8)) {pose=q; break;}
        }
        if (!pose) continue;
        used++;
        if (prepare) {
            for (int j=0;j<p->h && p->y+j<240;j++) for (int k=0;k<p->w && p->x+k<336;k++) {
                unsigned bit=j*p->w+k,flag=128u>>(bit%8);
                if (!(p->bits[bit/8]&flag)) continue;
                unsigned pos=(p->y+j)*336+p->x+k,channel=1u<<p->channel;
                atlas_coverage[pos]|=channel;
                if ((p->other[bit/8]&flag) && !(atlas_coverage[pos]&~channel)) continue;
                base_raster[pos]=0xff000000|s->key;
                restored[pos]|=RESTORED_PM;
            }
        } else {
            unsigned phase=(pose->frame+(s->mask ? current.frame/s->period : 0))%layer->nx;
            scene_draw(layer,layer->art[0]+4*s->w*phase,out,
                       x+p->x,y+p->y+p->h-(int)s->h,pose->mirror);
        }
    }
}

/* The map boundary is closed. A ledge above a block leaves its top exposed. */
static int connected(const SceneLayer *l,int x,int y,int dy)
{
    const LayerSpec *s=&l->s;
    if ((unsigned)x>=s->cols || (unsigned)y>=s->rows) return 1;
    unsigned v=current.ram[s->addr+y*s->stride+x]&s->mask;
    return v==s->code || (dy>=0 && l->ledges[v]);
}

static unsigned edge_mask(const SceneLayer *l,int x,int y)
{
    static const int dx[]={0,1,0,-1},dy[]={-1,0,1,0};
    unsigned mask=0;
    for (int i=0;i<4;i++)
        if (!connected(l,x+dx[i],y+dy[i],dy[i])) mask|=1u<<i;
    for (int i=0;i<4;i++) {
        int next=(i+1)%4,v=dy[i]+dy[next];
        if (!(mask&((1u<<i)|(1u<<next))) && !connected(l,x+dx[i]+dx[next],y+v,v))
            mask|=16u<<i;
    }
    return mask;
}

/* Vote across occurrences of the same animated glyph. Sample the untouched
   raster so a covered tile cannot change the whole strip's phase. */
static int grid_phase(const SceneLayer *layer,int x,int y,int phase)
{
    const LayerSpec *s=&layer->s;
    unsigned votes[64]={0},best=0;
    for (unsigned j=0;j<s->rows;j++) {
        int v=y+(int)(j*s->h+layer->row);
        if ((unsigned)v>=240) continue;
        for (unsigned k=0;k<s->cols;k++) {
            if (current.ram[s->addr+j*s->stride+k]!=layer->source) continue;
            for (unsigned i=0;i<layer->samples;i++) {
                int u=x+(int)(k*s->w+layer->columns[i]);
                if ((unsigned)u<336 && (current.raster[v*336+u]&0xffffff)==layer->color) {
                    if (++votes[i]>votes[best]) best=i;
                }
            }
        }
    }
    if (!votes[best]) return -1;
    return layer->samples==1 ? phase : (int)best;
}

/* Require a majority across the grid, so one overlapping sprite cannot
   choose a different material for a single wall tile. Zero is the default. */
static unsigned scene_material(const SceneLayer *layer,int x,int y)
{
    const LayerSpec *s=&layer->s;
    if (!s->kind) {
        s=&scene.layer[s->addr].s;
        x=s->x;
        y=s->y;
    }
    unsigned votes[16]={0},count=0;
    for (unsigned j=0;j<s->rows;j++) {
        int v=y+(int)(j*s->h+layer->sample_y);
        if ((unsigned)v>=240) continue;
        for (unsigned k=0;k<s->cols;k++) {
            if ((current.ram[s->addr+j*s->stride+k]&s->mask)!=s->code) continue;
            int u=x+(int)(k*s->w+layer->sample_x);
            if ((unsigned)u>=336) continue;
            unsigned color=current.raster[v*336+u]&0xffffff;
            count++;
            for (unsigned n=0;n<layer->sets;n++) if (color==layer->swatch[n]) votes[n]++;
        }
    }
    for (unsigned n=0;n<layer->sets;n++) if (votes[n]>count/2) return n+1;
    return 0;
}

static void scene_pass(uint32_t *out,int prepare)
{
    unsigned start=!prepare && pano_moving() ? pano.clip.before : 0;
    for (unsigned n=start;n<scene.count;n++) {
        if (!prepare && pano.back && n==pano.clip.before) pano_draw(out,base_raster);
        SceneLayer *layer=scene.layer+n;
        LayerSpec *s=&layer->s;
        if (prepare && s->kind!=6 && !layer->erasures && s->kind!=4 && s->kind!=5) continue;
        int x=s->x,y=s->y,match=1;
        if (s->px) { if (!current.valid[s->px-1]) continue; x+=current.sample[s->px-1]; }
        if (s->py) { if (!current.valid[s->py-1]) continue; y+=current.sample[s->py-1]; }
        for (unsigned i=0;i<s->tests;i++) {
            Condition c=layer->when[i];
            unsigned v=current.sample[c.index];
            if (!current.valid[c.index] || v<c.low || v>c.high) match=0;
        }
        if (!match) continue;
        if (s->kind==6) { scene_atlas(layer,out,x,y,prepare); continue; }
        int phase=(current.frame/s->period)%s->frames;
        if (layer->samples) phase=grid_phase(layer,x,y,phase);
        if (phase<0) continue;
        layer->selected=layer->sets ? scene_material(layer,x,y) : 0;
        uint32_t **bank=layer->art+layer->selected*s->frames;
        uint32_t *art=bank[phase];
        if (!s->kind) scene_blit(layer,art,out,x,y);
        if (s->kind==1 || s->kind==3 || s->kind==5) {
            for (unsigned j=0;j<s->rows;j++) for (unsigned k=0;k<s->cols;k++) {
                if ((current.ram[s->addr+j*s->stride+k]&s->mask)!=s->code) continue;
                int u=x+(int)(k*s->w),v=y+(int)(j*s->h);
                if (prepare) {
                    for (unsigned dy=0;dy<s->h;dy++) for (unsigned dx=0;dx<s->w;dx++) {
                        int ax=u+(int)dx,ay=v+(int)dy;
                        if ((unsigned)ax>=336 || (unsigned)ay>=240) continue;
                        unsigned pos=ay*336+ax,ink=current.raster[pos]&0xffffff;
                        if (layer->erasures) grid_ink(layer,ink,1,pos);
                        else if (owns_ink(layer,ink)) base_raster[pos]=0xff000000|s->key;
                    }
                    continue;
                }
                if (s->kind==5) {
                    unsigned origin=((j%layer->ny)*s->h*4*layer->nx+k%layer->nx)*4*s->w;
                    scene_blit(layer,art+origin,out,u,v);
                    continue;
                }
                if (s->kind==1) { scene_blit(layer,art,out,u,v); continue; }
                unsigned mask=edge_mask(layer,k,j);
                scene_blit(layer,bank[layer->tiles[mask&15]],out,u,v);
                for (int i=0;i<4;i++) {
                    unsigned idx=layer->tiles[16+i];
                    if ((mask&(16u<<i)) && idx!=255) scene_blit(layer,bank[idx],out,u,v);
                }
            }
        }
        if (s->kind==2 || s->kind==4) for (unsigned i=0;i<current.count;i++) {
            A2_Pattern *p=current.pm+i;
            if (p->channel==(int)s->addr && p->w==(int)s->w && p->h==(int)s->h &&
                (unsigned)p->x<336 && (unsigned)p->y<240 &&
                !memcmp(p->bits,layer->bits,(s->w*s->h+7)/8))
            {
                if (!prepare) {
                    scene_blit(layer,art,out,x+p->x,y+p->y);
                    continue;
                }
                for (int j=0;j<p->h;j++) for (int k=0;k<p->w;k++) {
                    int u=x+p->x+k,v=y+p->y+j;
                    if ((unsigned)u>=336 || (unsigned)v>=240) continue;
                    unsigned pos=v*336+u;
                    if (owns_ink(layer,current.raster[pos]&0xffffff))
                        base_raster[pos]=0xff000000|s->key;
                }
            }
        }
    }
}
static void scene_render(uint32_t *out)
{
    light_begin(pano_moving());
    memset(atlas_coverage,0,sizeof atlas_coverage);
    memset(restored,0,sizeof restored);
    memcpy(base_raster,current.raster,sizeof base_raster);
    scene_pass(out,1);
    ars_expand((ArsSurface){out,1344,960,1344},base_raster,336,240,336,4);
    scene_pass(out,0);
}
#endif
