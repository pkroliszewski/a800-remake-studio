/* ASC8. Coordinates are relative to the output clip. The first plane is
   stationary and the final one is eased in only during the finishing stages. */
typedef struct {
    int32_t x,y,w,h,travel;
    uint32_t opacity,mirror,size;
} PlaneSpec;
typedef struct { PlaneSpec spec; uint32_t *pixels; int opaque; } Plane;
typedef struct { uint32_t count,pair[16][2]; } MatchList;
typedef struct {
    uint32_t x,y,w,h,before,dark,flag,page,busy,dim,key;
} PanoramaClip;
typedef struct {
    uint32_t coarse,fine,duration,rate,stage,pos,steps,start,end;
    uint32_t total,split,fade,hud,top,bottom,shade,dim,count;
} PanoramaClock;
static struct {
    PanoramaClip clip;
    MatchList still,moving;
    PanoramaClock clock;
    Plane planes[12];
    unsigned char requested[RAM_LIMIT];
    uint32_t *back;
} pano;

/* Premultiplied BGRA, two channels per multiply. */
static inline uint32_t pano_mix(uint32_t a,uint32_t b,unsigned t)
{
    const unsigned mask=0xff00ff, u=256-t;
    return (((a&mask)*u+(b&mask)*t)>>8 & mask) |
           ((((a>>8)&mask)*u+((b>>8)&mask)*t)&0xff00ff00);
}

static inline uint32_t pano_over(uint32_t a,uint32_t b)
{
    unsigned alpha=b>>24;
    return 0xff000000 | (b+pano_mix(a,0,alpha+(alpha>>7)));
}

static int pano_axis(int i,int src,int dst)
{
    int v=(int)(((int64_t)(2*i+1)*src*128)/dst)-128;
    return v<0 ? 0 : v>(src-1)*256 ? (src-1)*256 : v;
}

static int pano_load_plane(FILE *f,Plane *plane,size_t *budget,int shared)
{
    PlaneSpec *s=&plane->spec;
    if (fread(s,sizeof *s,1,f)!=1 || s->w<1 || s->w>4096 || s->h<1 || s->h>4096 ||
        s->x < -4096 || s->x>4096 || s->y < -4096 || s->y>4096 ||
        s->travel < -8192 || s->travel>8192 || s->opacity>255 || s->mirror>1 ||
        s->size>8388608) return 0;
    if (shared && !s->size) {
        uint32_t index;
        if (s->mirror || s->opacity!=255 || fread(&index,4,1,f)!=1 || index>=scene.count) return 0;
        const SceneLayer *l=scene.layer+index;
        if (l->s.kind || l->s.frames!=1 || l->s.w*4!=(unsigned)s->w ||
            l->s.h*4!=(unsigned)s->h || !l->art[0]) return 0;
        for (int i=0;i<s->w*s->h;i++) if ((l->art[0][i]>>24)!=255) return 0;
        plane->pixels=l->art[0];
        plane->opaque=1;
        return 1;
    }
    if (s->size<24) return 0;
    size_t bytes=s->w*s->h*4u;
    if (bytes>*budget) return 0;
    *budget-=bytes;
    png_image img={0};
    img.version=PNG_IMAGE_VERSION;
    unsigned char *buf=malloc(s->size);
    uint32_t *src=NULL;
    int ok=buf && fread(buf,1,s->size,f)==s->size &&
        png_image_begin_read_from_memory(&img,buf,s->size) && img.width && img.height &&
        img.width<=4096 && img.height<=4096 && img.width*img.height<=4194304;
    img.format=PNG_FORMAT_BGRA;
    ok=ok && (src=malloc(img.width*img.height*4u)) &&
        png_image_finish_read(&img,NULL,src,0,NULL) && (plane->pixels=malloc(bytes));
    int w=img.width,h=img.height;
    png_image_free(&img);
    free(buf);
    if (!ok) { free(src); return 0; }
    plane->opaque=1;
    for (int i=0;i<w*h;i++) {
        unsigned a=((src[i]>>24)*s->opacity+127)/255;
        if (a!=255) plane->opaque=0;
        src[i]=(a<<24)|pano_mix(0,src[i]&0xffffff,a+(a>>7));
    }
    for (int j=0;j<s->h;j++) {
        int v=pano_axis(j,h,s->h),y=v>>8;
        uint32_t *a=src+w*y,*b=y+1<h ? a+w : a;
        for (int i=0;i<s->w;i++) {
            int u=pano_axis(i,w,s->w),x=u>>8,r=x+1<w ? x+1 : x;
            plane->pixels[j*s->w+(s->mirror?s->w-1-i:i)]=
                pano_mix(pano_mix(a[x],a[r],u&255),pano_mix(b[x],b[r],u&255),v&255);
        }
    }
    free(src);
    return 1;
}

static int pano_checks(FILE *f,MatchList *m)
{
    if (fread(&m->count,4,1,f)!=1 || !m->count || m->count>16 ||
        fread(m->pair,8,m->count,f)!=m->count) return 0;
    for (unsigned i=0;i<m->count;i++) {
        if (m->pair[i][0]>=RAM_LIMIT || m->pair[i][1]>255) return 0;
        pano.requested[m->pair[i][0]]=1;
    }
    return 1;
}

static int pano_load(FILE *f,size_t *budget,int lit)
{
    PanoramaClip *c=&pano.clip;
    PanoramaClock *t=&pano.clock;
    if (fread(c,sizeof *c,1,f)!=1 || c->x>=1344 || c->y>=960 || !c->w || !c->h ||
        c->w>1344-c->x || c->h>960-c->y || c->before>=scene.count ||
        !c->before || c->dark>=RAM_LIMIT || c->flag>255 || c->page>=RAM_LIMIT || c->busy>255 ||
        c->dim>255 || c->key>0xffffff || !pano_checks(f,&pano.still) ||
        !pano_checks(f,&pano.moving) || fread(t,sizeof *t,1,f)!=1 ||
        t->coarse>=RAM_LIMIT || t->fine>=RAM_LIMIT || t->stage>=RAM_LIMIT || t->pos>=RAM_LIMIT ||
        !t->duration || t->duration>255 || !t->rate || t->rate>255 || !t->steps || t->steps>254 ||
        t->start>=t->end || t->end>255 || !t->split || t->split>=t->total || t->total>65535 ||
        !t->fade || t->fade>t->total || t->hud>c->h || t->top>=t->bottom || t->bottom>c->h ||
        t->shade>255 || t->dim>255 || t->count<3 || t->count>12) return 0;
    pano.requested[c->dark]=pano.requested[c->page]=1;
    pano.requested[t->coarse]=pano.requested[t->fine]=1;
    pano.requested[t->stage]=pano.requested[t->pos]=1;
    for (unsigned i=0;i<t->count;i++)
        if (!pano_load_plane(f,pano.planes+i,budget,lit)) return 0;
    pano.back=malloc(c->w*c->h*4u);
    return pano.back!=NULL;
}

static int pano_matches(const MatchList *m)
{
    for (unsigned i=0;i<m->count;i++) {
        unsigned a=m->pair[i][0];
        if (!current.requested[a] || current.ram[a]!=m->pair[i][1]) return 0;
    }
    return m->count!=0;
}

static double pano_unit(double v) { return v<0 ? 0 : v>1 ? 1 : v; }

static double pano_progress(double *gate)
{
    const PanoramaClock *t=&pano.clock;
    int coarse=current.ram[t->coarse],fine=current.ram[t->fine],stage=current.ram[t->stage];
    double left=coarse ? (coarse-1.0)*t->rate+fine : 0;
    double p=pano_unit(1-left/(t->duration*t->rate))*t->split/t->total;
    double f=0;
    if (stage>0 && (unsigned)stage<=t->steps) {
        double u=pano_unit(((double)current.ram[t->pos]-t->start)/(t->end-t->start));
        f=(t->steps-stage+u)/t->steps;
    }
    *gate=f*f*(3-2*f);
    return p+(1-p)*f;
}

static inline void pano_span(uint32_t *restrict dst,const uint32_t *a,const uint32_t *b,
                             int count,unsigned fraction,int opaque)
{
    if (opaque) {
        for (int i=0;i<count;i++) dst[i]=pano_mix(a[i],b[i],fraction);
    } else {
        for (int i=0;i<count;i++) dst[i]=pano_over(dst[i],pano_mix(a[i],b[i],fraction));
    }
}

static void pano_plane(const Plane *plane,double progress)
{
    const PlaneSpec *s=&plane->spec;
    int w=pano.clip.w,h=pano.clip.h;
    int start=s->x<0 ? -s->x : 0,end=s->x+s->w>w ? w-s->x : s->w;
    if (start>=end) return;
    int shift=(int)(progress*s->travel*256)-s->y*256;
    for (int y=0;y<h;y++) {
        int v=y*256+shift;
        if (v<0 || v>=s->h*256) continue;
        int line=v>>8;
        uint32_t *a=plane->pixels+line*s->w,*b=line+1<s->h ? a+s->w : a;
        uint32_t *dst=pano.back+y*w;
        pano_span(dst+(s->x+start),a+start,b+start,end-start,v&255,plane->opaque);
    }
}

static int pano_moving(void)
{
    const PanoramaClock *t=&pano.clock;
    return pano.back && pano_matches(&pano.moving) && current.requested[t->coarse] &&
           current.requested[t->fine] && current.requested[t->stage] && current.requested[t->pos];
}

#include "sunlight.h"

static void pano_draw(uint32_t *out,const uint32_t *base)
{
    const PanoramaClip *c=&pano.clip;
    const PanoramaClock *t=&pano.clock;
    int moving=pano_moving();
    if (!moving && (!pano_matches(&pano.still) || !current.requested[c->dark])) return;
    double gate=0,p=moving ? pano_progress(&gate) : 0;
    unsigned key=moving ? current.raster[c->y/4*336+c->x/4]&0xffffff : c->key;
    for (unsigned i=0;i<c->w*c->h;i++) pano.back[i]=0xff030303;
    if (moving) {
        for (unsigned i=1;i<t->count;i++) {
            if (light.energy>0 && i==light.spec.before) light_rays(p);
            pano_plane(pano.planes+i,i==t->count-1 ? gate : p);
        }
    } else pano_plane(pano.planes,0);
    int dark=current.ram[c->dark]==c->flag;
    for (unsigned j=0;j<c->h;j++) {
        int y=c->y+j;
        const PlaneSpec *still=&pano.planes[0].spec;
        if (!moving && ((int)j<still->y || (int)j>=still->y+still->h)) continue;
        double light=dark ? c->dim/255.0 : 1;
        if (moving) {
            double shade=pano_unit((t->bottom-(double)j)/(t->bottom-t->top));
            light=(1-shade*t->shade/255)*(1-t->dim/255.0*(1-pano_unit(p*t->total/t->fade)));
            if (j<t->hud) light*=1-gate;
        }
        unsigned scale=(unsigned)(light*256+.5);
        uint32_t *dst=out+y*1344+c->x;
        const uint32_t *src=pano.back+j*c->w;
        if (moving && !((c->w|c->x)&3)) {
            if (scale==256) memcpy(dst,src,4*c->w);
            else for (unsigned i=0;i<c->w;i++) dst[i]=0xff000000 | pano_mix(0,src[i],scale);
            for (unsigned i=0,pos=y/4*336+c->x/4;i<c->w;i+=4,pos++)
                if ((base[pos]&0xffffff)!=key && base[pos]==current.raster[pos])
                    dst[i]=dst[i+1]=dst[i+2]=dst[i+3]=base[pos];
        } else for (unsigned i=0;i<c->w;i++) {
            if (!moving && ((int)i<still->x || (int)i>=still->x+still->w)) continue;
            unsigned pos=y/4*336+(c->x+i)/4;
            if ((base[pos]&0xffffff)!=key && base[pos]==current.raster[pos]) continue;
            dst[i]=0xff000000 | pano_mix(0,src[i],scale);
        }
    }
}
