#include "adapters/atari800/scene.h"
#include "adapters/atari800/transition.h"
#include <assert.h>

static uint32_t screen[1344*960];
static void present(unsigned n,unsigned changes,uint32_t color)
{
    current.frame=n;
    for (unsigned i=0;i<changes;i++) current.ram[i]++;
    for (unsigned i=0;i<336*240;i++) current.raster[i]=color;
    scene_present_transition(screen);
}

int main(void)
{
    fade=(SceneTransition){0,100,50,2,3,2,5,1,{{0,1,336,239}}};
    present(1,0,0xffdddddd);
    present(2,1,0xffffffff);
    assert(screen[0]==0xffffffff && screen[5400]==0xffffffff);
    present(3,50,0xffaa0000);
    uint32_t dim=screen[5400];
    assert(screen[0]==0xffffffff && dim<0xffffffff);
    present(4,2,0xffbb0000);
    assert(screen[0]==0xffffffff && screen[5400]<dim);
    present(5,0,0xffcc0000);
    assert(screen[0]==0xffffffff);
    present(6,0,0xff888888);
    assert(screen[0]==0xff888888 && screen[5400]<0xff888888);
    present(7,0,0xff888888);
    assert(screen[5400]==0xff888888);
    for (int i=8;i<14;i++) present(i,80,0xff333333);
    assert(screen[0]==0xff333333);
    present(16,80,0xff999999);
    assert(screen[5400]==0xff999999);
    puts("PASS room transition");
}
