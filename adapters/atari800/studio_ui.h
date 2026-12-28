#ifndef ARS_STUDIO_UI_H
#define ARS_STUDIO_UI_H
#include <SDL.h>
enum { STUDIO_DISPLAY, STUDIO_FULLSCREEN, STUDIO_RECORD, STUDIO_QUIT, STUDIO_ROWS };
enum { UI_CARD, UI_HINT, UI_RECORDING, UI_NOTICE, UI_COUNT };
void Studio_Card(SDL_Renderer *renderer,int selected,const char *mode,int fullscreen,int recording);
void Studio_Label(SDL_Renderer *renderer,int kind,const char *text,int top);
void Studio_ClearUI(void);
#endif
