#include "adapters/atari800/scene.h"
#include <assert.h>

int main(void)
{
    double gate=0;
    pano.clock=(PanoramaClock){.coarse=1,.fine=2,.duration=3,.rate=4,
        .stage=3,.pos=4,.steps=2,.start=10,.end=20,.total=12,.split=9};
    current.ram[3]=3;
    for (int tick=0;tick<12;tick++) {
        current.ram[1]=3-tick/4;
        current.ram[2]=4-tick%4;
        double p=pano_progress(&gate);
        assert(p>=tick*.0625-1e-10 && p<=tick*.0625+1e-10 && gate==0);
        current.frame+=60;
        current.ram[4]++;
        assert(pano_progress(&gate)==p);
    }
    current.ram[1]=0;
    current.ram[2]=255;
    assert(pano_progress(&gate)==.75 && gate==0);
    current.ram[3]=2;
    current.ram[4]=20;
    assert(pano_progress(&gate)==.875 && gate==.5);
    current.ram[3]=1;
    current.ram[4]=10;
    assert(pano_progress(&gate)==.875);
    current.ram[4]=20;
    assert(pano_progress(&gate)==1 && gate==1);

    uint32_t back[4]={0},pixels[]={0xff000000,0xffffffff,0xffeeeeee,0xff000000};
    pano.back=back;
    pano.clip.w=pano.clip.h=2;
    Plane plane={{.x=-1,.w=2,.h=2,.travel=1},pixels};
    pano_plane(&plane,.5);
    assert(back[0]==0xff7f7f7f && !back[1] && back[2]==0xff000000 && !back[3]);
    assert(pano_over(0xffabcdef,0)==0xffabcdef);
    assert(pano_over(0xffabcdef,0xff123456)==0xff123456);
    assert(!pano_matches(&pano.still));
    pano.still=(MatchList){1,{{1,0}}};
    assert(!pano_matches(&pano.still));
    current.requested[1]=1;
    assert(pano_matches(&pano.still));
    /* The flash register is useful for diagnostics, never as an exposure control. */
    light.spec=(LightSpec){.phase=5,.minimum=2,.hz=4,.tile={1,2,3,4}};
    light.rays.pixels=pixels;
    current.ram[1]=3;
    current.ram[2]=4;
    current.ram[3]=3;
    light_begin(1);
    assert(light.seconds==0 && light.energy==.32);
    current.ram[2]=1;
    light_begin(1);
    double energy=light.energy;
    assert(energy>.32 && light.seconds==.75);
    Glint a=light_glint(scene.layer+1,100,64);
    Glint b=light_glint(scene.layer+4,108,72);
    assert(a.sweep==b.sweep && a.star==b.star && b.x==32 && b.y==32);
    assert(light_glint(scene.layer+1,108,64).sweep!=a.sweep);
    current.ram[5]=255;
    current.frame+=100;
    light_begin(1);
    assert(light.energy==energy);
    current.ram[1]=1;
    light_begin(1);
    assert(!light.energy);
    current.ram[1]=3;
    current.ram[3]=2;
    light_begin(1);
    assert(!light.energy);
    current.ram[3]=3;
    light_begin(0);
    assert(!light.energy);
    assert(light_screen(0x73102030,0xffffffff,0)==0x73102030);
    assert(light_screen(0x73102030,0xff000000,256)==0x73102030);
    assert(light_screen(0x73102030,0xffffffff,256)==0x73ffffff);
    assert(light_screen(0xff808080,0xff808080,256)==0xffc0c0c0);
    puts("PASS screen blend, exposure, pause, glint alignment and phase independence");
    puts("PASS panorama clock, stage continuity, clipping, fractional motion and capture validity");
}
