#include "adapters/atari800/scene.h"
#include <assert.h>

int main(void)
{
    SceneLayer *l=scene.layer;
    l->s=(LayerSpec){.cols=3,.rows=3,.stride=4,.code=9,.mask=255};
    memset(current.ram,9,12);
    assert(edge_mask(l,0,0)==0);
    int offsets[]={1,6,9,4};
    for (unsigned sides=0;sides<16;sides++) {
        for (int i=0;i<4;i++) current.ram[offsets[i]]=sides&(1u<<i) ? 0 : 9;
        assert(edge_mask(l,1,1)==sides);
    }
    memset(current.ram,9,12);
    current.ram[0]=current.ram[10]=0;
    assert(edge_mask(l,1,1)==(128|32));
    l->ledges[2]=1;
    current.ram[1]=current.ram[6]=2;
    assert(edge_mask(l,1,1)==(1|32));
    puts("PASS edges, corners, boundary, stride and ledges");
}
