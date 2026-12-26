#include "scene.h"
#include <string.h>

int ars_load(ArsPlan *out,const char *name)
{
    unsigned char buf[262];
    FILE *f=fopen(name,"rb");
    if (!f) return 0;
    int ok=fread(buf,1,sizeof buf,f)==sizeof buf && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(buf,"ARP1",4) || buf[5]>=8) return 0;
    for (int i=6;i<262;i++) if (buf[i]>2) return 0;
    out->address=buf[4]+256u*buf[5];
    memcpy(out->select,buf+6,256);
    return 1;
}

unsigned ars_resolve(const ArsSession *s,const ArsSample *v)
{
    if (!v || v->valid!=1 || v->generation!=s->generation ||
        v->frame!=s->frame || v->address!=s->plan.address) return 0;
    return s->plan.select[v->value];
}

void ars_reset(ArsSession *s)
{
    s->generation++;
    s->frame=0;
}
