#include "layers.h"
#include <string.h>

static int valid(ArsSurface d)
{
    return d.pixels && d.width && d.height && d.width<=d.pitch &&
           d.pitch<=SIZE_MAX/sizeof(uint32_t)/d.height;
}

int ars_expand(ArsSurface d,const uint32_t *src,size_t w,size_t h,size_t pitch,unsigned scale)
{
    if (!valid(d) || !src || !scale || scale>4 || d.width%scale || d.height%scale ||
        w!=d.width/scale || h!=d.height/scale || pitch<w || pitch>SIZE_MAX/sizeof(*src)/h)
        return 0;
    for (size_t y=0;y<h;y++) {
        uint32_t *row=d.pixels+y*scale*d.pitch;
        for (size_t x=0;x<w;x++)
            for (unsigned i=0;i<scale;i++) row[x*scale+i]=src[y*pitch+x];
        for (unsigned i=1;i<scale;i++) memcpy(row+i*d.pitch,row,w*scale*sizeof(*row));
    }
    return 1;
}

int ars_backdrop(ArsSurface d,const uint32_t *back,size_t rows,size_t top,size_t end,uint32_t key)
{
    if (!valid(d) || !back || top>end || end>d.height || end>rows) return 0;
    for (size_t y=top;y<end;y++) {
        uint32_t *row=d.pixels+y*d.pitch;
        for (size_t x=0;x<d.width;x++) if (row[x]==key) row[x]=back[y*d.width+x];
    }
    return 1;
}
