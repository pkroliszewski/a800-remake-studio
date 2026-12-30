#include "adapters/atari800/scene.h"
#include <assert.h>

static uint32_t out[1344*960];
#define AT(x,y) out[4*(y)*1344+4*(x)]
int main(void)
{
    static uint32_t atlas[8*8],alternate[8*8];
    SceneLayer *layer=scene.layer;
    scene.count=1;
    layer->s=(LayerSpec){.kind=5,.w=1,.h=1,.cols=3,.rows=3,.stride=4,.mask=255,
        .code=7,.key=0x010203,.frames=2,.period=2};
    layer->colors=1;
    layer->keys[0]=0xaa0000;
    layer->nx=layer->ny=2;
    layer->art[0]=atlas;
    layer->art[1]=alternate;
    for (unsigned y=0;y<8;y++) for (unsigned x=0;x<8;x++) {
        atlas[y*8+x]=0xff333300+2*(y/4)+x/4;
        alternate[y*8+x]=0xff555555;
    }
    memset(current.ram,7,12);
    current.ram[10]=0;
    current.raster[0]=0xff00ff00; /* unrelated foreground */
    current.raster[1]=0xffaa0000;
    for (int y=1;y<=2;y++) for (int x=0;x<=2;x++) current.raster[336*y+x]=0xff010203;
    scene_render(out);
    assert(AT(0,0)==0xff00ff00 && AT(1,0)==0xff333301);
    assert(AT(0,1)==0xff333302 && AT(1,1)==0xff333303 && AT(2,1)==AT(0,1));
    assert(AT(0,2)==0xff333300 && AT(2,2)==0xff010203);
    atlas[4]=0;
    scene_render(out);
    assert(AT(1,0)==0xff010203);
    current.frame=2;
    scene_render(out);
    assert(AT(1,0)==0xff555555 && AT(0,0)==0xff00ff00);
    layer->s.w=2;
    layer->source=7;
    layer->samples=2;
    layer->columns[1]=1;
    layer->color=0x663311;
    assert(grid_phase(layer,0,0,0)==-1);
    current.raster[1]=current.raster[3]=0xff663311;
    current.raster[4]=0xff663311;
    assert(grid_phase(layer,0,0,0)==1);
    current.raster[1]=current.raster[3]=0xff000000;
    assert(grid_phase(layer,0,0,1)==0);
    layer->samples=1;
    assert(grid_phase(layer,0,0,1)==1);
    assert(grid_phase(layer,-336,0,0)==-1);
    layer->s=(LayerSpec){.kind=1,.w=1,.h=1,.cols=3,.rows=1,.stride=3,.code=7,
                          .mask=255,.frames=1,.period=1,.key=0x112233};
    layer->samples=layer->colors=0;
    layer->sets=1;
    layer->swatch[0]=0x123456;
    current.raster[0]=current.raster[2]=0xff123456;
    current.raster[1]=0xff001111;
    scene_render(out);
    assert(AT(0,0)==0xff555555 && AT(1,0)==0xff001111);
    SceneLayer bg={0};
    bg.sets=1;
    bg.swatch[0]=0x123456;
    assert(scene_material(&bg,100,100)==1);
    current.raster[0]=0xff112233;
    scene_render(out);
    assert(scene_material(&bg,100,100)==0);
    assert(AT(0,0)==0xff333300 && AT(1,0)==0xff001111);
    /* Transparent grid art must reveal the correct backdrop for each palette. */
    memset(&scene,0,sizeof scene);
    scene.count=2;
    static uint32_t backdrop[48],icon[16];
    for (int i=0;i<48;i++) backdrop[i]=0xff204060;
    layer->s=(LayerSpec){.w=3,.h=1,.frames=1,.period=1,.key=1};
    layer->art[0]=backdrop;
    layer++;
    layer->s=(LayerSpec){.kind=1,.w=1,.h=1,.frames=1,.period=1,.key=0x1000000,
                          .cols=3,.rows=1,.stride=3,.code=7,.mask=255};
    layer->art[0]=icon;
    layer->erasures=2;
    layer->erase[0][0]=10; layer->erase[0][1]=1;
    layer->erase[1][0]=20; layer->erase[1][1]=2;
    icon[1]=0x80ffffff;
    current.raster[0]=0xff00000a; current.raster[1]=0xff000014; current.raster[2]=0xff000099;
    scene_render(out);
    assert(AT(0,0)==0xff204060 && AT(1,0)==0xff000002);
    assert(out[1]==0xff90a0b0 && out[9]==0xff000099);
    assert(current.raster[0]==0xff00000a);
    /* A foreground replacement must not inherit the ink phase beneath it. */
    SceneLayer sprite={0};
    sprite.s=(LayerSpec){.kind=4,.w=3,.h=1,.key=1};
    sprite.keys[0]=10;
    sprite.colors=1;
    scene_draw(&sprite,backdrop,out,0,0,0);
    assert(AT(0,0)==0xff204060 && AT(1,0)==0xff204060 && AT(2,0)==0xff000099);
    current.ram[0]=0;
    scene_render(out);
    assert(AT(0,0)==0xff00000a && out[1]==0xff00000a);
    memset(&scene,0,sizeof scene);
    memset(&current,0,sizeof current);
    scene.count=current.count=1;
    layer=scene.layer;
    layer->s=(LayerSpec){.kind=6,.w=2,.h=1,.frames=1,.period=3,.key=1,
                          .addr=3,.stride=1,.code=1};
    layer->nx=2;
    static uint32_t sheet[16*4];
    layer->art[0]=sheet;
    sheet[8]=0xffee5511;
    layer->poses[0]=(AtlasPose){.w=1,.h=2,.frame=1,.bits={0xc0}};
    current.pm[0]=(A2_Pattern){.w=1,.h=2,.bits={0xc0}};
    current.raster[0]=current.raster[336]=0xff123456;
    current.raster[337]=0xff000001;
    scene_render(out);
    assert(AT(0,0)==0xff000001 && AT(0,1)==0xffee5511);
    assert(current.raster[0]==0xff123456);
    layer->poses[0].mirror=1;
    scene_render(out);
    assert(out[4*1344+7]==0xffee5511);
    layer->s.mask=1;
    current.frame=3;
    scene_render(out);
    assert(out[4*1344+7]==0xff000001);
    current.pm[0].other[0]=0x80;
    scene_render(out);
    assert(AT(0,0)==0xff123456);
    current.count=2;
    current.pm[1]=current.pm[0];
    current.pm[1].channel=1;
    scene_render(out);
    assert(AT(0,0)==0xff123456);
    layer->s.stride=2;
    scene_render(out);
    assert(AT(0,0)==0xff000001);
    current.count=1;
    current.pm[0].bits[0]=0x40;
    scene_render(out);
    assert(AT(0,1)==0xff123456);
    puts("PASS PM atlas anchor, phase, mirror, overlap, limit and fallback");
    puts("PASS grid erase, backdrop, alpha, foreground and removal");
    puts("PASS material selection, occlusion, fallback and background");
    puts("PASS grid phase, visibility and occlusion");
    puts("PASS repeated grid, transparency, foreground and animation");
}
