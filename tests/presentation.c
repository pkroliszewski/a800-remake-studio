#include "adapters/atari800/presentation.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    View v={0};
    ViewEvidence e={0};
    uint32_t n[100],a[100],m[100];
    memset(a,255,sizeof a);
    unsigned frame=0,gen=1;
    uint64_t clock=0;
#define STEP(ms,show) (clock+=(ms),e.frame=++frame,e.generation=gen,view_step(&v,e,frame,gen,clock,show))
#define DRAW view_pixels(&v,n,a,m,100,1)
    for (int i=0;i<3001;i++) {
        STEP(20,1);
        assert(DRAW==n);
    }
    e.playable=e.valid=1;
    int warnings=0;
    unsigned char parts[3]={0};
    for (int i=0;i<610;i++) {
        /* Two seconds of silence after part two, then a late asset. */
        if (i==0) parts[0]=1;
        if (i==10) parts[1]=1;
        if (i==110) parts[2]=1;
        e.map=parts[0] && parts[1] && parts[2];
        warnings+=STEP(20,1);
        memset(n,i,sizeof n);
        assert(!memcmp(DRAW,n,sizeof n));
    }
    assert(warnings==1);
    e.assets=1;
    STEP(20,1);
    assert(v.phase==REVEAL && v.elapsed==0 && DRAW==n);
    STEP(20,1);
    assert(DRAW==m && m[0]!=n[0] && m[99]==n[99]);
    STEP(980,1);
    assert(DRAW==m && m[0]==a[0] && m[99]==n[99] && m[49]!=a[49] && m[49]!=n[49]);
    STEP(9000,0);
    STEP(9000,1);
    assert(v.elapsed==1000);
    View middle=v;
    e.valid=0;
    e.reason="P/M overflow";
    STEP(10,1);
    assert(DRAW==n);
    e.valid=1;
    v=middle;
    e.map=0;
    assert(!view_step(&v,e,frame,gen,clock,1) && DRAW==n);
    e.map=1;
    v=middle;
    assert(!view_step(&v,e,frame,gen+1,clock,1) && DRAW==n);
    gen++;
    STEP(0,1);
    assert(v.phase==REVEAL && DRAW==n);
    STEP(1000,1);
    e.room++;
    STEP(1,1);
    assert(DRAW==n);
    assert(v.phase==REVEAL && v.elapsed==0);
    STEP(1999,1);
    assert(v.phase==REVEAL && !v.finished);
    STEP(1,1);
    assert(DRAW==a && v.finished);
    /* A reset or room load can clear every startup signal. */
    gen++;
    e=(ViewEvidence){0};
    for (int i=0;i<30;i++) {
        STEP(20,1);
        assert(DRAW==a && v.phase==ENHANCED_VIEW);
    }
    for (int i=0;i<20;i++) {
        view_switch(&v);
        STEP(20,1);
        assert(DRAW==(i%2 ? a : n));
    }
    e.playable=e.valid=e.map=e.assets=1;
    v=(View){0};
    view_switch(&v);
    STEP(1,1);
    assert(DRAW==n);
    view_switch(&v);
    STEP(2000,1);
    assert(DRAW==n);
    view_switch(&v);
    STEP(20,1);
    assert(DRAW==a);
    puts("PASS title, staged loading, late asset, timeout, epochs, interruption, pause and manual switches");
}
