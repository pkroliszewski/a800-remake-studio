/* Live presentation only. The caller retains the last output between frames.
   A single ASR1 capture always renders the unmodified, instantaneous scene. */
static void scene_dim(uint32_t *out, unsigned step, unsigned duration)
{
    double t=(double)step/duration;
    unsigned dark=(unsigned)(205*t*t*(3-2*t)+0.5), light=256-dark;
    for (unsigned i=0;i<fade.count;i++) {
        const uint32_t *r=fade.areas[i];
        for (unsigned y=r[1]*4;y<(r[1]+r[3])*4;y++) {
            uint32_t *pixel=out+1344*y+4*r[0];
            for (unsigned x=0;x<r[2]*4;x++) {
                uint32_t c=pixel[x];
                unsigned rb=(((c&0xff00ff)*light+12*dark)>>8)&0xff00ff;
                unsigned g=((((c>>8)&255)*light+9*dark)&0xff00);
                pixel[x]=0xff000000|rb|g;
            }
        }
    }
}

/* Track the map during startup too, so even a change on the first frame
   after handoff can fade from the last fully composed picture. */
static int scene_present_transition(uint32_t *out, int active)
{
    static unsigned char previous[RAM_LIMIT];
    static uint32_t held[1344*960];
    static unsigned seen,last,age,still,reveal;
    if (!fade.length) { scene_render(out); return 0; }
    const unsigned char *map=current.ram+fade.start;
    unsigned changed=0;
    if (!seen || current.frame!=last+1u) {
        age=still=reveal=0;
    } else {
        for (unsigned i=0;i<fade.length;i++) changed+=map[i]!=previous[i];
    }
    memcpy(previous,map,fade.length);
    last=current.frame;
    seen=1;
    int replaced=changed>=fade.threshold;
    if (!active) {
        age=still=reveal=0;
        scene_render(out);
        return replaced;
    }
    if (!age && !reveal && replaced) {
        memcpy(held,out,sizeof held);
        age=1;
        still=0;
    }
    if (age) {
        still=changed ? 0 : still+1;
        /* A cleared map can be quiet for several frames during reset.
           Keep the package's own timeout as the upper bound. */
        int cleared=!current.count && !memcmp(map,map+1,fade.length-1);
        if (age<=fade.limit && (still<fade.quiet || cleared)) {
            memcpy(out,held,sizeof held);
            scene_dim(out,age<fade.out_frames ? age : fade.out_frames,fade.out_frames);
            age++;
            return replaced;
        }
        reveal=age>fade.out_frames ? fade.in_frames : (age-1)*fade.in_frames/fade.out_frames;
        age=0;
    }
    scene_render(out);
    if (reveal) {
        --reveal;
        scene_dim(out,reveal,fade.in_frames);
    }
    return replaced;
}
