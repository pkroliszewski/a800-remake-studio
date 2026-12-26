/* Each dimension has a sheet of 4 cells x 3 phases x 2 directions. */
static int ars_bake_poses(const char *file,const char *atlas)
{
    unsigned char rows[512][6],magic[4];
    if (!file) return 0;
    FILE *f=fopen(file,"rb");
    if (!f) return 0;
    int ok=fread(magic,1,4,f)==4 && !memcmp(magic,"APS1",4);
    size_t bytes=fread(rows,1,sizeof rows,f);
    ok=ok && bytes && !(bytes%6) && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok) return 0;
    for (size_t i=0;i<bytes/6;i++) {
        unsigned char *r=rows[i];
        if (r[2]>3 || r[3]>3 || r[4]>2 || r[5]>1 || !(r[0]|r[1])) return 0;
        for (size_t k=0;k<i;k++) if (!memcmp(rows[k],r,3)) return 0;
    }
    FILE *images=fopen(atlas,"rb");
    if (!images) return 0;
    uint32_t count;
    unsigned char matched[PACK_MAX]={0};
    if (fread(&count,4,1,images)!=1 || !count || count>32) goto fail;
    for (unsigned j=0;j<count;j++) {
        uint32_t size;
        if (fread(&size,4,1,images)!=1 || !size || size>8388608) goto fail;
        unsigned char *buf=malloc(size);
        if (!buf) goto fail;
        png_image im={0};
        im.version=PNG_IMAGE_VERSION;
        uint32_t *pixels=NULL;
        int valid=fread(buf,1,size,images)==size && png_image_begin_read_from_memory(&im,buf,size)
            && im.width<=256 && im.height<=24*256 && !(im.height%24);
        im.format=PNG_FORMAT_BGRA;
        unsigned w=im.width,h=im.height/24;
        valid=valid && (pixels=malloc(PNG_IMAGE_SIZE(im))) && png_image_finish_read(&im,NULL,pixels,0,NULL);
        png_image_free(&im);
        free(buf);
        if (!valid) { free(pixels); goto fail; }
        for (unsigned n=0;n<pack.count;n++) {
            PackSprite *s=pack.sprite+n;
            if (s->w*4!=w || s->h*4!=h) continue;
            for (size_t i=0;i<bytes/6;i++) {
                unsigned char *r=rows[i];
                if (s->source!=r[0]+256u*r[1] || s->channel!=r[2]) continue;
                if (matched[n]) { free(pixels); goto fail; }
                unsigned frame=(r[3]*3+r[4])*2+r[5];
                memcpy(s->rgba,pixels+frame*w*h,w*h*4);
                matched[n]=1;
            }
        }
        free(pixels);
    }
    for (unsigned n=0;n<pack.count;n++) {
        PackSprite *s=pack.sprite+n;
        for (size_t i=0;i<bytes/6;i++)
            if (s->source==rows[i][0]+256u*rows[i][1] && s->channel==rows[i][2] && !matched[n]) goto fail;
    }
    if (fgetc(images)!=EOF) goto fail;
    fclose(images);
    return 1;
fail:
    fclose(images);
    return 0;
}

static int ars_gain(const char *variable)
{
    const char *value=getenv(variable);
    char *end=NULL;
    if (!value || !*value) return 256;
    long gain=strtol(value,&end,10);
    return *end || gain<0 || gain>256 ? 256 : (int)gain;
}
