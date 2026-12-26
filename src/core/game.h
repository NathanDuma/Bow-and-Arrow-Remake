/* game.h - the rules of Bow and Arrow 1.03, rebuilt from the original program's code.
 * No drawing, no sound, no clock, no memory allocation: the same file runs on Windows, on the
 * Nintendo 64 and in the tests, where it is compared step by step with the original. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>

enum {
    SPR_NONE,
#define SPRITE(name, w, h) SPR_##name,
#include "sprites.inc"
#undef SPRITE
    SPR_COUNT
};
extern const int16_t sprite_w[SPR_COUNT], sprite_h[SPR_COUNT];

enum { MAX_OBJECTS = 20, MAX_TIMERS = 18, MAX_EVENTS = 48, MAX_MARKS = 24, LEVELS = 22 };

typedef struct { int16_t left, top, right, bottom; } Rect;

/* one moving thing; the original's table is at DS:1628, 0x1e bytes an entry */
typedef struct {
    int16_t x, y, dx, dy, w, h;
    Rect bounds;
    int16_t score;
    int16_t extra;              /* high word of the score: enemies left in a wave */
    uint16_t handler;           /* what to do on leaving the bounds: the original's address, 0 = remove */
    uint8_t sprite;             /* SPR_NONE = free */
    uint8_t serial;             /* changes with every new object (for smooth drawing) */
} Object;

enum { EV_MUSIC, EV_SOUND, EV_NOISE, EV_TEXT, EV_HIGH_SCORE };
typedef struct { uint8_t kind, value; } Event;

typedef struct {
    Object obj[MAX_OBJECTS];
    int16_t objects;
    Rect field;                 /* top is negative: the area behind the status panel */
    int16_t panel;              /* height of the status panel */

    int16_t level, arrows, feathers, targets;
    int32_t score, high_score;
    int16_t dove;               /* the dove of level 7 still lives: fire on level 9 */
    int16_t falling;            /* targets hit but not gone yet */
    int16_t flying;             /* arrows in the air */
    int16_t escaped, escape_limit, level_begun, can_run_out;
    int16_t bonus, bonus_given;

    int16_t archer_y, archer_max_y, archer_sprite, loaded, drawn, released;
    int16_t cursor_x, cursor_y, sensitivity;
    int16_t hurt;               /* counts up each time the archer is hit */

    int16_t over, between, paused, died;
    int16_t fixes;              /* repair the original's bugs that leave the player stuck (0 = exactly as it was) */
    int16_t text;               /* message on the scroll */
    uint8_t a, b, c, d, e, f, dead, dead2, arrow2, arrow3;   /* this level's pictures */
    uint16_t hit;               /* this level's arrow rule (the original's address) */
    int16_t boss, boss_beat, eye_open;
    int16_t marks[MAX_MARKS], mark_count;                    /* arrows stuck in the bull's-eye */

    uint32_t now, timer_due[MAX_TIMERS], timer_every[MAX_TIMERS];
    uint32_t seed;
    uint8_t serial, post_release;
    Event events[MAX_EVENTS];
    int16_t event_count;
} Game;

void game_init(Game *g, int screen_w, int screen_h, uint32_t seed);
void game_new(Game *g);                     /* first scroll */
void game_resume(Game *g);                  /* scroll before level + 1, from a saved game */
void game_next_level(Game *g);              /* leave the scroll */
void game_step(Game *g, uint32_t microseconds);
void game_mouse_down(Game *g);              /* take hold of the bow */
void game_mouse_up(Game *g);                /* shoot */
void game_reload(Game *g);
void game_pause(Game *g);                   /* on / off */
void game_stop(Game *g);
void game_walk(Game *g, int direction);     /* one step without holding the bow (easy controls) */
#endif
