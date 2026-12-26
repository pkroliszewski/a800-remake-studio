#ifndef ANTIC2_H
#define ANTIC2_H
#include <SDL.h>
void A2_Init(int *argc, char **argv);
int A2_Key(const SDL_KeyboardEvent *key);
void A2_Reset(void);
int A2_Display(SDL_Renderer *renderer);
void A2_TestFrame(void);
#endif
