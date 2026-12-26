/* app.c - see app.h */
#include "app.h"
#include "assets.h"
#include <string.h>

enum { STEP_ORIGINAL = 54925, STEP_FAST = 25000 };   /* Windows 3.1's timer tick, and what the game asks for */
enum { LINE = 20, OPTIONS_AT = 108, OPTIONS_MARK = 0xBB };          /* was 0xBA before easy became the default */

/* ---- small text helpers (the N64 build has no printf) ---- */

typedef struct { char s[80]; int n; } Line;
static void put(Line *l, const char *t) { while (*t && l->n < 79) l->s[l->n++] = *t++; l->s[l->n] = 0; }
static void put_number(Line *l, int32_t v)
{
    char d[12]; int n = 0;
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    if (v < 0) put(l, "-");
    do d[n++] = (char)('0' + u % 10); while (u /= 10);
    while (n) { char c[2] = { d[--n], 0 }; put(l, c); }
}
static int text_width(int font, const char *t, int n)
{
    int w = 0;
    while (n-- > 0) w += fonts[font].advance[glyph_index(*t++)];
    return w;
}
static void print(int font, int x, int y, const char *t, int colour) { gfx_text(font, x, y, t, (int)strlen(t), colour, 1); }
static void print_centred(int font, int x0, int x1, int y, const char *t, int colour)
{
    print(font, x0 + (x1 - x0 - text_width(font, t, (int)strlen(t))) / 2, y, t, colour);
}

/* ---- saved games: the original's file, so a B&ARROW.INI can be used as it is ---- */

static const uint16_t level_codes[24] = {            /* DS:0744 */
    12567, 27241, 23867, 15376, 10266, 19183, 26985, 12313, 31234, 14999, 31823, 21592,
    22485, 12113, 11221, 11999, 17832, 16652, 11323, 11245, 11879, 10567, 12345, 23123 };

static int get16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static int32_t get32(const uint8_t *p) { return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static void set16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void set32(uint8_t *p, int32_t v) { set16(p, v); set16(p + 2, (int)((uint32_t)v >> 16)); }

static int slot_used(const App *a, int slot)
{
    const uint8_t *r = a->save + 12 + slot * 12;
    int level = get16(r + 2);
    return level >= 0 && level < 23 && (uint16_t)get16(r + 8) == level_codes[level];
}

static void write_options(App *a)
{
    set16(a->save, !a->sound);
    set32(a->save + 4, a->g.high_score);
    uint8_t *o = a->save + OPTIONS_AT;               /* a part of the file the original never uses */
    o[0] = OPTIONS_MARK;
    o[1] = (uint8_t)(a->fast | a->easy << 1 | a->smooth << 2 | a->g.fixes << 3 | a->classic << 4);
    platform_save(a->save, SAVE_BYTES);
}

static void save_game(App *a, int slot)
{
    uint8_t *r = a->save + 12 + slot * 12;
    set16(r, a->g.arrows);
    set16(r + 2, a->g.level);
    set32(r + 4, a->g.score);
    set16(r + 8, level_codes[a->g.level]);
    set16(r + 10, a->g.feathers << 4 | (a->g.dove != 0) | 0x8000);
    platform_save(a->save, SAVE_BYTES);
}

static void load_game(App *a, int slot)
{
    const uint8_t *r = a->save + 12 + slot * 12;
    int flags = get16(r + 10);
    a->g.arrows = (int16_t)get16(r);
    a->g.level = (int16_t)get16(r + 2);
    a->g.score = get32(r + 4);
    a->g.dove = flags & 1;
    a->g.feathers = (int16_t)(flags & 0x8000 ? (flags & 0xf0) >> 4 : 2);
    game_resume(&a->g);
}

/* ---- menus ---- */

typedef struct { Line text; int off; } Item;

static int menu_items(const App *a, Item *it)
{
    int n = 0;
#define ITEM(t) (memset(&it[n], 0, sizeof it[n]), put(&it[n].text, t), n++)
#define SETTING(t, v) (ITEM(t), put(&it[n - 1].text, v))
    switch (a->menu) {
    case MENU_MAIN:
        ITEM("New game"); ITEM("Load game"); ITEM("Quick help"); ITEM("Options");
        if (a->pc) ITEM("Quit");
        break;
    case MENU_LOAD: case MENU_SAVE:
        for (int i = 0; i < SAVES; i++) {
            const uint8_t *r = a->save + 12 + i * 12;
            ITEM("");
            put_number(&it[i].text, i + 1);
            if (slot_used(a, i)) {
                put(&it[i].text, ". Level "); put_number(&it[i].text, get16(r + 2) + 1);
                put(&it[i].text, " ("); put_number(&it[i].text, get32(r + 4)); put(&it[i].text, ")");
            } else {
                put(&it[i].text, ". Empty");
                it[i].off = a->menu == MENU_LOAD;
            }
        }
        ITEM("Back");
        break;
    case MENU_OPTIONS:
        SETTING("Speed: ", a->fast ? "Fast (40 steps a second)" : "Original (Windows 3.1)");
        SETTING("Movement: ", a->smooth ? "Smooth" : "In steps, as the original");
        SETTING("Controls: ", a->easy ? "Easy (walk freely)" : "Original (walk while drawing)");
        SETTING("Sound: ", a->sound ? "On" : "Off");
        SETTING("Bugs that get you stuck: ", a->g.fixes ? "Fixed" : "As the original");
        SETTING("Look: ", a->classic ? "Windows 3.1" : "New");
        ITEM("Clear high score"); ITEM("Back");
        break;
    case MENU_PAUSE: ITEM("Continue"); ITEM("Options"); ITEM("Stop game"); break;
    case MENU_SCROLL: ITEM("Continue"); ITEM("Save game"); ITEM("Options"); ITEM("Stop game"); break;
    }
    return n;
}

static void open_menu(App *a, int menu)
{
    a->menu = menu; a->choice = 0;
}

static void go_title(App *a)
{
    a->state = APP_TITLE; a->title_page = 0; a->title_time = 0;
    open_menu(a, MENU_NONE);
    platform_sound(EV_MUSIC, 50);
}

static void menu_back(App *a)
{
    switch (a->menu) {
    case MENU_MAIN: open_menu(a, MENU_NONE); break;
    case MENU_LOAD: open_menu(a, MENU_MAIN); a->choice = 1; break;
    case MENU_SAVE: open_menu(a, MENU_SCROLL); a->choice = 1; break;
    case MENU_OPTIONS:
        write_options(a);
        open_menu(a, a->menu_from);
        a->choice = a->menu == MENU_MAIN ? 3 : a->menu == MENU_PAUSE ? 1 : 2;
        break;
    case MENU_PAUSE: open_menu(a, MENU_NONE); game_pause(&a->g); break;
    case MENU_SCROLL: open_menu(a, MENU_NONE); break;
    }
}

static void menu_choose(App *a)
{
    Item it[8];
    int n = menu_items(a, it), c = a->choice;
    if (it[c].off) return;
    switch (a->menu) {
    case MENU_MAIN:
        if (c == 0) { open_menu(a, MENU_NONE); a->state = APP_GAME; game_new(&a->g); }
        else if (c == 1) open_menu(a, MENU_LOAD);
        else if (c == 2) { open_menu(a, MENU_NONE); a->state = APP_HELP; }
        else if (c == 3) { a->menu_from = a->menu; open_menu(a, MENU_OPTIONS); }
        else a->quit = 1;
        break;
    case MENU_LOAD:
        if (c == n - 1) { menu_back(a); break; }
        open_menu(a, MENU_NONE); a->state = APP_GAME; load_game(a, c);
        break;
    case MENU_SAVE:
        if (c < n - 1) save_game(a, c);
        menu_back(a);
        break;
    case MENU_OPTIONS:
        if (c == 0) a->fast = !a->fast;
        else if (c == 1) a->smooth = !a->smooth;
        else if (c == 2) a->easy = !a->easy;
        else if (c == 3) { a->sound = !a->sound; if (!a->sound) platform_sound(-1, 0); else platform_sound(EV_SOUND, 10); }
        else if (c == 4) a->g.fixes = !a->g.fixes;
        else if (c == 5) a->classic = !a->classic;
        else if (c == 6) a->g.high_score = 0;
        else menu_back(a);
        break;
    case MENU_PAUSE: case MENU_SCROLL:
        if (c == 0) menu_back(a);
        else if (c == 1 && a->menu == MENU_SCROLL) open_menu(a, MENU_SAVE);
        else if (c == n - 2) { a->menu_from = a->menu; open_menu(a, MENU_OPTIONS); }
        else { open_menu(a, MENU_NONE); a->g.paused = 0; a->over_time = 0; game_stop(&a->g); }
        break;
    }
}

static void menu_box(const App *a, const Item *it, int n, int *x, int *y, int *w, int *h)
{
    *w = 180;
    for (int i = 0; i < n; i++) {
        int tw = text_width(FONT_SYSTEM, it[i].text.s, it[i].text.n) + 48;
        if (tw > *w) *w = tw;
    }
    *h = n * LINE + 20;
    *x = (a->w - *w) / 2; *y = (a->h - 46 - *h) / 2 + 46;
}

static void menu_frame(App *a, const Input *in)
{
    Item it[8];
    int n = menu_items(a, it), x, y, w, h;
    menu_box(a, it, n, &x, &y, &w, &h);
    if (in->pressed & IN_UP) a->choice = (a->choice + n - 1) % n;
    if (in->pressed & IN_DOWN) a->choice = (a->choice + 1) % n;
    int row = (in->mouse_y - y - 10) / LINE;
    int inside = a->pc && in->mouse_x >= x && in->mouse_x < x + w && in->mouse_y >= y + 10 && row < n;
    if (inside && in->mouse_moved) a->choice = row;
    if (in->pressed & IN_SHOOT) menu_choose(a);
    else if (in->mouse_left_pressed && inside) { a->choice = row; menu_choose(a); }
    else if (in->pressed & (IN_RELOAD | IN_PAUSE) || in->mouse_right_pressed) menu_back(a);
}

/* ---- running ---- */

void app_init(App *a, int screen_w, int screen_h, const uint8_t *save, uint32_t seed, int pc)
{
    memset(a, 0, sizeof *a);
    a->w = screen_w; a->h = screen_h - FRAME_LINES;
    a->pc = pc;
    game_init(&a->g, screen_w, screen_h, seed);
    a->sound = 1; a->smooth = 1; a->g.fixes = 1; a->easy = 1;
    if (save) {
        memcpy(a->save, save, SAVE_BYTES);
        a->sound = get16(a->save) == 0;
        a->g.high_score = get32(a->save + 4);
        const uint8_t *o = a->save + OPTIONS_AT;
        if (o[0] == OPTIONS_MARK) {
            a->fast = o[1] & 1; a->easy = o[1] >> 1 & 1; a->smooth = o[1] >> 2 & 1; a->g.fixes = o[1] >> 3 & 1; a->classic = o[1] >> 4 & 1;
        }
    }
    go_title(a);
}

static void take_events(App *a)
{
    for (int i = 0; i < a->g.event_count; i++) {
        Event e = a->g.events[i];
        if (e.kind == EV_HIGH_SCORE) write_options(a);
        else if (e.kind != EV_TEXT && a->sound) platform_sound(e.kind, e.value);
    }
    a->g.event_count = 0;
}

static void remember(App *a)
{
    for (int i = 0; i < MAX_OBJECTS; i++) {
        a->before[i].x = a->g.obj[i].x; a->before[i].y = a->g.obj[i].y;
        a->before[i].serial = a->g.obj[i].serial;
    }
    a->archer_before = a->g.archer_y;
}

static void play_frame(App *a, const Input *in, uint32_t us)
{
    Game *g = &a->g;
    int hold = (in->held & IN_SHOOT) || in->mouse_left;
    if (hold && !a->holding && (in->pressed & IN_SHOOT || in->mouse_left_pressed)) {
        if (a->easy) game_reload(g);
        game_mouse_down(g);
        a->holding = 1;
    } else if (!hold && a->holding) {
        a->holding = 0; a->idle = 0;
        game_mouse_up(g);
    }
    if (in->pressed & IN_RELOAD || in->mouse_right_pressed) game_reload(g);

    int dir = in->held & IN_UP ? -1 : in->held & IN_DOWN ? 1 : 0;
    if (a->holding) {
        if (in->mouse_left) {
            int c = g->cursor_y + in->mouse_dy;
            g->cursor_y = (int16_t)(c < g->field.top ? g->field.top : c > g->field.bottom ? g->field.bottom : c);
        } else {
            g->cursor_y = (int16_t)(g->archer_y + 0x46 + dir * 60);
        }
    } else if (a->easy) {
        a->idle += us;
        if (a->idle > 250000) game_reload(g);
    }

    uint32_t step = a->fast ? STEP_FAST : STEP_ORIGINAL;
    a->clock += us;
    while (a->clock >= step && !g->over && !g->between) {
        a->clock -= step;
        remember(a);
        if (a->easy && !a->holding && dir) {
            a->walk_time += step;
            if (a->walk_time >= 50000) { a->walk_time -= 50000; game_walk(g, dir); }
        }
        game_step(g, step);
    }
    if (g->hurt != a->last_hurt) { a->last_hurt = g->hurt; a->hurt_time = 200000; }
    else a->hurt_time = a->hurt_time > us ? a->hurt_time - us : 0;
    if (g->over || g->between) { a->holding = 0; a->over_time = 0; a->hurt_time = 0; }
}

void app_frame(App *a, const Input *in, uint32_t us)
{
    Game *g = &a->g;
    int yes = in->pressed & (IN_SHOOT | IN_PAUSE) || in->mouse_left_pressed;
    if (us > 100000) us = 100000;
    if (a->menu != MENU_NONE) {
        menu_frame(a, in);
    } else if (a->state == APP_TITLE) {
        a->title_time += us;
        if (a->title_time >= 4000000) { a->title_time = 0; a->title_page = !a->title_page; }
        if (yes) open_menu(a, MENU_MAIN);
    } else if (a->state == APP_HELP) {
        if (yes || in->pressed & IN_RELOAD || in->mouse_right_pressed) { a->state = APP_TITLE; open_menu(a, MENU_MAIN); }
    } else if (g->between) {
        a->over_time += us;
        if (in->pressed & (IN_PAUSE | IN_RELOAD) || in->mouse_right_pressed) open_menu(a, MENU_SCROLL);
        else if (yes && a->over_time > 300000) {
            game_next_level(g);
            a->clock = 0; a->holding = 0; a->over_time = 0;
            remember(a);
        }
    } else if (g->over) {
        a->over_time += us;
        if (yes && a->over_time > 1000000) go_title(a);
    } else if (in->pressed & IN_PAUSE) {
        if (a->holding) { a->holding = 0; game_mouse_up(g); }
        game_pause(g);
        platform_sound(-1, 0);
        open_menu(a, MENU_PAUSE);
    } else {
        play_frame(a, in, us);
    }
    take_events(a);
}

/* ---- drawing ---- */

static void draw_scroll(const App *a, const char *text)
{
    int sw = sprite_w[SPR_SCROLL], sh = sprite_h[SPR_SCROLL], font = FONT_SCROLL;
    int x = (a->w - sw) / 2, y = (a->h - 46 - sh) / 2 + 46, width = sw - 100;
    gfx_sprite(SPR_SCROLL, x, y);
    y += 25;
    while (*text) {                                  /* centred, broken between words (GDI DrawText) */
        int n = 0, fits = 0;
        for (;;) {
            char c = text[n];
            if (c == 0 || c == '\n' || c == ' ') {
                if (text_width(font, text, n) <= width || fits == 0) fits = n;
                else break;
                if (c != ' ') break;
            }
            n++;
        }
        int end = fits;
        while (end > 0 && text[end - 1] == ' ') end--;
        gfx_text(font, x + 50 + (width - text_width(font, text, end)) / 2, y, text, end, BLACK, 1);
        y += fonts[font].height;
        text += fits;
        while (*text == ' ') text++;
        if (*text == '\n') text++;
    }
}

static void first_line(Line *l, const char *t)
{
    for (; *t && *t != '\n'; t++) { char c[2] = { *t, 0 }; put(l, c); }
}

/* light letters with a dark edge */
static void print_edged(int x, int y, const char *t, int colour, int scale)
{
    int n = (int)strlen(t);
    gfx_text(FONT_SYSTEM, x + scale, y + scale, t, n, BLACK, scale);
    if (scale == 2) gfx_text(FONT_SYSTEM, x - 1, y - 1, t, n, BLACK, scale);
    gfx_text(FONT_SYSTEM, x, y, t, n, colour, scale);
}
static void print_edged_centred(int middle, int y, const char *t, int colour, int scale)
{
    print_edged(middle - text_width(FONT_SYSTEM, t, (int)strlen(t)) * scale / 2, y, t, colour, scale);
}

/* an icon and how many: right-aligned at x */
static void draw_count(int x, int y, int sprite, int count)
{
    Line l = { "", 0 };
    put(&l, "x"); put_number(&l, count);
    x -= text_width(FONT_SYSTEM, l.s, l.n);
    print_edged(x, y, l.s, count ? CREAM : RED, 1);
    gfx_icon(sprite, x - 6 - sprite_w[sprite] * 2, y + 8 - sprite_h[sprite]);
}

static void draw_bar(const App *a)
{
    const Game *g = &a->g;
    static const uint8_t shade[5] = { SKY, SEA, SEA, DEEP, NIGHT };
    int middle = a->w / 2;
    Line score = { "", 0 }, best = { "", 0 }, big = { "", 0 }, low = { "", 0 };
    for (int i = 0; i < 5; i++) gfx_fill(0, i * 9, a->w, 9, shade[i]);
    gfx_fill(0, g->panel - 4, a->w, 1, BLACK);
    gfx_fill(0, g->panel - 3, a->w, 2, GOLD);
    gfx_fill(0, g->panel - 1, a->w, 1, BRONZE);
    put_number(&score, g->score);
    put(&best, "BEST "); put_number(&best, g->high_score);
    if (a->state == APP_GAME) {
        print_edged(8, 0, best.s, GOLD, 1);
        print_edged(8, 11, score.s, CREAM, 2);
        if (g->paused) put(&big, "PAUSED");
        else if (g->over) put(&big, "GAME OVER");
        else if (g->between && g->bonus_given) { put(&big, "BONUS "); put_number(&big, g->bonus); }
        else if (g->between) put(&big, "READY?");
        else { put(&big, "LEVEL "); put_number(&big, g->level); }
        if (g->between) put(&low, a->pc ? "Click to continue" : "Press A to continue");
        else if (!g->over && texts[g->level]) first_line(&low, texts[g->level]);
        print_edged_centred(middle, 1, big.s, GOLD, 2);
        print_edged_centred(middle, 26, low.s, WHITE, 1);
        draw_count(a->w - 10, 4, SPR_LIFE, g->feathers > 0 ? g->feathers - 1 : 0);
        draw_count(a->w - 10, 23, SPR_TALLY, g->arrows);
    } else {
        print_edged_centred(middle, 6, "BOW AND ARROW", GOLD, 2);
        print_edged(8, 13, best.s, CREAM, 1);
        if (a->menu == MENU_NONE && a->state == APP_TITLE) {
            const char *t = a->pc ? "Click to start" : "Press START";
            print_edged(a->w - 10 - text_width(FONT_SYSTEM, t, (int)strlen(t)), 13, t, WHITE, 1);
        }
    }
}

/* the original's, in the colours of Windows 3.1 */
static void draw_status(const App *a)
{
    const Game *g = &a->g;
    int right = a->w - 2, bottom = g->panel;
    Line score = { "", 0 }, high = { "", 0 }, top = { "", 0 }, low = { "", 0 };
    gfx_fill(0, 0, a->w, bottom, SILVER);
    gfx_fill(4, 4, right - 8, 1, BLACK); gfx_fill(4, 4, 1, bottom - 8, BLACK);
    gfx_fill(4, bottom - 4, right - 8, 1, WHITE); gfx_fill(right - 4, 4, 1, bottom - 7, WHITE);
    put(&score, "Score: "); put_number(&score, g->score);
    put(&high, "High Score: "); put_number(&high, g->high_score);
    print(FONT_SYSTEM, 7, 7, score.s, BLACK);
    print(FONT_SYSTEM, 7, bottom - 23, high.s, BLACK);
    if (a->state == APP_GAME) {
        if (g->paused) put(&top, "Game PAUSED.");
        else if (g->over) put(&top, "Game over.");
        else if (g->between) put(&top, a->pc ? "Click to continue..." : "Press A to continue...");
        else { put(&top, "Level "); put_number(&top, g->level); }
        if (g->between) {
            if (g->bonus_given) { put(&low, "Good Shooting BONUS: "); put_number(&low, g->bonus); put(&low, " points"); }
        } else if (!g->over && texts[g->level]) {
            first_line(&low, texts[g->level]);
        }
    } else if (a->menu == MENU_NONE && a->state == APP_TITLE) {
        put(&top, a->pc ? "Click to start" : "Press START");
    }
    print_centred(FONT_SYSTEM, 0, right, 7, top.s, BLACK);
    print_centred(FONT_SYSTEM, 0, right, bottom - 23, low.s, BLACK);
    if (a->state != APP_GAME) return;
    for (int i = 1; i <= g->arrows && i <= 30; i++) gfx_sprite(SPR_TALLY, right - 7 - i * 5, bottom - 17);
    for (int i = 1; i < g->feathers && i < 11; i++) gfx_sprite(SPR_LIFE, right - 7 - i * 12, 8);
}

static int between_steps(int before, int now, uint32_t clock, uint32_t step)
{
    int d = now - before;
    if (d > 40 || d < -40) return now;               /* jumped, didn't move */
    return before + (int)(d * (int32_t)(clock >> 4)) / (int32_t)(step >> 4);
}

static void draw_field(const App *a)
{
    const Game *g = &a->g;
    uint32_t step = a->fast ? STEP_FAST : STEP_ORIGINAL;
    uint32_t t = a->clock < step ? a->clock : step;
    int y = a->smooth ? between_steps(a->archer_before, g->archer_y, t, step) : g->archer_y;
    gfx_sprite(a->hurt_time ? SPR_ARCHER5 : g->archer_sprite, 0, g->panel + y);
    for (int i = 0; i < MAX_OBJECTS; i++) {
        const Object *o = &g->obj[i];
        if (!o->sprite) continue;
        int ox = o->x, oy = o->y;
        if (a->smooth && a->before[i].serial == o->serial) {
            ox = between_steps(a->before[i].x, ox, t, step);
            oy = between_steps(a->before[i].y, oy, t, step);
        }
        oy += g->panel;
        gfx_sprite(o->sprite, ox, oy);
        if (o->sprite == SPR_TARGET)                 /* the arrows stuck in it */
            for (int m = 0; m < g->mark_count; m++) {
                gfx_fill(ox, oy + g->marks[m] - 2, 7, 4, RED);
                gfx_fill(ox, oy + g->marks[m], o->w - 9, 1, BLACK);
            }
    }
}

static void draw_menu(const App *a)
{
    Item it[8];
    int n = menu_items(a, it), x, y, w, h;
    menu_box(a, it, n, &x, &y, &w, &h);
    if (!a->classic) {
        gfx_fill(x - 4, y - 4, w + 8, h + 8, BLACK);
        gfx_fill(x - 3, y - 3, w + 6, h + 6, GOLD);
        gfx_fill(x - 1, y - 1, w + 2, h + 2, BRONZE);
        gfx_fill(x, y, w, h / 2, SEA);
        gfx_fill(x, y + h / 2, w, h - h / 2, DEEP);
        for (int i = 0; i < n; i++) {
            int ty = y + 10 + i * LINE;
            if (i == a->choice) gfx_fill(x + 8, ty, w - 16, LINE, EMBER);
            print_edged(x + 24, ty + 2, it[i].text.s, it[i].off ? GREY : i == a->choice ? GOLD : CREAM, 1);
        }
        return;
    }
    gfx_fill(x - 1, y - 1, w + 2, h + 2, BLACK);
    gfx_fill(x, y, w, h, SILVER);
    gfx_fill(x, y, w, 1, WHITE); gfx_fill(x, y, 1, h, WHITE);
    gfx_fill(x, y + h - 1, w, 1, GREY); gfx_fill(x + w - 1, y, 1, h, GREY);
    for (int i = 0; i < n; i++) {
        int ty = y + 10 + i * LINE;
        if (i == a->choice) gfx_fill(x + 8, ty, w - 16, LINE, 4);
        print(FONT_SYSTEM, x + 24, ty + 2, it[i].text.s, it[i].off ? GREY : i == a->choice ? WHITE : BLACK);
    }
}

static const char *help_text(const App *a)
{
    if (a->pc) return a->easy
        ? "Quick Help\n\nDRAW BOW\nHold left button or Space\nSHOOT ARROW\nLet go\nWALK ARCHER\nUp and Down keys, or move the mouse while drawing\n\nThe bow loads itself."
        : "Quick Help\nLOAD ARROW\nRight button or Ctrl\nDRAW BOW\nHold left button or Space\nSHOOT ARROW\nLet go\nWALK ARCHER\nMove the mouse, or Up and Down keys, while drawing";
    return a->easy
        ? "Quick Help\n\nDRAW BOW\nHold A\nSHOOT ARROW\nLet go of A\nWALK ARCHER\nStick or pad up and down\n\nThe bow loads itself."
        : "Quick Help\nLOAD ARROW\nB button\nDRAW BOW\nHold A\nSHOOT ARROW\nLet go of A\nWALK ARCHER\nStick or pad up and down while holding A";
}

void app_draw(App *a)
{
    const Game *g = &a->g;
    gfx_fill(0, 0, a->w, a->h, GREEN);
    if (a->state == APP_GAME && !g->over && !g->between) draw_field(a);
    if (a->classic) draw_status(a);
    else draw_bar(a);
    if (a->state == APP_TITLE) draw_scroll(a, texts[a->title_page ? 51 : 50]);
    else if (a->state == APP_HELP) draw_scroll(a, help_text(a));
    else if (g->over || g->between) {
        char t[400];
        const char *s = g->text < 100 && texts[g->text] ? texts[g->text] : "";
        size_t n = strlen(s);
        memcpy(t, s, n + 1);
        if (g->over && g->text > 60) memcpy(t + n, texts[60], strlen(texts[60]) + 1);
        draw_scroll(a, t);
        for (int i = 0; i < MAX_OBJECTS; i++) if (g->obj[i].sprite == SPR_ANGEL) gfx_sprite(SPR_ANGEL, g->obj[i].x, g->obj[i].y);
    }
    if (a->menu != MENU_NONE) draw_menu(a);
}
