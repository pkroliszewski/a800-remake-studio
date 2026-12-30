#ifndef ARS_STUDIO_UI_H
#define ARS_STUDIO_UI_H
#include <SDL.h>
enum { STUDIO_DISPLAY, STUDIO_FULLSCREEN, STUDIO_RECORD, STUDIO_SETTINGS, STUDIO_QUIT, STUDIO_ROWS };
enum { UI_CARD, UI_HINT, UI_RECORDING, UI_NOTICE, UI_CONSOLE, UI_WATCH, UI_COUNT };
void Studio_Card(SDL_Renderer *renderer,int selected,const char *mode,int fullscreen,int recording,int page,int overlays);
const uint32_t *Studio_Compose(int kind,const uint32_t *pixels,int w,int h);
void Studio_Label(SDL_Renderer *renderer,int kind,const char *text,int top);
void Studio_Console(SDL_Renderer *renderer,const char *lines,const char *input,int top);
int Studio_Warp(const char *name,int pairs[16][2],char *names,size_t size);
void Studio_ClearUI(void);
#endif
