#include "adapters/atari800/scene.h"
#include <assert.h>
static uint32_t out[1344*960];
#define AT(x,y) out[4*(y)*1344+4*(x)]
int main(int argc,char **argv)
{
    assert(argc==3 && load_scene(argv[1]));
    FILE *f=fopen(argv[2],"rb");
    assert(f && fread(&current,sizeof current,1,f)==1);
    fclose(f);
    fprintf(stderr,"RAM %u CPU %u valid %u\n",current.ram[1536],current.sample[1],current.valid[1]);
    assert(current.ram[1536]==7 && current.sample[1]==7 && current.valid[1]);
    scene_render(out);
    assert(AT(20,20)==0xff00beaa && AT(24,24)==(current.frame%2 ? 0xffff009b : 0xffffb200));
    assert(AT(19,20)==current.raster[20*336+19]);
    current.valid[1]=0;
    current.pm[0]=(A2_Pattern){.x=44,.y=58,.w=8,.h=8};
    memset(current.pm[0].bits,255,8);
    current.count=1;
    current.frame++;
    scene_render(out);
    assert(AT(20,20)==current.raster[20*336+20] && AT(44,58)==0xffff009b);
    assert(AT(24,24)==(current.frame%2 ? 0xffff009b : 0xffffb200));
    SceneLayer *pm=&scene.layer[2];
    pm->s.kind=4;
    pm->colors=1;
    pm->keys[0]=0xffcc00;
    pm->s.key=0;
    current.raster[58*336+44]=0xffffcc00;
    current.raster[58*336+45]=0xff00ff00;
    current.raster[58*336+46]=0xff000000;
    pm->art[0][0]=0;
    scene_render(out);
    assert(AT(44,58)==0xff000000 && AT(45,58)==0xff00ff00 && AT(46,58)==0xffff009b);
    assert(current.raster[58*336+44]==0xffffcc00);
    current.pm[0].bits[0]=0;
    scene_render(out);
    assert(AT(44,58)==current.raster[58*336+44]);
    puts("PASS CPU/RAM, masked grid, layer order, animation, P/M and fallback");
}
