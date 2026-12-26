#ifndef ARS_ENVIRONMENT_H
#define ARS_ENVIRONMENT_H
#include <stdint.h>
typedef struct {
    uint32_t start,end,light,known,majority,lo,hi,cluster,ambient,floor_boost,limit,count,colors[16];
} ArsRegion;

static inline int ars_known(const ArsRegion *r,uint32_t ink)
{
    for (unsigned j=0;j<r->count;j++) if (r->colors[j]==ink) return 1;
    return 0;
}

/* Scan tightly packed pixels. Object coverage excludes a sample from both passes. */
static inline uint32_t ars_ink(const ArsRegion *r,const uint32_t *p,const uint8_t *objects,
                               unsigned width,uint32_t blank,int infer)
{
    unsigned start=r->start*width,end=r->end*width,total=0,n=0;
    int votes=0;
    uint32_t ink=blank;
    for (unsigned i=start;i<end;i++) {
        if (objects[i] || p[i]==blank) continue;
        total++;
        if (!votes) ink=p[i];
        votes+=p[i]==ink ? 1 : -1;
    }
    if (!votes) return blank;
    for (unsigned i=start;i<end;i++) n+=p[i]==ink && !objects[i];
    if (ars_known(r,ink) && n>=r->known) return ink;
    return infer && n>=r->majority && n>total/2 ? ink : blank;
}

static inline int ars_dark(const ArsRegion *regions,const uint32_t *inks,unsigned n,uint32_t blank)
{
    for (unsigned i=0;i<n;i++) if (regions[i].light && inks[i]!=blank) return 0;
    return 1;
}

static inline int ars_exposure(const ArsRegion *r,unsigned level,int floor)
{
    unsigned value=level+r->ambient+(floor ? r->floor_boost : 0);
    return value>r->limit ? r->limit : value;
}
#endif
