/* ASC9 · Screen blending behind scenery and local highlights on masked tiles. */
#include <math.h>

typedef struct {
    uint32_t before,phase,minimum,hz,tile[4];
} LightSpec;
static struct {
    LightSpec spec;
    Plane rays;
    double seconds,energy;
} light;

static int load_light(FILE *f,size_t *budget)
{
    LightSpec *s=&light.spec;
    if (fread(s,sizeof *s,1,f)!=1 || !s->before || s->before>=pano.clock.count ||
        s->phase>=RAM_LIMIT || !s->minimum || s->minimum>pano.clock.duration ||
        !s->hz || s->hz>255) return 0;
    for (unsigned i=0;i<4;i++) {
        if (s->tile[i]<pano.clip.before || s->tile[i]>=scene.count) return 0;
        for (unsigned j=0;j<i;j++) if (s->tile[i]==s->tile[j]) return 0;
        const SceneLayer *l=scene.layer+s->tile[i];
        if (l->s.kind!=1 || !l->erasures || l->s.w!=8 || l->s.h!=8) return 0;
    }
    /* Preserve the native palette phase in ASR1, without driving room brightness with it. */
    pano.requested[s->phase]=1;
    return pano_load_plane(f,&light.rays,budget,1) && light.rays.spec.x==0 &&
        (unsigned)light.rays.spec.w==pano.clip.w && (unsigned)light.rays.spec.h==pano.clip.h;
}

static double light_smooth(double v)
{
    v=pano_unit(v);
    return v*v*(3-2*v);
}

static void light_begin(int moving)
{
    const PanoramaClock *t=&pano.clock;
    light.energy=0;
    if (!moving || !light.rays.pixels) return;
    unsigned coarse=current.ram[t->coarse],fine=current.ram[t->fine];
    if (coarse<light.spec.minimum || coarse>t->duration || fine>t->rate ||
        current.ram[t->stage]<=t->steps) return;
    double elapsed=(t->duration-coarse+1)*t->rate-fine;
    double length=(t->duration-light.spec.minimum+1)*t->rate;
    light.seconds=elapsed/light.spec.hz;
    light.energy=(.32+.68*light_smooth(light.seconds/1.1))*
                 (1-light_smooth((elapsed/length-.477)/.523));
}

static inline unsigned light_channel(unsigned b,unsigned r,unsigned energy)
{
    return b+((255-b)*r*energy+32640)/65280;
}

static inline uint32_t light_screen(uint32_t dst,uint32_t src,unsigned energy)
{
    return (dst&0xff000000) | light_channel(dst&255,src&255,energy) |
        (light_channel((dst>>8)&255,(src>>8)&255,energy)<<8) |
        (light_channel((dst>>16)&255,(src>>16)&255,energy)<<16);
}

static inline void light_span(uint32_t *restrict dst,const uint32_t *a,const uint32_t *b,
                              int count,unsigned fraction,unsigned energy)
{
    for (int x=0;x<count;x++)
        dst[x]=light_screen(dst[x],pano_mix(a[x],b[x],fraction),energy);
}

static void light_rays(double progress)
{
    const Plane *plane=&light.rays;
    const PlaneSpec *s=&plane->spec;
    const unsigned energy=(unsigned)(256*light.energy+.5);
    int shift=(int)(progress*s->travel*256)-s->y*256;
    for (int y=0;y<s->h;y++) {
        int v=y*256+shift;
        if (v<0 || v>=s->h*256) continue;
        int line=v>>8;
        const uint32_t *a=plane->pixels+line*s->w,*b=line+1<s->h ? a+s->w : a;
        uint32_t *restrict dst=pano.back+y*s->w;
        light_span(dst,a,b,s->w,v&255,energy);
    }
}

/* One local 64x64 coordinate system across the four glyphs. */
typedef struct { int x,y; double sweep,star; } Glint;

static Glint light_glint(const SceneLayer *layer,int col,int row)
{
    for (int i=0;i<4;i++) if (layer==scene.layer+light.spec.tile[i]) {
        int x=(i%2)*32,y=(i/2)*32;
        double u=light.seconds*.82+(col*4-x)*.00053+(row*4-y)*.00081;
        double sweep=103*(u-floor(u))-19;
        double flash=pano_unit(1-fabs(sweep-21)/12);
        return (Glint){x,y,sweep,flash*flash*light.energy};
    }
    return (Glint){-1,0,0,0};
}

static uint32_t light_band(uint32_t c,const Glint *g,int x,int y)
{
    double distance=fabs((g->x+x+.5-g->sweep)+.45*(g->y+y+.5-32))/(8*(1+.45*.45));
    if (distance>=1) return c;
    unsigned weight=(unsigned)(256*light.energy*.93*(1-distance)+.5);
    uint32_t tint=pano_mix(0xfffdd3,0xffd764,(unsigned)(distance*256));
    return (c&0xff000000) | (pano_mix(c,tint,weight)&0xffffff);
}

static uint32_t light_star(uint32_t dst,const Glint *g,int x,int y)
{
    double dx=g->x+x+.5-28,dy=g->y+y+.5-14;
    if (fabs(dx)>17 || fabs(dy)>17) return dst;
    const int widths[]={10,17,2},heights[]={10,2,17};
    for (int i=0;i<3;i++) {
        double u=dx/widths[i],v=dy/heights[i],r2=u*u+v*v;
        if (r2>=1) continue;
        double r=sqrt(r2);
        uint32_t tint=pano_mix(0xfffde1,0xffbd3e,(unsigned)(r*256));
        dst=light_screen(dst,tint,(unsigned)(256*g->star*(1-r)+.5));
    }
    return dst;
}
