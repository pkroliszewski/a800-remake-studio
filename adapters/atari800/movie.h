#ifndef ARS_MOVIE_H
#define ARS_MOVIE_H
#include <stdint.h>

/* All calls are on the emulation thread. The audio callback never touches the writer. */
int Movie_Active(void);
void Movie_Start(const char *rom, unsigned width, unsigned height, double fps);
void Movie_Stop(void);
void Movie_PauseAudio(unsigned ms);
void Movie_Audio(const void *pcm, unsigned samples, unsigned rate, unsigned channels, unsigned bytes);
void Movie_Frame(const uint32_t *pixels, unsigned width, unsigned height);
const char *Movie_Message(void);
#endif
