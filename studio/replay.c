#include "caves.h"
#include "pack.h"
#include "ars_mine.h"
#include "renderer.h"
#include "adapters/atari800/scene.h"
#include "adapters/atari800/frame.h"
static ArsBridge replay;
static uint32_t pixels[CP*CH*4];
static uint16_t height[CP*CH*4];

int A2_GetPattern(int index,A2_Pattern *out)
{
    if (index<0 || (unsigned)index>=replay.data.count) return 0;
    *out=replay.data.patterns[index];
    return 1;
}

int main(int argc,char **argv)
{
    if (argc==2 && !strcmp(argv[1],"--validate") && getenv("ARS_SCENE"))
        return load_scene(getenv("ARS_SCENE")) ? 0 : 1;
    if (argc==4 && getenv("ARS_SCENE")) {
        if (!load_scene(getenv("ARS_SCENE"))) return 1;
        FILE *in=fopen(argv[2],"rb");
        if (!in || fread(&current,sizeof current,1,in)!=1 || fgetc(in)!=EOF ||
            !compatible_scene()) return 1;
        fclose(in);
        scene_render(pixels);
        return A2_Save(argv[3],pixels,1344,960) ? 0 : 1;
    }
    if (argc!=6) {
        fprintf(stderr,"usage: replay plan.arp frame.arf out.png entrance.png deep.png\n");
        return 2;
    }
    if (!getenv("ARS_TEXTURE") || !getenv("ARS_PATTERNS") ||
        !getenv("ARS_BARRIER") || !getenv("ARS_ATLAS") || !getenv("ARS_SECONDARY") ||
        !ars_load(&replay.session.plan,argv[1]) ||
        !getenv("ARS_FIELD") || !cave_load(getenv("ARS_FIELD"),getenv("ARS_TEXTURE")) || !pack_load(getenv("ARS_PATTERNS"))) return 1;
    mine_init(getenv("ARS_BARRIER"),getenv("ARS_ATLAS"));
    miner_init(getenv("ARS_SECONDARY"));
    gallery=gallery_init(argv[4],ars_gain("ARS_GAIN_A"));
    deep_gallery=gallery_init(argv[5],ars_gain("ARS_GAIN_B"));
    if (!gallery || !deep_gallery || !mine_enabled || !miner_ready) return 1;
    if (!strcmp(argv[2],"--validate")) return 0;
    ArsCapture *f=&replay.data;
    FILE *input=fopen(argv[2],"rb");
    if (!input || fread(f,sizeof *f,1,input)!=1 || fgetc(input)!=EOF ||
        ferror(input) || !ars_valid_capture(f)) {
        fprintf(stderr,"incompatible or incomplete capture\n");
        return 1;
    }
    fclose(input);
    replay.session.generation=f->generation;
    ars_compose(&replay,pixels,height);
    printf("frame=%u sample=%u slot=%u terrain=%d sprites=%d bump=%d\n",
           f->frame,f->sample.value,replay.slot,replay.tiles,replay.hits,replay.lit);
    return A2_Save(argv[3],pixels,CP,CH*4) ? 0 : 1;
}
