#include "scene.h"
#include "transition.h"
static const char *scene_cart;
static int scene_saved,scene_replaced;
static int studio_populated(unsigned patterns);
static uint32_t event_frame[MAX_OBS];
static unsigned char event_value[MAX_OBS],event_seen[MAX_OBS];
unsigned A2_SceneWatch;
void A2_SceneStore(unsigned pc,unsigned value)
{
    for (unsigned i=0;i<scene.observations;i++)
        if (scene.obs[i].type && scene.obs[i].address==pc) {
            event_value[i]=value;
            event_frame[i]=Atari800_nframes;
            event_seen[i]=1;
        }
}

static int scene_present(void)
{
    memset(&current,0,sizeof current);
    memcpy(current.magic,"ASR1",4);
    current.frame=Atari800_nframes;
    current.observations=scene.observations;
    memcpy(current.obs,scene.obs,sizeof current.obs);
    memcpy(current.requested,scene.requested,sizeof current.requested);
    memcpy(current.raster,original,sizeof current.raster);
    for (unsigned i=0;i<scene.observations;i++) {
        Observation o=scene.obs[i];
        if (!o.type) {
            current.sample[i]=MEMORY_mem[o.address];
            current.valid[i]=1;
        } else if (event_seen[i] && event_frame[i]+1u==current.frame) {
            current.sample[i]=event_value[i];
            current.valid[i]=1;
        }
    }
    for (unsigned i=0;i<RAM_LIMIT;i++)
        if (scene.requested[i]) current.ram[i]=MEMORY_mem[i];
    for (int i=0;;i++) {
        A2_Pattern p;
        int status=A2_GetPattern(i,&p);
        if (!status) break;
        if (status<0) continue;
        if (current.count>=MAX_PM) return 0;
        current.pm[current.count++]=p;
    }
    int active=!studio_live || studio_view.finished;
    int populated=!studio_live || !active || !fade.length || studio_populated(current.count);
    scene_replaced=scene_present_transition(output,active,populated);
    scene_saved=1;
    return 1;
}
