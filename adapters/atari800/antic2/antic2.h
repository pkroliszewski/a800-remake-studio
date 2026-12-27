#ifndef ANTIC2_H
#define ANTIC2_H
#include <SDL.h>
int A2_Splash(void);
int A2_Menu(void);
int A2_MenuRequested(void);
void A2_LostFocus(void);
void A2_ClearKeys(void);
int A2_StudioLive(void);
void A2_Init(int *argc, char **argv);
int A2_Key(const SDL_KeyboardEvent *key);
void A2_Reset(void);
int A2_Display(SDL_Renderer *renderer);
void A2_TestFrame(void);
#endif
