#ifndef ARS_LAYERS_H
#define ARS_LAYERS_H
#include <stdint.h>
#include <stddef.h>
typedef struct {
    uint32_t *pixels;
    size_t width,height,pitch; /* pitch in pixels */
} ArsSurface;
int ars_expand(ArsSurface dst,const uint32_t *src,size_t w,size_t h,size_t pitch,unsigned scale);
int ars_backdrop(ArsSurface dst,const uint32_t *back,size_t rows,size_t top,size_t end,uint32_t key);
#endif
