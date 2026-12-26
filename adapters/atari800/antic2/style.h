#ifndef ARS_STYLE_H
#define ARS_STYLE_H
#include <stdint.h>
typedef struct {
    uint32_t channel,w0,w1,h0,h1,range[4][2],edge,origin,probe[5],pose[65][2];
} TrackRule;
typedef struct {
    uint32_t first,last,ink[8][3],beam[2],neutral,wall[2][6];
    uint32_t line[3];
    TrackRule track[2];
} ArsStyle;
extern ArsStyle ars_style;
#define VIEW_TOP ((int)ars_style.first)
#define VIEW_END ((int)ars_style.last)
#endif
