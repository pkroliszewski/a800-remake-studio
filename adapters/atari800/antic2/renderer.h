#ifndef ANTIC2_RENDERER_H
#define ANTIC2_RENDERER_H
#include <stdint.h>
int A2_Render(const uint32_t *src, const uint32_t *paint, uint32_t *dst, int w, int h, int factor, int mode);
void A2_Scale(const uint32_t *src, uint32_t *dst, int w, int h, int factor);
int A2_HD(const uint32_t *src, const uint32_t *guard, uint32_t *dst, int w, int h, int factor);
int A2_Plus(const uint32_t *src, const uint32_t *guard, uint32_t *dst, int w, int h, int factor);
int A2_Save(const char *path, const uint32_t *pixels, int w, int h);
#endif
