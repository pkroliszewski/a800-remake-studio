/* GPL-2.0-or-later. Track-to-atlas fallback for unmatched object masks. */
#ifndef A2_SUITS_H
#define A2_SUITS_H
enum { SW=72, SH=104 };
static int miner_ready;
static uint32_t suits[5][3][SH][SW];
static int suit_ink(uint32_t c,int role)
{
    for (int i=0;i<4;i++) if ((c&0xffffff)==ars_style.ink[(role-3)*4+i][0]) return 1;
    return 0;
}

static void suit_draw(const uint32_t *p,uint32_t *out,const uint8_t *obj)
{
    int i,x,y,j,k;
    for (i=0;i<CW*CH;i++) {
        int role=obj[i],w=1,h=1,dir=1,phase=0,anchor=0;
        if ((role!=3 && role!=4) || (i%CW && obj[i-1]==role) ||
            (i>=CW && obj[i-CW]==role)) continue;
        while (i%CW+w<CW && obj[i+w]==role) w++;
        while (i/CW+h<CH && obj[i+h*CW]==role) h++;
        const TrackRule *t=ars_style.track+(role-3);
        if (w<t->w0 || w>t->w1 || h<t->h0 || h>t->h1 || h>64) continue;
        unsigned pose=t->pose[h][0],rows=t->pose[h][1];
        if (pose>=5 || !rows || rows>SH) continue;
        const uint32_t *q=t->probe;
        unsigned first=(role-3)*4;
        int valid=1;
        for (y=0;y<h;y++) for (x=0;x<w;x++) {
            int q=i+y*CW+x;
            if (obj[q]!=role || (p[q]!=cave.blank && !suit_ink(p[q],role))) valid=0;
        }
        if (!valid) continue;
        if (!t->edge) {
            int span=0,sum=0,n=0,other=0,m=0;
            if (q[0]>=h || q[2]>h) continue;
            for (x=0;x<w;x++) {
                if ((p[i+x]&0xffffff)==ars_style.ink[first][0]) span++;
                if ((p[i+q[0]*CW+x]&0xffffff)==ars_style.ink[first][0]) {sum+=x;n++;}
                for (y=(int)q[1];y>=0 && y<(int)q[2];y++)
                    if ((p[i+y*CW+x]&0xffffff)==ars_style.ink[first+1][0]) {other+=x;m++;}
            }
            if (!n || !m || !span) continue;
            dir=other*n>sum*m ? 1 : -1;
            phase=span>=q[4] ? 2 : span>=q[3] ? 1 : 0;
            anchor=4*sum/n+2;
        } else {
            int edge=0;
            for (x=0;x<w;x++) if ((p[i+x]&0xffffff)==ars_style.ink[first][0]) edge=x;
            dir=edge<w/2 ? 1 : -1;
            unsigned col=dir==1 ? q[1] : q[2];
            if (w==q[0] && col<w && q[3]<h && q[4]<h)
                phase=p[i+q[3]*CW+col]!=cave.blank && p[i+q[4]*CW+col]!=cave.blank;
        }
        if (t->origin>SW) continue;
        for (j=0;j<h*4;j++) for (k=0;k<w*4;k++) {
            int u=t->edge ? (dir==1?k:w*4-1-k)*(int)t->origin/(w*4) : (int)t->origin+dir*(k-anchor);
            int v=j*rows/(h*4);
            uint32_t color=(u<0 || u>=SW) ? 0 : suits[pose][phase][v][u];
            int pos=(i/CW*4+j)*CP+i%CW*4+k;
            out[pos]=color ? color : cave.blank;
            bump_sprite(pos,color);
        }
    }
}
#endif
