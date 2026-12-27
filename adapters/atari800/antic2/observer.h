/* GPL-2.0-or-later */
#ifndef A2_OBSERVER_H
#define A2_OBSERVER_H
#include <stdio.h>
#include <stdint.h>
extern int A2_Recording;
int A2_Wanted(void);
void A2_Begin(int drawing);
void A2_Instruction(int address);
void A2_Line(int y, int ir, int mode, int row, int h, int v, int dma);
void A2_Load(int address);
void A2_Colour(int y, int x, int reg, int value);
void A2_Analyse(const uint32_t *pixels, int width, int height, int left, int top);
void A2_Write(FILE *out);
void A2_Clear(void);
int A2_Relief(const uint32_t *src, uint32_t *dst, int w, int h);
void A2_PM(const uint8_t *row, int start, int end);
void A2_Map(const uint32_t *src, uint32_t *dst);
void A2_CaveObjects(const uint32_t *, uint8_t *, uint8_t *, unsigned, uint32_t, unsigned, unsigned);
enum { A2_PATTERN_LIMIT=64*64 };
typedef struct {
    int channel,x,y,w,h,overlap;
    uint8_t bits[A2_PATTERN_LIMIT/8],other[A2_PATTERN_LIMIT/8];
} A2_Pattern;
int A2_Overflow(void);
int A2_GetPattern(int index,A2_Pattern *out);
void A2_Patterns(FILE *out);
void A2_Dma(int y,int base,int single,int a,int b,int c,int d,int m);
void A2_Graf(int y,int x,int reg,int value);
extern unsigned A2_WatchPC,A2_SceneWatch;
void A2_SceneStore(unsigned pc,unsigned value);
void A2_ObserveStore(unsigned addr,unsigned index,unsigned value,unsigned x);
#endif
