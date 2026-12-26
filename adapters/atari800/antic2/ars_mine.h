/* GPL-2.0-or-later. Bake HD art once, keeping the pack's hardware bounds. */


static uint32_t *mine_png(const char *file,unsigned w,unsigned h)
{
    png_image im={0};
    im.version=PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&im,file)) return NULL;
    if (im.width!=w || im.height!=h) { png_image_free(&im); return NULL; }
    im.format=PNG_FORMAT_BGRA;
    uint32_t *data=malloc(PNG_IMAGE_SIZE(im));
    if (!data) { png_image_free(&im); return NULL; }
    if (!png_image_finish_read(&im,NULL,data,0,NULL)) { free(data); return NULL; }
    return data;
}

#include "adapters/atari800/poses.h"
static void mine_init(const char *barrier,const char *atlas)
{
    uint32_t *pixels=mine_png(barrier,96,160);
    if (!pixels) return;
    memcpy(rubble,pixels,sizeof rubble);
    free(pixels);
    mine_enabled=ars_bake_poses(getenv("ARS_POSES"),atlas);
}

/* Clear confirmed replacement ink before reconstructing the playfield.
   Preserve the native raster for recognition, diagnostics and collisions. */
static const uint32_t *mine_background(const uint32_t *src,uint32_t *tmp,int crop)
{
    int copied=0;
    for (int n=0;;n++) {
        A2_Pattern p;
        int dx,dy,status=A2_GetPattern(n,&p);
        if (!status) break;
        int direct;
        if (status<0 || p.y<VIEW_TOP || p.y+p.h>VIEW_END) continue;
        if (!pack_match(&p,crop,&dx,&dy,&direct)) continue;
        if (!copied) {
            memcpy(tmp,src,CW*CH*sizeof *tmp);
            copied=1;
        }
        for (int i=0;i<p.w*p.h;i++) {
            unsigned mask=128u>>(i%8);
            if ((p.bits[i/8]&mask) && !(p.other[i/8]&mask))
                tmp[(p.y+i/p.w)*CW+p.x+i%p.w]=cave.blank;
        }
    }
    return copied ? tmp : src;
}

static void miner_init(const char *file)
{
    uint32_t *sheet=mine_png(file,SW,15*SH);
    if (!sheet) return;
    memcpy(suits,sheet,sizeof suits);
    miner_ready=1;
    free(sheet);
}

/* The supplied backdrop has the same aspect ratio as the full raster.
   Crop to the playfield after scaling, keeping the lamp in the gallery. */
#define GALLERY_TOP (VIEW_TOP*4*CP)
#define GALLERY_END (VIEW_END*4*CP)
static uint32_t *gallery,*deep_gallery;

static uint32_t *gallery_init(const char *file,int gain)
{
    uint32_t *sheet=mine_png(file,1484,1060);
    if (!sheet) { fprintf(stderr,"ANTIC-II gallery unavailable\n"); return NULL; }
    uint32_t *pixels=malloc(GALLERY_END*sizeof *gallery);
    if (pixels) {
        for (int y=VIEW_TOP*4;y<VIEW_END*4;y++) for (int x=0;x<CP;x++) {
            int u=(2*x+1)*1484/(2*CP),v=(2*y+1)*1060/(8*CH);
            uint32_t c=sheet[v*1484+u];
            pixels[y*CP+x]=0xff000000u|((((c&0xff00ff)*gain)>>8)&0xff00ff)|
                ((((c&0xff00)*gain)>>8)&0xff00);
        }
    }
    free(sheet);
    return pixels;
}

