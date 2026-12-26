/* draw.h - the picture and the logo as display lists */
#ifndef DRAW_H
#define DRAW_H
#include <ultra64.h>
enum { SCREEN_W = 640, SCREEN_H = 480, LIST_LENGTH = 9000 };
/* Televisions hide the edge of the picture. Nintendo's "Safe Frame" (Developer News 1.3), in this resolution:
 * 42 from the sides and 32 from top and bottom for a set that hides 15%; Mario 64 keeps 44 and 32, Wave Race
 * 48 and 42 to 46. That is for old sets and left a wide black border on the owner's flat screen, so the game
 * stays inside 16 all round, its texts another 7 further in. */
enum { PICTURE_X = 16, PICTURE_Y = 16, PICTURE_W = SCREEN_W - 2 * PICTURE_X, PICTURE_H = SCREEN_H - 2 * PICTURE_Y };
void draw_begin(Gfx *list, u16 *cfb);
Gfx *draw_end(void);                     /* returns the end of the list */
extern int draw_overflow;                /* things left out because a list was full (should stay 0) */
typedef struct { Mtx projection, model; } LogoMatrices;
/* ends with draw_end */
void draw_logo(Gfx *list, LogoMatrices *m, u16 *cfb, u16 *zbuffer, int frame);
enum { LOGO_FRAMES = 210 };
#endif
