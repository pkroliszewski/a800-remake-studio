/* Dump declared observations and packed Player/Missile masks, never all RAM. */
#include "adapters/atari800/scene.h"
int main(int argc,char **argv)
{
    if (argc!=2) return 2;
    FILE *f=fopen(argv[1],"rb");
    if (!f || fread(&current,sizeof current,1,f)!=1 || fgetc(f)!=EOF ||
        memcmp(current.magic,"ASR1",4) || current.observations>MAX_OBS || current.count>MAX_PM)
        return 1;
    fclose(f);
    printf("{\"frame\":%u,\"samples\":[",current.frame);
    for (unsigned i=0;i<current.observations;i++) {
        Observation o=current.obs[i];
        printf("%s{\"kind\":\"%s\",\"%s\":%u,\"value\":",i?",":"",
               o.type?"sta.abs_x":"ram.u8",o.type?"pc":"address",o.address);
        if (current.valid[i]) printf("%u}",current.sample[i]); else printf("null}");
    }
    printf("],\"cells\":{");
    int comma=0;
    for (unsigned i=0;i<RAM_LIMIT;i++) if (current.requested[i]) {
        printf("%s\"%u\":%u",comma?",":"",i,current.ram[i]);
        comma=1;
    }
    printf("},\"patterns\":[");
    for (unsigned i=0;i<current.count;i++) {
        A2_Pattern *p=current.pm+i;
        if (p->w<1 || p->w>64 || p->h<1 || p->h>64) return 1;
        printf("%s{\"channel\":%d,\"x\":%d,\"y\":%d,\"size\":[%d,%d],\"bits\":\"",
               i?",":"",p->channel,p->x,p->y,p->w,p->h);
        for (int j=0;j<(p->w*p->h+7)/8;j++) printf("%02x",p->bits[j]);
        printf("\"}");
    }
    puts("]}");
    return 0;
}
