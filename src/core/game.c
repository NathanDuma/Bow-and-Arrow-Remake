/* game.c - see game.h. The number after each function is its address in the original B&ARROW.EXE. */
#include "game.h"
#include <string.h>

const int16_t sprite_w[SPR_COUNT] = { 0,
#define SPRITE(name, w, h) w,
#include "sprites.inc"
#undef SPRITE
};
const int16_t sprite_h[SPR_COUNT] = { 0,
#define SPRITE(name, w, h) h,
#include "sprites.inc"
#undef SPRITE
};

/* rules for objects leaving their bounds, and for arrows hitting things: the original's addresses */
enum {
    AT_REMOVE = 0, AT_WRAP = 0x2eb6, AT_BOUNCE = 0x2fd4, AT_GUARD = 0x3140, AT_HOVER = 0x32d4,
    AT_ESCAPE = 0x3412, AT_WAVE = 0x5d52, AT_ARROW_GONE = 0x6d04, AT_TARGET_GONE = 0x6d6c,
    HIT_BALLOON = 0x353c, HIT_HARPY = 0x370a, HIT_TREE = 0x38c2, HIT_FLYER = 0x3c92,
    HIT_BLACK_ARCHER = 0x3e18, HIT_DEMON = 0x3ff0, HIT_POT = 0x4172, HIT_MADMAN = 0x486e,
    HIT_DRAGON = 0x4b7e, HIT_GUARD = 0x4dca, HIT_WATCHER = 0x50a6, HIT_BAT = 0x528a,
    HIT_BULLSEYE = 0x5438, HIT_VULTURE = 0x582e, HIT_BUBBLE = 0x5aa4
};
enum { TEXT_THE_END = 60, TEXT_MISSED = 65, TEXT_NO_ARROWS = 90 };
enum { ARCHER_LINE = 0x62 };

static void level_complete(Game *g);
static void game_over(Game *g, int text);
static int target_gone(Game *g, int i);

static void emit(Game *g, int kind, int value)
{
    if (g->event_count < MAX_EVENTS) {
        g->events[g->event_count].kind = (uint8_t)kind;
        g->events[g->event_count++].value = (uint8_t)value;
    }
}
static void sound(Game *g, int n) { emit(g, EV_SOUND, n); }

static int rnd(Game *g)                                  /* the C library's rand(), 2:025c */
{
    g->seed = g->seed * 0x343fdu + 0x269ec3u;
    return (int)(g->seed >> 16 & 0x7fff);
}
static int rnd_range(Game *g, int range) { return rnd(g) / (0x7fff / range); }

static void set_timer(Game *g, int id, uint32_t ms)
{
    g->timer_every[id] = ms * 1000;
    g->timer_due[id] = g->now + ms * 1000;
}
static void kill_timer(Game *g, int id) { g->timer_every[id] = 0; }
static void kill_timers(Game *g)                         /* 6e2e */
{
    for (int i = 1; i < MAX_TIMERS; i++) kill_timer(g, i);
}

static int add(Game *g, int x, int y, int sprite, int dx, int dy, Rect bounds, int handler, int score, int extra) /* 272a */
{
    if (g->objects >= MAX_OBJECTS) return -1;
    g->objects++;
    int i = 0;
    while (i < MAX_OBJECTS && g->obj[i].sprite != SPR_NONE) i++;
    if (i >= MAX_OBJECTS) return -1;
    Object *o = &g->obj[i];
    o->x = (int16_t)x; o->y = (int16_t)y; o->dx = (int16_t)dx; o->dy = (int16_t)dy;
    o->w = sprite_w[sprite]; o->h = sprite_h[sprite];
    o->bounds = bounds;
    o->handler = (uint16_t)handler;
    o->score = (int16_t)score; o->extra = (int16_t)extra;
    o->sprite = (uint8_t)sprite;
    o->serial = ++g->serial;
    return i;
}

static void drop(Game *g, int i)                         /* 2db8 */
{
    if (g->obj[i].sprite == SPR_NONE) return;
    g->obj[i].sprite = SPR_NONE;
    g->objects--;
}
static void drop_all(Game *g) { for (int i = 0; i < MAX_OBJECTS; i++) drop(g, i); }

static void add_score(Game *g, int i)                    /* 6db8 */
{
    g->score += g->obj[i].score;
    g->falling++;
    if (g->obj[i].score < 0) sound(g, 9);
}

static Rect rect(int l, int t, int r, int b)
{
    Rect q = { (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b };
    return q;
}

/* ---- leaving the bounds: 0 = done with this object for this tick ---------------------------- */

static int arrow_gone(Game *g, int i)                    /* 6d04 */
{
    drop(g, i);
    g->flying--;
    if (g->arrows == 0 && g->flying == 0 && g->falling < g->targets && g->can_run_out) {
        g->died = 0;
        game_over(g, TEXT_NO_ARROWS);
    }
    return 0;
}

static int target_gone(Game *g, int i)                   /* 6d6c */
{
    drop(g, i);
    g->targets--;
    g->falling--;
    if (g->targets == 0 && g->falling == 0) level_complete(g);
    return 0;
}

static int wrap(Object *o)                               /* 2eb6: balloons start again at the bottom */
{
    o->y = o->bounds.bottom;
    if (o->score >= 0) {
        o->score = (int16_t)(o->score < 10 ? 0 : o->score - 10);
        o->extra = 0;
    }
    return 0;
}

static int bounce(Object *o)                             /* 2fd4 */
{
    if (o->x > o->bounds.right || o->x < o->bounds.left) o->dx = (int16_t)-o->dx;
    if (o->y > o->bounds.bottom || o->y < o->bounds.top) o->dy = (int16_t)-o->dy;
    /* original bug, kept: a penalty (a negative score) is forgotten at the first bounce */
    o->score = (int16_t)(o->score - 10);
    if (o->score < 0) o->score = 0;
    return 0;
}

static int iabs(int v) { return v < 0 ? -v : v; }

static int guard_turn(Game *g, Object *o)                /* 3140: throws a trident at the left end */
{
    if (o->x < o->bounds.left) {
        o->sprite = g->f;
        int to_x = -o->x, to_y = g->archer_y - o->y + 0x26, dx, dy;
        if (to_y == 0) {
            dx = -12; dy = 0;
        } else if (iabs(to_x) > iabs(to_y)) {
            dx = -8; dy = (int16_t)(8 * to_y) / iabs(to_x);
        } else {
            dy = 8; dx = (int16_t)(8 * to_x) / iabs(to_y);
        }
        add(g, o->x - 5, o->y + 0x1b, g->b, dx, dy, g->field, AT_REMOVE, 0, 0);
    } else {
        o->sprite = g->e;
    }
    o->dx = (int16_t)-o->dx;
    return 1;
}

static int hover(Game *g, Object *o)                     /* 32d4: follows the archer in steps of 100 */
{
    int above = g->archer_y + 0x32 < o->y;
    if (o->y > o->bounds.bottom) {
        if (above) o->dy = -3;
        else { o->bounds.top = o->y; o->bounds.bottom = (int16_t)(o->y + 100); }
    } else if (above) {
        o->bounds.bottom = o->y; o->bounds.top = (int16_t)(o->y - 100);
    } else {
        o->dy = 3;
    }
    return 1;
}

static int escape(Game *g, int i)                        /* 3412: flew past the archer */
{
    Object *o = &g->obj[i];
    if (o->x < o->bounds.left) {
        if (g->level == 7 && (o->sprite == g->a || o->sprite == g->b)) {
            sound(g, 9);
            g->dove = 0;
            g->score -= 200;
        }
        g->escaped++;
        g->falling++;
        target_gone(g, i);
    } else if (o->y > o->bounds.bottom || o->y < o->bounds.top) {
        o->dy = (int16_t)-o->dy;
    }
    return 0;
}

static void add_wave_enemy(Game *g, int w, int h, int dx, int dy, int left)
{
    int x = g->field.right + 0x5a + w * 2;
    int y = g->field.top + 0x46 + rnd_range(g, g->field.bottom - g->field.top - 0x8c - h);
    add(g, x, y, g->a, dx, dy, rect(g->field.right + 0x5a, g->field.top, x, g->field.bottom), AT_WAVE, 200, left);
}

static int wave(Game *g, int i)                          /* 5d52: enters the screen; the next one lines up */
{
    Object *o = &g->obj[i];
    if (o->y <= o->bounds.top || o->bounds.bottom <= o->y) o->dy = (int16_t)-o->dy;
    if (o->x <= o->bounds.left) {
        /* original bug: with all 20 places taken the next enemy, and so the rest of the wave, is lost */
        if (g->fixes && g->objects >= MAX_OBJECTS) return 0;
        o->bounds.left = g->field.left;
        o->bounds.top = (int16_t)(o->y - o->h / 2);
        o->bounds.bottom = (int16_t)(o->h / 2 + o->y);
        o->handler = AT_ESCAPE;
        int left = (int16_t)(o->extra - 1);
        if (left != 0) add_wave_enemy(g, o->w, o->h, o->dx, o->dy, left);
    }
    return 0;
}

static int out_of_bounds(Game *g, int i)
{
    switch (g->obj[i].handler) {
    case AT_WRAP:        return wrap(&g->obj[i]);
    case AT_BOUNCE:      return bounce(&g->obj[i]);
    case AT_GUARD:       return guard_turn(g, &g->obj[i]);
    case AT_HOVER:       return hover(g, &g->obj[i]);
    case AT_ESCAPE:      return escape(g, i);
    case AT_WAVE:        return wave(g, i);
    case AT_ARROW_GONE:  return arrow_gone(g, i);
    default:             return target_gone(g, i);
    }
}

/* ---- moving, and hitting the archer --------------------------------------------------------- */

static void move(Game *g, int i)                         /* 292a */
{
    Object *o = &g->obj[i];
    if (o->dx != 0 || o->dy != 0) {
        o->x = (int16_t)(o->x + o->dx);
        o->y = (int16_t)(o->y + o->dy);
        if (o->x > o->bounds.right || o->y > o->bounds.bottom || o->x < o->bounds.left || o->y < o->bounds.top) {
            if (o->handler == AT_REMOVE) {
                o->x = (int16_t)(o->x - o->dx);
                o->y = (int16_t)(o->y - o->dy);
                drop(g, i);
            } else if (out_of_bounds(g, i) == 0) {
                return;
            }
        }
    }
    if (o->x >= ARCHER_LINE || o->y <= g->archer_y + 0x14 - o->h || o->y >= g->archer_y + 0x78) return;
    if (o->sprite != g->a && o->sprite != g->b && o->sprite != g->c && o->sprite != g->d) {
        o->bounds.left = ARCHER_LINE;                    /* touching the archer: goes no further */
        return;
    }
    int gone = 1;
    switch (g->level) {
    case 9: case 12: case 14: case 19: case 20: case 22:
        break;
    case 13:
        if (o->sprite == g->a || o->sprite == g->b) g->targets--;
        break;
    case 15:
        gone = o->sprite == g->d;
        break;
    case 18:
        gone = o->sprite == g->b;
        break;
    default:
        g->targets--;
    }
    /* original bug: an enemy already hit that still reaches the archer is never counted as gone */
    if (g->fixes && gone && o->handler == AT_TARGET_GONE) g->falling--;
    g->hurt++;
    if (--g->feathers < 1) {
        g->died = 1;
        game_over(g, g->level + 60);
    } else {
        if (gone) drop(g, i);
        sound(g, 9);
        /* original bug: when the last enemy of a wave touches the archer, the level never ends */
        if (g->fixes && g->targets == 0 && g->falling == 0) level_complete(g);
    }
}

/* ---- arrows hitting things: i is the arrow, (ax, ay) its tip -------------------------------- */

static void fall(Game *g, int j) { g->obj[j].handler = AT_TARGET_GONE; add_score(g, j); }

static void ricochet(Object *arrow, int sprite)
{
    arrow->x += 9; arrow->dx = -9; arrow->sprite = (uint8_t)sprite;
}

static void hit_balloon(Game *g, int ax, int ay)         /* 353c: levels 1, 2 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if ((o->sprite == g->a || o->sprite == g->b) && o->x < ax && ax < o->x + o->w && o->y + 5 < ay && ay < o->y + o->h - 0x13) {
            o->dy = 5;
            if (o->sprite == g->b) { o->sprite = g->dead2; g->targets++; }
            else { o->sprite = g->dead; sound(g, 2); }
            fall(g, j);
            return;
        }
    }
}

static void hit_harpy(Game *g, int i, int ax, int ay)    /* 370a: level 19 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if ((o->sprite == g->a || o->sprite == g->b) && o->x < ax && ax < o->x + o->w && o->y + 5 < ay && ay < o->y + o->h - 0x13) {
            o->dy = 5; o->sprite = g->dead; o->bounds.bottom = g->field.bottom;
            fall(g, j); arrow_gone(g, i); sound(g, 6);
            return;
        }
    }
}

static void hit_tree(Game *g, int i)                     /* 38c2: level 9 */
{
    Object *r = &g->obj[i];
    int ax = r->x + r->w - 1, ay = r->h / 2 + r->y;
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        int tree = o->sprite == g->b || o->sprite == g->c;
        int inside_y = o->y < ay && ay < o->y + o->h;
        if (o->sprite == g->a && o->x < ax && inside_y) {
            g->score += o->score;
            sound(g, 2); drop(g, j); arrow_gone(g, i);
            return;
        }
        if (r->sprite == SPR_ARROW && o->sprite == g->d && o->x < ax && ax < o->x + o->w && inside_y) {
            r->sprite = g->arrow2; r->y -= 6; r->h = 15;                 /* the arrow catches fire */
            return;
        }
        if (r->sprite == g->arrow2 && tree && o->x + 0x1b < ax && o->y < r->y + r->h && r->y < o->y + o->h) {
            o->dy = 1; sound(g, 11); o->sprite = g->dead;
            add_score(g, j); arrow_gone(g, i);
            return;
        }
        if (r->sprite == SPR_ARROW && tree && o->x < ax && inside_y) {
            arrow_gone(g, i);
            return;
        }
    }
}

static void hit_flyer(Game *g, int i, int ax, int ay)    /* 3c92: levels 4, 6, 8 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (o->sprite == g->a && o->x < ax && o->y < ay && ay < o->y + o->h) {
            o->dx = -1; o->bounds.left = (int16_t)(o->x - 4); o->sprite = g->dead;
            fall(g, j); arrow_gone(g, i); sound(g, 3);
            return;
        }
    }
}

static void hit_black_archer(Game *g, int i, int ax, int ay)     /* 3e18: level 22 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if ((o->sprite == g->a || o->sprite == g->b || o->sprite == g->c) && o->x + 0x41 < ax && o->y + 10 < ay && ay < o->y + o->h - 10) {
            kill_timer(g, 16); kill_timer(g, 14);
            o->bounds.bottom = (int16_t)(o->y + 6); o->dy = 1; o->sprite = g->dead;
            fall(g, j); arrow_gone(g, i); sound(g, 6);
            return;
        }
    }
}

static void hit_demon(Game *g, int i, int ax, int ay)    /* 3ff0: level 18, only while the eye is open */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (o->sprite == g->f && o->x + 0xf < ax && ax < o->x + 0x1b && o->y + 0xf < ay && ay < o->y + 0x1b) {
            o->bounds.left = (int16_t)(o->x - 6); o->sprite = g->dead;
            fall(g, j); arrow_gone(g, i); sound(g, 6);
            return;
        }
    }
}

static void slow_down(int32_t *dx, int32_t *dy, int limit)
{
    while (*dx * *dx + *dy * *dy >= limit) { *dx /= 2; *dy /= 2; }
}

static void hit_pot(Game *g, int i)                      /* 4172: level 14, up and off the pot onto the rat */
{
    Object *r = &g->obj[i];
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (r->sprite == SPR_ARROW) {
            int ax = r->x + r->w - 1, ay = r->y + 2;
            if (o->sprite == g->b && o->x < ax && ax < o->x + o->w && o->y < ay && ay < o->y + o->h) {
                sound(g, 9); arrow_gone(g, i);
                return;
            }
            if (o->sprite == g->a && o->x < ax && o->y < ay && ay < o->y + o->h) {
                ricochet(r, g->c); sound(g, 7);
                return;
            }
            if (o->sprite == g->e && o->x + 4 < ax) {
                if (o->y + 0x37 < ay && ay < o->y + 0x40) {
                    r->x = (int16_t)ax; r->y = (int16_t)(ay - 0x3c); r->dx = 0; r->dy = -9;
                    r->h = 0x3c; r->w = 5; r->sprite = g->arrow2;
                    sound(g, 8);
                    return;
                }
                if (o->y + 0x35 < ay && ay < o->y + o->h) {
                    arrow_gone(g, i);
                    return;
                }
            }
        } else if (r->sprite == g->arrow2) {
            int ax = r->x + 2, ay = r->y;
            if (o->sprite == g->a && ay < o->y + o->h && o->y < ay && o->x < ax && ax < o->x + o->w) {
                int32_t dx = g->field.right - ax, dy = g->field.bottom - ay - g->panel - 100;
                slow_down(&dx, &dy, 0x52);
                r->x = (int16_t)ax; r->y = (int16_t)ay; r->dx = (int16_t)dx; r->dy = (int16_t)dy;
                r->w = 15; r->sprite = g->arrow3;
                sound(g, 7);
                return;
            }
        } else if (r->sprite == g->arrow3) {
            int ax = r->x + 7, ay = r->y + 0x3c;
            if (o->sprite == g->d && o->y < ay && o->x < ax && ax < o->x + o->w) {
                sound(g, 2);
                add_score(g, j); arrow_gone(g, i); target_gone(g, j);
                return;
            }
        }
    }
}

static void hit_madman(Game *g, int i, int ax, int ay)   /* 486e: level 13 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        int inside_y = o->y < ay && ay < o->y + o->h;
        if (o->sprite == g->a && o->x < ax && inside_y) {        /* he throws his axe */
            o->sprite = g->b; o->w = sprite_w[g->b];
            arrow_gone(g, i); sound(g, 8);
            add(g, o->x - 0x2d, o->y + 15, g->c, -10, 0, g->field, AT_REMOVE, 0, 0);
            return;
        }
        if (o->sprite == g->c && o->x < ax && inside_y) {
            sound(g, 7); arrow_gone(g, i);
            return;
        }
        if (g->fixes && o->handler == AT_TARGET_GONE) continue;          /* original bug: could be shot twice */
        if (o->sprite == g->b && o->x + 0x46 < ax && o->y + 10 < ay && ay < o->y + o->h) {
            o->dx = -1; o->bounds.left = (int16_t)(o->x - 4);
            fall(g, j); arrow_gone(g, i); sound(g, 3);
            return;
        }
    }
}

static void hit_dragon(Game *g, int i, int ax, int ay)   /* 4b7e: level 15 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (o->sprite == g->a && o->x + 7 < ax && ax < o->x + o->w && o->y + 7 < ay && ay < o->y + o->h - 7) {
            arrow_gone(g, i);                                    /* burnt by its breath */
            return;
        }
        if ((o->sprite == g->b || o->sprite == g->c) && o->x + 0xf < ax && ax < o->x + 0x1c && o->y + 9 < ay && ay < o->y - 0x1c + o->h) {
            if (o->y + 0x17 < ay && ay < o->y + 0x1d) {
                add_score(g, j); arrow_gone(g, i); target_gone(g, j);
            } else {
                sound(g, 8); ricochet(&g->obj[i], g->d);
            }
            return;
        }
    }
}

static void hit_guard(Game *g, int i, int ax, int ay)    /* 4dca: level 20 */
{
    if (ax > g->field.right) return;
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (o->sprite == g->e && o->x < ax && o->y + 10 < ay && ay < o->y + o->h) {
            add(g, o->x - 5, o->y, g->d, o->dx, 0, rect(o->x - 4 * o->dx, g->field.top, g->field.right, g->field.bottom), AT_REMOVE, 0, 0);
            sound(g, 8); ricochet(&g->obj[i], g->c);
            return;
        }
        if (o->sprite == g->f && o->x + 0xb < ax && o->y + 0xc < ay && ay < o->y + o->h) {
            o->bounds.right = (int16_t)(o->x + 4); o->dx = 1; o->sprite = g->dead;
            fall(g, j); arrow_gone(g, i); sound(g, 11);
            return;
        }
    }
}

static void hit_watcher(Game *g, int i, int ax, int ay)  /* 50a6: level 11 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if ((o->sprite == g->a || o->sprite == g->b) && o->x < ax && ax < o->x + o->w && o->y < ay && ay < o->y + o->h) {
            if (o->sprite == g->a) { arrow_gone(g, i); return; }
            o->dx = -1; o->bounds.left = (int16_t)(o->x - 4); o->sprite = g->dead;
            sound(g, 3); fall(g, j);
            return;
        }
    }
}

static void hit_bat(Game *g, int ax, int ay)             /* 528a: level 17 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if ((o->sprite == g->a || o->sprite == g->b) && o->x < ax && ax < o->x + 0x16 && o->y + 0xe < ay && ay < o->y + 0x1a) {
            o->dx = -1; o->dy = 0; o->bounds.left = (int16_t)(o->x - 4); o->sprite = g->dead;
            sound(g, 3); fall(g, j);
            return;
        }
    }
}

static void hit_bullseye(Game *g, int i, int ax, int ay) /* 5438: levels 5, 10, 16, 21 */
{
    Object *r = &g->obj[i];
    int through_ring = 0;
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (g->level == 21 && o->sprite == g->b && o->x - 4 < ax && ax < o->x + 8 && o->y + 9 < ay && ay < o->y + o->h - 9)
            r->sprite = g->arrow2;
        if (r->sprite == g->arrow2) through_ring = 1;
        if (o->sprite != g->a || o->x + 0x19 >= ax || ax >= o->x + o->w - 7 || o->y + 7 >= ay || ay >= o->y + o->h - 8) continue;

        int row = ay - o->y, centre = 0, near = 0;
        g->falling = 1;
        arrow_gone(g, i);
        g->falling--;
        if (g->mark_count < MAX_MARKS) g->marks[g->mark_count++] = (int16_t)row;
        sound(g, 2);
        if (row < 15) g->score += 100;
        else if (row < 20) g->score += 200;
        else if (row < 26) { near = 1; g->score += 300; }
        else if (row < 29) { centre = 1; g->score += 2000; }
        else if (row < 35) { near = 1; g->score += 300; }
        else if (row < 41) g->score += 200;
        else g->score += 100;

        if (g->level == 21 ? through_ring && (near || centre) : centre) level_complete(g);
        else if (g->arrows == 0 && g->flying == 0) { g->died = 0; game_over(g, TEXT_MISSED); }
        return;
    }
}

static void hit_vulture(Game *g, int i, int ax, int ay)  /* 582e: level 7 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if ((o->sprite == g->a || o->sprite == g->b) && o->x < ax && o->y + 0x1e < ay && ay < o->y + o->h - 0x14) {
            o->bounds.left = (int16_t)(o->x - 4); o->dx = -1; o->sprite = g->dead;
            fall(g, j); arrow_gone(g, i); sound(g, 6);
            return;
        }
        if ((o->sprite == g->e || o->sprite == g->f) && o->x < ax && ax < o->x + o->w && o->y + 10 < ay && ay < o->y + o->h - 12) {
            target_gone(g, j); add_score(g, j); arrow_gone(g, i);        /* the dove! */
            g->dove = 0;
            /* original bug: shooting the dove last leaves level 7 without an end */
            if (g->fixes && !g->over && !g->between && g->targets == 0 && g->falling == 0) level_complete(g);
            return;
        }
    }
}

static void hit_bubble(Game *g, int ax, int ay)          /* 5aa4: levels 3, 12 */
{
    for (int j = 0; j < MAX_OBJECTS; j++) {
        Object *o = &g->obj[j];
        if (o->sprite == g->a && o->x < ax && ax < o->x + o->w && o->y + 5 < ay && ay < o->y + o->h - 5) {
            sound(g, 4);
            o->dy = 1; o->sprite = g->dead; o->bounds.bottom = (int16_t)(o->y + 4); o->handler = AT_REMOVE;
            add_score(g, j);
            if (add(g, o->x, o->y, g->e, -4, -4, g->field, AT_TARGET_GONE, 0, 0) < 0 && g->fixes) {
                /* original bug: with all 20 places taken (many arrows in the air) what was in the bubble
                 * is lost, still counts as falling, and the level never ends */
                g->targets--; g->falling--;
                if (g->targets == 0 && g->falling == 0) level_complete(g);
            }
            return;
        }
        if (g->c && o->sprite == g->c && o->x < ax && ax < o->x + o->w && o->y + 4 < ay && ay < o->y + o->h - 4) {
            emit(g, EV_NOISE, 50);
            o->sprite = g->d;
            return;
        }
    }
}

static void arrow_hits(Game *g, int i)
{
    int ax = g->obj[i].x + g->obj[i].w - 1, ay = g->obj[i].y + 2;
    switch (g->hit) {
    case HIT_BALLOON:      hit_balloon(g, ax, ay); break;
    case HIT_HARPY:        hit_harpy(g, i, ax, ay); break;
    case HIT_TREE:         hit_tree(g, i); break;
    case HIT_FLYER:        hit_flyer(g, i, ax, ay); break;
    case HIT_BLACK_ARCHER: hit_black_archer(g, i, ax, ay); break;
    case HIT_DEMON:        hit_demon(g, i, ax, ay); break;
    case HIT_POT:          hit_pot(g, i); break;
    case HIT_MADMAN:       hit_madman(g, i, ax, ay); break;
    case HIT_DRAGON:       hit_dragon(g, i, ax, ay); break;
    case HIT_GUARD:        hit_guard(g, i, ax, ay); break;
    case HIT_WATCHER:      hit_watcher(g, i, ax, ay); break;
    case HIT_BAT:          hit_bat(g, ax, ay); break;
    case HIT_BULLSEYE:     hit_bullseye(g, i, ax, ay); break;
    case HIT_VULTURE:      hit_vulture(g, i, ax, ay); break;
    case HIT_BUBBLE:       hit_bubble(g, ax, ay); break;
    }
}

/* ---- timers (the original's game window procedure, 13d8) ------------------------------------ */

static void tick_archer_walk(Game *g)
{
    int centre = g->archer_y + 0x46;
    if (g->cursor_x >= 0x8d || (g->cursor_y > centre - g->sensitivity && centre + g->sensitivity > g->cursor_y)) return;
    game_walk(g, g->cursor_y > g->archer_y + 0x45 ? 1 : -1);
}

static void tick_catapult(Game *g)
{
    kill_timer(g, 9);
    for (int i = 0; i < MAX_OBJECTS; i++) {
        Object *o = &g->obj[i];
        if (o->sprite == g->f) {
            o->sprite = g->e;
            set_timer(g, 9, 4000);
        } else if (o->sprite == g->e) {
            o->sprite = g->f;
            int32_t dx = -o->x, dy = g->archer_y + 0x32 - o->y;
            slow_down(&dx, &dy, 0x32);
            add(g, o->x, o->y - 4, g->b, dx, dy, g->field, AT_REMOVE, 400, 0);
            set_timer(g, 9, 700);
        }
    }
}

static void tick_demon(Game *g)
{
    kill_timer(g, 12);
    for (int i = 0; i < MAX_OBJECTS; i++) {
        Object *o = &g->obj[i];
        if (g->eye_open == 0 && o->sprite == g->a) {
            add(g, o->x, o->y, g->e, o->dx, o->dy, o->bounds, AT_HOVER, 0, 0);
            g->eye_open = 1;
            set_timer(g, 12, 200);
            return;
        }
        if (o->sprite == g->e) {
            o->sprite = g->f;
            set_timer(g, 12, 200);
            return;
        }
        if (o->sprite == g->f) {
            add(g, o->x - 0x32, o->y + 0x16, g->b, -12, 0,
                rect(0, g->field.top + g->panel + 1, g->field.right, g->field.bottom - g->panel - 1), AT_REMOVE, 0, 0);
            drop(g, i);
            set_timer(g, 12, (uint32_t)(rnd(g) / 0x15 + 500));
            g->eye_open = 0;
            return;
        }
    }
}

static void tick_black_archer(Game *g)
{
    Object *o = &g->obj[g->boss];
    int middle = o->h / 2 + o->y;
    g->boss_beat++;
    if (g->flying == 0) {                                /* line up with the archer */
        if (g->archer_y + 0x28 < middle && middle < g->archer_y + 100) o->dy = 0;
        else o->dy = o->y < g->archer_y ? 5 : -5;
    } else {                                             /* dodge the arrows */
        int danger = 0, speed = 0;
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *r = &g->obj[i];
            if (r->sprite != SPR_ARROW) continue;
            if (r->y < o->y) danger = (int16_t)(danger + r->x);
            else if (r->y > o->y + o->h) danger = (int16_t)(danger - r->x);
            else {
                speed = 5;
                danger = (int16_t)(r->y < middle ? danger + r->x : danger - r->x);
            }
        }
        o->dy = (int16_t)(danger < 1 ? -speed : speed);
    }
    if (g->boss_beat > 2 && g->archer_y - 0x32 < middle && middle < g->archer_y + 0xbe) {
        g->boss_beat = 0;
        o->sprite = g->b;
        set_timer(g, 16, 200);
    }
}

static void timer(Game *g, int id)
{
    switch (id) {
    case 1:                                              /* everything moves */
        for (int i = 0; i < MAX_OBJECTS; i++) {
            if (g->obj[i].sprite != SPR_NONE) move(g, i);
            int s = g->obj[i].sprite;
            if (s == SPR_ARROW || (g->arrow2 && s == g->arrow2) || (g->arrow3 && s == g->arrow3)) arrow_hits(g, i);
        }
        break;
    case 2:                                              /* the bow is drawn */
        kill_timer(g, 2);
        g->archer_sprite = SPR_ARCHER3;
        g->drawn = 1; g->loaded = 0;
        if (g->released) set_timer(g, 4, 200);
        break;
    case 3: tick_archer_walk(g); break;
    case 4:                                              /* let go too early: shoots now */
        kill_timer(g, 4);
        g->post_release = 1;
        break;
    case 5:                                              /* wings flap */
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *o = &g->obj[i];
            if (o->sprite == g->a) o->sprite = g->b;
            else if (o->sprite == g->b) o->sprite = g->a;
            else if (o->sprite == g->e) o->sprite = g->f;
            else if (o->sprite == g->f) o->sprite = g->e;
        }
        break;
    case 6:                                              /* trees throw apples */
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *o = &g->obj[i];
            if (o->sprite == g->b) o->sprite = g->c;
            else if (o->sprite == g->c) {
                o->sprite = g->b;
                add(g, o->x - 10, o->y + 0x23, g->a, -7, 0, g->field, AT_REMOVE, 400, 0);
            }
        }
        break;
    case 7:                                              /* watchers throw lightning */
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *o = &g->obj[i];
            if (o->sprite == g->d) {
                emit(g, EV_NOISE, 20);
                add(g, o->x - 0x3c, o->y, g->b, -13, 0, g->field, AT_REMOVE, 0, 0);
            }
        }
        break;
    case 8:                                              /* dragon's wings */
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *o = &g->obj[i];
            if (o->sprite == g->c) o->sprite = g->b;
            else if (o->sprite == g->b) o->sprite = g->c;
        }
        break;
    case 9: tick_catapult(g); break;
    case 10:                                             /* the dragon breathes fire */
        kill_timer(g, 10);
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *o = &g->obj[i];
            if (o->sprite == g->b || o->sprite == g->c)
                add(g, o->x - 0x2f, o->y, g->a, o->dx, o->dy,
                    rect(o->bounds.left - 0x2f, o->bounds.top, o->bounds.right - 0x2f, o->bounds.bottom), AT_BOUNCE, 0, 0);
        }
        set_timer(g, 11, 700);
        break;
    case 11:
        kill_timer(g, 11);
        for (int i = 0; i < MAX_OBJECTS; i++)
            if (g->obj[i].sprite == g->a) { drop(g, i); set_timer(g, 10, 1000); }
        break;
    case 12: tick_demon(g); break;
    case 13:                                             /* harpies shoot */
        for (int i = 0; i < MAX_OBJECTS; i++) {
            Object *o = &g->obj[i];
            if (o->sprite == g->a) {
                o->sprite = g->b;
                add(g, o->x, o->y + 0x19, g->c, -12, 0,
                    rect(0, g->field.top + g->panel + 2, g->field.right, g->field.bottom - g->panel - 2), AT_REMOVE, 0, 0);
            } else if (o->sprite == g->b) o->sprite = g->a;
        }
        break;
    case 14: tick_black_archer(g); break;
    case 16: {                                           /* the Black Archer shoots */
        Object *o = &g->obj[g->boss];
        if (o->sprite == g->b) {
            if (o->y + 0x30 <= g->field.bottom - g->panel && g->field.top + g->panel <= o->y + 0x2e) {
                o->sprite = g->c;
                add(g, o->x - 0x1e, o->y + 0x2f, g->d, -9, 0, g->field, AT_REMOVE, 0, 0);
            }
        } else {
            kill_timer(g, 16);
            o->sprite = g->a;
        }
        break; }
    }
}

void game_step(Game *g, uint32_t microseconds)
{
    uint8_t due[MAX_TIMERS];
    g->now += microseconds;
#define IS_DUE(t) (g->timer_every[t] != 0 && (int32_t)(g->now - g->timer_due[t]) >= 0)
    for (int t = 0; t < MAX_TIMERS; t++) due[t] = IS_DUE(t);
    for (int t = 0; t < MAX_TIMERS; t++) {
        if (!due[t] || !IS_DUE(t)) continue;
        g->timer_due[t] = g->now + g->timer_every[t];
        timer(g, t);
        if (g->post_release) { g->post_release = 0; game_mouse_up(g); }
    }
}

/* ---- the levels ----------------------------------------------------------------------------- */

static void level_timers(Game *g)                        /* 6e62 */
{
    switch (g->level) {
    case 6: case 8:           set_timer(g, 5, 100); break;
    case 7: case 11: case 17: set_timer(g, 5, 250); break;
    case 9:  set_timer(g, 6, 1500); break;
    case 12: set_timer(g, 7, 1000); break;
    case 14: set_timer(g, 9, 1000); break;
    case 15: set_timer(g, 8, 250); set_timer(g, 10, 1000); break;
    case 18: set_timer(g, 12, 200); break;
    case 19: set_timer(g, 13, 700); break;
    case 22: set_timer(g, 14, 300); break;
    }
    set_timer(g, 1, 25);
}

static void start_wave(Game *g, int dx, int dy, int count, int hit)      /* 6fe2 */
{
    add_wave_enemy(g, sprite_w[g->a], sprite_h[g->a], dx, dy, count);
    g->targets = (int16_t)count;
    g->can_run_out = g->level == 13;
    g->hit = (uint16_t)hit;
}

/* turns a quarter of the targets into something not to shoot at */
static void plant_decoys(Game *g, int sprite, int count)
{
    for (int n = 0; n < count; n++) {
        int i = rnd_range(g, g->targets);
        while (g->obj[i].sprite != g->a) if (++i >= MAX_OBJECTS) i = 0;
        g->obj[i].sprite = (uint8_t)sprite;
        g->obj[i].extra = 0;
        if (g->level == 2) { g->obj[i].dy = -4; g->obj[i].score = -400; }
        else { g->obj[i].h = sprite_h[sprite]; g->obj[i].score = -500; }
    }
    g->targets = (int16_t)(g->targets - count);
}

void game_next_level(Game *g)                            /* 7148 */
{
    const Rect fld = g->field;
    const int W = fld.right, H = fld.bottom, T = fld.top;

    g->targets = 0; g->flying = 0; g->falling = 0; g->escaped = 0;
    g->level_begun = 1; g->can_run_out = 1;
    g->level++;
    g->a = g->b = g->c = g->d = g->e = g->f = g->dead = g->dead2 = g->arrow2 = g->arrow3 = SPR_NONE;
    g->hit = 0;
    g->mark_count = 0;
    g->archer_sprite = SPR_ARCHER1;
    g->loaded = 1; g->drawn = 0; g->over = 0; g->between = 0;

    switch (g->level) {
    case 1: case 2: {                                    /* balloons; yellow ones cost points */
        g->a = SPR_BALLOON; g->dead = SPR_POPPED;
        if (g->level == 2) { g->b = SPR_BALLOONY; g->dead2 = SPR_POPPEDY; }
        int w = sprite_w[g->a], h = sprite_h[g->a];
        for (int x = W - 2 * w; W / 3 < x && g->objects < 15; x -= w, g->targets++) {
            int y = g->level == 1 ? H : rnd_range(g, h * 3) + H;
            add(g, x, y, g->a, 0, -3, rect(0, T, W, y), AT_WRAP, 100, 0);
        }
        if (g->level == 2) plant_decoys(g, g->b, g->targets / 4);
        g->hit = HIT_BALLOON;
        break; }
    case 3: case 12: {                                   /* butterflies in bubbles; fairies and watchers */
        if (g->level == 3) { g->a = SPR_BBUBBLE; g->e = SPR_BUTTER1; g->dead = SPR_BURST; }
        else { g->a = SPR_FAIRY1; g->b = SPR_TBOLT; g->c = SPR_WATCHER1; g->d = SPR_WATCHER2; g->e = SPR_FAIRY2; g->dead = SPR_BURST; }
        int w = sprite_w[g->a], h = sprite_h[g->a];
        for (int x = W - 2 * w; W / 3 < x && g->objects < 15; x -= w, g->targets++) {
            int dy = rnd(g) / 0x3fff == 0 ? -3 : g->level == 3 ? 3 : 4;
            int y = rnd_range(g, H - T - h) + T;
            add(g, x, y, g->a, 0, dy, rect(0, T, W, H - h), AT_BOUNCE, 100, 0);
        }
        if (g->level == 12) plant_decoys(g, g->c, g->targets / 4);
        g->hit = HIT_BUBBLE;
        break; }
    case 4:
        g->a = SPR_SLIME1; g->dead = SPR_SLIME2;
        start_wave(g, -5, 0, 30, HIT_FLYER);
        break;
    case 5: case 10: case 16: case 21: {                 /* bull's-eye; level 21 through a magic ring */
        g->a = SPR_TARGET;
        if (g->level == 21) { g->arrow2 = SPR_GARROW; g->b = SPR_RING; }
        int w = sprite_w[g->a], h = sprite_h[g->a];
        int dy = rnd(g) / 0x3fff == 0 ? -3 : 3;
        int y = rnd_range(g, H - T - h) + T;
        add(g, W - 2 * w, y, g->a, 0, dy, rect(0, T, W, H - h), AT_BOUNCE, 100, 0);
        if (g->level == 21) add(g, W / 2, H / 2, g->b, 0, -dy, rect(0, T, W, H - h), AT_BOUNCE, 100, 0);
        g->targets = 1;
        g->hit = HIT_BULLSEYE;
        break; }
    case 6:
        g->a = SPR_FBALL1; g->b = SPR_FBALL2; g->dead = SPR_FBALL3;
        start_wave(g, -8, 0, 60, HIT_FLYER);
        break;
    case 7: {                                            /* vultures after a dove */
        g->a = SPR_VULTURE1; g->b = SPR_VULTURE2; g->e = SPR_DOVE1; g->f = SPR_DOVE2; g->dead = SPR_VULTURE3;
        int w = sprite_w[g->a], h = sprite_h[g->a], x = W;
        add(g, W, H - H / 3, g->e, -5, -3, fld, AT_ESCAPE, -5000, 0);
        for (int i = 0; i < 15; i++) {
            int y = T + 0x46 + rnd_range(g, H - T - 0x8c - h);
            x += 2 * w;
            int sprite = rnd(g) / 0x3fff == 0 ? g->b : g->a;
            add(g, x, y, sprite, -5, 0, rect(0, y, x, H), AT_ESCAPE, 200, 0);
        }
        g->targets = 16;
        g->can_run_out = 0;
        g->hit = HIT_VULTURE;
        break; }
    case 8:
        g->a = SPR_WHIRL1; g->b = SPR_WHIRL2; g->dead = SPR_WHIRL3;
        start_wave(g, -10, 0, 80, HIT_FLYER);
        break;
    case 9: {                                            /* apple trees; the saved dove brings fire */
        g->a = SPR_APPLE; g->b = SPR_TREE1; g->c = SPR_TREE2; g->d = SPR_FLAME; g->dead = SPR_TREE3; g->arrow2 = SPR_FARROW;
        if (g->dove) add(g, W / 2, H / 2, g->d, 0, -3, fld, AT_WRAP, 0, 0);
        int w = sprite_w[g->b], h = sprite_h[g->b], sprite = 0;
        for (int y = T + 0x32; y < H - h; y += h + 10, g->targets++) {
            sprite = sprite == g->b ? g->c : g->b;
            add(g, W - w, y, sprite, 0, 0, rect(0, T, W, y + 4), AT_TARGET_GONE, 1000, 0);
        }
        g->hit = HIT_TREE;
        break; }
    case 11:
        g->a = SPR_FLASHM1; g->b = SPR_FLASHM2; g->dead = SPR_FLASHM3;
        start_wave(g, -7, 0, 100, HIT_WATCHER);
        break;
    case 13:
        g->a = SPR_MADMAN1; g->b = SPR_MADMAN2; g->c = SPR_AXE;
        start_wave(g, -5, 0, 20, HIT_MADMAN);
        break;
    case 14: {                                           /* over the catapult, off the pot, onto the rat */
        g->a = SPR_POT; g->e = SPR_CATAPULT1; g->f = SPR_CATAPULT2; g->d = SPR_RAT; g->b = SPR_ROCK;
        g->c = SPR_ARROWBK; g->arrow2 = SPR_ARROWUP; g->arrow3 = SPR_ARROWDN;
        int w = sprite_w[SPR_CATAPULT1], h = sprite_h[SPR_CATAPULT1];
        int x = W - 2 * w, y = T + g->panel, floor = H - g->panel - h * 3 / 2;
        add(g, x, y, g->a, -1, 0, rect(W - 3 * w, y, x, H), AT_BOUNCE, 1000, 0);
        add(g, x, floor, g->e, 0, 0, fld, AT_REMOVE, 1000, 0);
        add(g, W - 0x46, floor + 0x37, g->d, 0, 0, fld, AT_REMOVE, 4000, 0);
        g->targets = 1;
        g->hit = HIT_POT;
        break; }
    case 15: {
        g->a = SPR_DBREATH; g->b = SPR_DRAGON1; g->c = SPR_DRAGON2; g->d = SPR_ARROWBK;
        int dy = rnd(g) / 0x3fff == 0 ? -2 : 2, top = T + g->panel;
        /* the 3 is never used: hit points the author gave up on? */
        add(g, W - 0x82, top + 200, g->b, -4, dy, rect(0, top, W - 0x82, H - g->panel - 0x4b), AT_BOUNCE, 5000, 3);
        g->targets = 1;
        g->hit = HIT_DRAGON;
        break; }
    case 17:
        g->a = SPR_BAT1; g->b = SPR_BAT2; g->dead = SPR_BAT3;
        start_wave(g, -5, -2, 75, HIT_BAT);
        break;
    case 18: {
        g->a = SPR_DEMON; g->b = SPR_EYEBOLT; g->e = SPR_EYE1; g->f = SPR_EYE2; g->dead = SPR_EYE3;
        int y = rnd_range(g, H - T - sprite_h[g->a]);
        add(g, W - sprite_w[g->a], y, g->a, -1, 3, rect(0, y, W, y + 100), AT_HOVER, 5000, 0);
        g->targets = 1;
        g->eye_open = 0;
        g->hit = HIT_DEMON;
        break; }
    case 19: {
        g->a = SPR_HARPY1; g->b = SPR_HARPY2; g->c = SPR_HARROW; g->dead = SPR_HARPY3;
        int w = sprite_w[g->a], h = sprite_h[g->a];
        for (int x = W - 2 * w; W / 3 < x && g->objects * 2 < 15; x -= w, g->targets++) {
            int y = rnd_range(g, H - T - h) + T;
            add(g, x, y, g->a, 0, 4, rect(0, y, W, y + 100), AT_HOVER, 100, 0);
        }
        g->hit = HIT_HARPY;
        break; }
    case 20: {
        g->e = SPR_GUARD1; g->f = SPR_GUARD2; g->d = SPR_SHIELD; g->c = SPR_ARROWBK; g->b = SPR_TRIDENT; g->dead = SPR_GUARD3;
        int w = sprite_w[g->e], h = sprite_h[g->e];
        int left = W - w * 3 / 2, right = W + w * 3 / 2;
        for (int y = T + 0x32; y < H - h; y += h, g->targets++)
            add(g, rnd_range(g, right - left - 10) + left, y, g->e, -5, 0, rect(left, T, right, H), AT_GUARD, 1000, 0);
        g->hit = HIT_GUARD;
        break; }
    case 22:
        g->a = SPR_BARCHER1; g->b = SPR_BARCHER2; g->c = SPR_BARCHER3; g->d = SPR_ARROWBK; g->dead = SPR_BDEAD;
        g->boss = (int16_t)add(g, W - sprite_w[g->a], H / 2, g->a, 0, 0, rect(0, T - 100, W, H + 100), AT_REMOVE, 15000, 0);
        g->targets = 1;
        g->arrows += 9;                                  /* ten in all */
        g->hit = HIT_BLACK_ARCHER;
        break;
    default:
        g->died = 0;
        game_over(g, TEXT_THE_END);
        emit(g, EV_MUSIC, 50);
        return;
    }
    g->arrows = (int16_t)(g->arrows + g->targets);
    g->escape_limit = g->targets / 10;
    level_timers(g);
}

static void level_complete(Game *g)                      /* 6b1e: also shows the first scroll */
{
    kill_timers(g);
    drop_all(g);
    g->between = 1;
    g->bonus_given = g->level_begun && g->escape_limit >= g->escaped;
    if (g->bonus_given) {
        if (g->feathers < 5) g->feathers++;
        /* original bug, kept: 16-bit sum, so a huge bonus turns negative */
        g->bonus = (int16_t)(uint16_t)((uint32_t)g->arrows * 10u * (uint32_t)g->level);
        if (g->fixes && g->arrows * 10 * g->level > 32767) g->bonus = 32767;
        g->score += g->bonus;
    }
    g->text = (int16_t)(g->level + 1);
    emit(g, EV_MUSIC, g->text);
    emit(g, EV_TEXT, g->text);
}

static void game_over(Game *g, int text)                 /* 6908 */
{
    kill_timers(g);
    drop_all(g);
    g->over = 1;
    if (g->score > g->high_score) {
        g->high_score = g->score;
        emit(g, EV_HIGH_SCORE, 0);
    }
    g->text = (int16_t)text;
    emit(g, EV_TEXT, text);
    if (g->died) {
        g->a = SPR_ANGEL;
        add(g, 0, g->field.bottom / 2, g->a, 0, 0, g->field, AT_REMOVE, 0, 0);
    }
    emit(g, EV_MUSIC, 60);
}

/* ---- commands ------------------------------------------------------------------------------- */

void game_init(Game *g, int screen_w, int screen_h, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->panel = 46;                                       /* two lines of 16 pixels and the frame */
    g->field = rect(0, -46, screen_w, screen_h - 39);    /* less the title bar and the menu */
    g->archer_max_y = (int16_t)(g->field.bottom - 0x8c);
    g->archer_sprite = SPR_ARCHER4;
    g->feathers = 2;
    g->loaded = 1;
    g->sensitivity = 5;
    g->over = 1;                                         /* no game yet */
    g->seed = seed;
}

void game_resume(Game *g)
{
    g->paused = 0; g->level_begun = 0;
    level_complete(g);
}

void game_new(Game *g)
{
    g->score = 0; g->level = 0; g->arrows = 0; g->dove = 1; g->feathers = 2;
    game_resume(g);
}

void game_mouse_down(Game *g)
{
    if (g->paused) return;
    g->released = 0;
    g->cursor_x = 15; g->cursor_y = (int16_t)(g->archer_y + 0x46);
    set_timer(g, 3, 50);
    if (!g->loaded || g->arrows == 0) return;
    g->archer_sprite = SPR_ARCHER2;
    set_timer(g, 2, 200);
}

void game_mouse_up(Game *g)
{
    if (g->paused) return;
    g->released = 1;
    kill_timer(g, 3);
    if (!g->drawn) return;
    g->archer_sprite = SPR_ARCHER4;
    if (add(g, ARCHER_LINE, g->archer_y + 0x3a, SPR_ARROW, 9, 0, g->field, AT_ARROW_GONE, 0, 0) != -1) {
        g->arrows--;
        g->flying++;
    }
    g->drawn = 0;
}

void game_reload(Game *g)
{
    if (g->drawn || g->arrows == 0 || g->loaded || g->paused) return;
    g->archer_sprite = SPR_ARCHER1;
    g->loaded = 1;
}

void game_walk(Game *g, int direction)
{
    if (direction > 0) { if (g->archer_max_y >= g->archer_y) g->archer_y += 9; }
    else if (g->archer_y > g->field.top + 9) g->archer_y -= 9;
}

void game_pause(Game *g)
{
    if (!g->paused) kill_timers(g);
    else level_timers(g);
    g->paused = !g->paused;
}

void game_stop(Game *g)
{
    kill_timers(g);
    g->died = 0;
    game_over(g, TEXT_THE_END);
}
