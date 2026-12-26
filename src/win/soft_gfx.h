#include <stdint.h>
/* soft_gfx.h - draws the picture in memory (Windows and the tests) */
enum { PIC_W = 1024, PIC_H = 768 };
extern uint32_t picture[PIC_H][PIC_W];       /* 0xRRGGBB */
extern int picture_w, picture_h;
