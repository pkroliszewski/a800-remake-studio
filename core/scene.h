#ifndef ARS_SCENE_H
#define ARS_SCENE_H
#include <stdint.h>
#include <stdio.h>

/* ARP1: one frame-end byte, 256 material indices, zero means passthrough. */
typedef struct { uint16_t address; uint8_t select[256]; } ArsPlan;
typedef struct { uint32_t generation, frame; uint16_t address; uint8_t valid, value; } ArsSample;
typedef struct { uint32_t generation, frame; ArsPlan plan; } ArsSession;

int ars_load(ArsPlan *,const char *);
unsigned ars_resolve(const ArsSession *,const ArsSample *);
void ars_reset(ArsSession *);
#endif
