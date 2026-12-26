#include "core/scene.h"
#include "renderer/layers.h"
#include <assert.h>

int main(int argc,char **argv)
{
    ArsSession a={0};
    assert(argc==2 && ars_load(&a.plan,argv[1]));
    a.frame=7;
    ArsSample v={0,7,512,1,0};
    assert(ars_resolve(&a,&v)==1);
    for (int i=1;i<=255;i++) {
        v.value=i;
        assert(ars_resolve(&a,&v)==2);
    }
    v.valid=0;
    assert(!ars_resolve(&a,&v));
    v.valid=1;
    ArsSession b=a;
    ars_reset(&a);
    a.frame=7;
    assert(!ars_resolve(&a,&v) && ars_resolve(&b,&v)==2);
    v.frame++;
    assert(!ars_resolve(&b,&v));
    v.frame--; v.address++;
    assert(!ars_resolve(&b,&v));
    uint32_t src[]={0,7,99,3,4,99},dst[72]={0},bg[64]={0};
    ArsSurface d={dst,8,8,9};
    assert(ars_expand(d,src,2,2,3,4));
    for (int y=0;y<8;y++) for (int x=0;x<8;x++) {
        assert(dst[y*9+x]==src[y/4*3+x/4]);
        bg[y*8+x]=11;
    }
    assert(!ars_backdrop(d,bg,8,1,9,0));
    assert(ars_backdrop(d,bg,8,1,4,0));
    assert(!dst[0] && dst[9]==11 && dst[13]==7 && !dst[17]);
    puts("PASS 256 values, missing/stale reads, session reset, pitch, scaling, layers");
}
