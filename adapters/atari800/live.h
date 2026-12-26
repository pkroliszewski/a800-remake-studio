#include "adapters/atari800/frame.h"
static ArsBridge ars_live;
static int ars_active,ars_captured;

static int ars_present_frame(void)
{
    ArsCapture *f=&ars_live.data;
    memset(f,0,sizeof *f);
    memcpy(f->magic,"ARF1",4);
    f->size=sizeof *f;
    f->frame=Atari800_nframes;
    f->generation=ars_live.session.generation;
    f->crop=VIDEOMODE_src_offset_top;
    f->tag=ready;
    f->lighting=!!bump;
    f->direction=bump_direction;
    unsigned addr=ars_live.session.plan.address;
    f->sample=(ArsSample){f->generation,f->frame,addr,1,MEMORY_mem[addr]};
    memcpy(f->native,original,sizeof f->native);
    A2_CaveObjects(original,f->modes,f->objects,cave.channel,cave.score,cave.height,cave.width);
    for (int i=0;;i++) {
        A2_Pattern p;
        int status=A2_GetPattern(i,&p);
        if (!status) break;
        if (status<0) continue;
        if (f->count==ARS_TRACKS) return 0;
        f->patterns[f->count++]=p;
    }
    if (!ars_valid_capture(f)) return 0;
    ars_compose(&ars_live,output,heights);
    pack_hits=ars_live.hits;
    art_pixels=ars_live.tiles;
    bump_pixels=ars_live.lit;
    reconstructed=0;
    ars_captured=1;
    return 1;
}

static int ars_save_frame(const char *dir)
{
    if (scene_saved) {
        char file[160];
        snprintf(file,sizeof file,"%s/frame.asr",dir);
        FILE *out=fopen(file,"wb");
        if (!out) return 0;
        int ok=fwrite(&current,sizeof current,1,out)==1;
        return fclose(out)==0 && ok;
    }
    if (!ars_captured) return 1;
    char name[160];
    snprintf(name,sizeof name,"%s/frame.arf",dir);
    FILE *f=fopen(name,"wb");
    if (!f) return 0;
    int ok=fwrite(&ars_live.data,sizeof ars_live.data,1,f)==1;
    return fclose(f)==0 && ok;
}
