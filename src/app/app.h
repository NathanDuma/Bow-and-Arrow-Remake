/* app.h - everything around the rules that Windows and the Nintendo 64 share: title, scrolls,
 * status panel, menus, options, saved games, smooth movement. Draws through the gfx_ functions. */
#ifndef APP_H
#define APP_H
#include "../core/game.h"

/* ---- given by the platform; colours are the 16 of the original's palette, then ours ---- */
enum { BLACK = 0, GREEN = 2, GREY = 7, SILVER = 8, RED = 9, YELLOW = 11, BLUE = 12, WHITE = 15,
       NIGHT = 16, DEEP, SEA, SKY, GOLD, BRONZE, CREAM, EMBER, COLOURS };
/* ours, red, green, blue: multiples of 8, so that both machines show the same */
#define OWN_COLOURS(C) C(0,0,40), C(0,16,72), C(8,40,112), C(24,72,160), C(248,184,32), C(136,80,0), C(248,240,200), C(200,56,16)
void gfx_fill(int x, int y, int w, int h, int colour);
void gfx_sprite(int sprite, int x, int y);           /* the background green is see-through */
/* the status panel's icons, twice as large, for a dark bar: their grey is see-through and black becomes cream.
 * Things twice as large are not drawn unless they fit the picture. */
void gfx_icon(int sprite, int x, int y);
void gfx_text(int font, int x, int y, const char *text, int length, int colour, int scale);     /* scale 1 or 2 */
void platform_save(const uint8_t *data, int size);
void platform_sound(int event_kind, int n);          /* EV_MUSIC, EV_SOUND, EV_NOISE; -1 = silence */

enum { SAVE_BYTES = 120, SAVES = 5 };                /* the same bytes as the original's B&ARROW.INI */
enum {
    IN_UP = 1, IN_DOWN = 2, IN_LEFT = 4, IN_RIGHT = 8,
    IN_SHOOT = 16,                                   /* hold to draw the bow, let go to shoot; also "yes" */
    IN_RELOAD = 32,                                  /* also "back" */
    IN_PAUSE = 64
};
typedef struct {
    uint32_t held, pressed;
    int mouse_x, mouse_y;                            /* on the picture */
    int mouse_dy;                                    /* movement since the last frame */
    int mouse_left, mouse_left_pressed, mouse_right_pressed, mouse_moved;
} Input;

enum { APP_TITLE, APP_GAME, APP_HELP };
enum { MENU_NONE, MENU_MAIN, MENU_LOAD, MENU_SAVE, MENU_OPTIONS, MENU_PAUSE, MENU_SCROLL };

typedef struct {
    Game g;
    int w, h;                                        /* the picture: 640 x 441 */
    int state, menu, menu_from, choice;
    uint32_t clock, title_time, over_time, hurt_time, idle, walk_time;
    int title_page, last_hurt, holding, smooth, fast, easy, sound, classic, pc, quit;
    uint8_t save[SAVE_BYTES];
    struct { int16_t x, y; uint8_t serial; } before[MAX_OBJECTS];
    int16_t archer_before;
} App;

enum { FRAME_LINES = 39 };                           /* the window title and menu the original's screen lost */
/* save: SAVE_BYTES read earlier, or NULL; pc: has a mouse and a way to quit */
void app_init(App *a, int screen_w, int screen_h, const uint8_t *save, uint32_t seed, int pc);
void app_frame(App *a, const Input *in, uint32_t microseconds);
void app_draw(App *a);
#endif
