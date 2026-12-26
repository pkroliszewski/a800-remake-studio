/* GPL-2.0-or-later */
#ifndef A2_MATERIALS_H
#define A2_MATERIALS_H
#include <stdint.h>

enum { A2_NONE, A2_STONE, A2_METAL, A2_EARTH, A2_WATER, A2_FIRE, A2_LEAVES, A2_GOLD, A2_KINDS, A2_GAP=128, A2_PERIOD=294912 };
typedef struct { int stone, metal, shadow, local, pixels[A2_KINDS]; } A2_MaterialStats;
int A2_ColourKind(uint32_t c);
void A2_Origin(int *x, int *y);
void A2_SurfaceMask(const uint32_t *src, uint8_t *map, int w, int h);
int A2_Materials(const uint32_t *src, const uint8_t *map, uint32_t *dst,
                 int w, int h, int left, int top, int direction, A2_MaterialStats *stats);
void A2_HeightMap(uint32_t *dst, int w, int h);
#endif
