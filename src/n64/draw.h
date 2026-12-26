/* draw.h - the picture and the logo as display lists */
#ifndef DRAW_H
#define DRAW_H
#include <ultra64.h>
enum { SCREEN_W = 640, SCREEN_H = 480, PICTURE_Y = 20, LIST_LENGTH = 9000 };
void draw_begin(Gfx *list, u16 *cfb);
Gfx *draw_end(void);                     /* returns the end of the list */
extern int draw_overflow;                /* things left out because a list was full (should stay 0) */
typedef struct { Mtx projection, model; } LogoMatrices;
/* ends with draw_end */
void draw_logo(Gfx *list, LogoMatrices *m, u16 *cfb, u16 *zbuffer, int frame);
enum { LOGO_FRAMES = 210 };
#endif
