#include "core/environment.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    FILE *f=fopen("build/synthetic.env1","rb");
    ArsRegion regions[2];
    uint32_t header[5],pixels[32]={1,1,0,0,0,0,0,0, 9,9,9,9,9,9,9,9, 3,3,3};
    uint8_t objects[32]={0};
    assert(f && fread(header,sizeof header,1,f)==1 && header[0]==0x31564e45 &&
           header[1]==8 && header[2]==4 && header[3]==2);
    assert(fread(regions,sizeof regions,1,f)==1 && fgetc(f)==EOF);
    fclose(f);
    uint32_t inks[2]={ars_ink(regions,pixels,objects,8,0,1),
                      ars_ink(regions+1,pixels,objects,8,0,1)};
    assert(inks[0]==1 && inks[1]==3 && !ars_dark(regions,inks,2,0));
    objects[0]=1;
    inks[0]=ars_ink(regions,pixels,objects,8,0,1);
    assert(!inks[0] && ars_dark(regions,inks,2,0));
    assert(ars_exposure(regions,100,1)==120 && ars_exposure(regions+1,190,1)==180);
    puts("PASS material regions, object exclusion, lighting and exposure");
}
