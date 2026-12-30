#include "movie.h"
#include "studio_ui.h"
int Movie_Active(void){return 0;}
void Movie_Start(const char *rom,unsigned w,unsigned h,double fps){}
void Movie_Stop(void){}
void Movie_Audio(const void *p,unsigned n,unsigned r,unsigned c,unsigned b){}
void Movie_Frame(const uint32_t *p,unsigned w,unsigned h){}
const char *Movie_Message(void){return NULL;}
void Studio_ClearUI(void){}
void Studio_Card(SDL_Renderer *r,int selected,const char *mode,int fullscreen,int recording,int page,int overlays){}
void Studio_Label(SDL_Renderer *r,int kind,const char *s,int top){}

#include <jni.h>
static SDL_atomic_t controls, start_pending;
enum { TOUCH_START = 32, START_FRAMES = 8 };
JNIEXPORT void JNICALL Java_io_github_pkroliszewski_a800rs_GameActivity_setControls(
    JNIEnv *env, jclass cls, jint mask)
{
    int previous = SDL_AtomicSet(&controls,mask);
    if ((mask & TOUCH_START) && !(previous & TOUCH_START))
        SDL_AtomicSet(&start_pending,1);
}
/* A tap may begin and end between two emulator frames. Keep the rising
   edge until the emulation thread consumes it, then honour longer holds. */
int ARS_StartFrame(void)
{
    static int remaining;
    if (SDL_AtomicSet(&start_pending,0)) remaining = START_FRAMES;
    if (remaining > 0) {
        --remaining;
        return 1;
    }
    return (SDL_AtomicGet(&controls) & TOUCH_START) != 0;
}
int ARS_Controls(void) { return SDL_AtomicGet(&controls); }
JNIEXPORT void JNICALL Java_io_github_pkroliszewski_a800rs_GameActivity_switchView(
    JNIEnv *env, jclass cls)
{
    SDL_Event e = {0};
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = SDLK_F5;
    e.key.keysym.mod = KMOD_CTRL;
    SDL_PushEvent(&e);
}
