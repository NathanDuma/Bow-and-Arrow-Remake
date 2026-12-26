/* Plays a test script on the remake and prints the same trace as oracle.py. */
#include "../src/core/game.h"
#include <stdio.h>
#include <string.h>

static void print_state(Game *g)
{
    static const char kinds[] = "msnt";
    printf("L%d S%u A%d F%d D%d Y%d B%d T%d H%d I%d O%d%d%d R%u ", g->level, (unsigned)g->score, g->arrows, g->feathers, g->dove,
           g->archer_y, g->archer_sprite, g->targets, g->falling, g->flying, g->over, g->between, g->paused, (unsigned)g->seed);
    for (int i = 0; i < g->event_count; i++)
        if (g->events[i].kind < 4) printf("[%c%d]", kinds[g->events[i].kind], g->events[i].value);
    g->event_count = 0;
    printf(" ");
    for (int i = 0, first = 1; i < MAX_OBJECTS; i++) {
        Object *o = &g->obj[i];
        if (!o->sprite) continue;
        printf("%s%d:%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%x,%d,%d", first ? "" : " ", i, o->x, o->y, o->dx, o->dy, o->sprite, o->w, o->h,
               o->bounds.left, o->bounds.top, o->bounds.right, o->bounds.bottom, o->handler, o->score, o->extra);
        first = 0;
    }
    printf("\n");
}

int main(int argc, char **argv)
{
    static Game g;
    char line[200], cmd[32], key[32];
    int a, b, c, d;
    uint32_t step_us = 0;
    FILE *f = argc > 1 ? fopen(argv[1], "r") : NULL;
    if (!f) { fprintf(stderr, "usage: replay SCRIPT\n"); return 1; }
    while (fgets(line, sizeof line, f)) {
        a = b = c = d = 0; key[0] = 0;
        if (sscanf(line, "%31s", cmd) != 1 || cmd[0] == '#') continue;
        sscanf(line, "%*s %d %d %d %d", &a, &b, &c, &d);
        if (!strcmp(cmd, "init")) { game_init(&g, a, b, (uint32_t)c); step_us = (uint32_t)d; game_new(&g); }
        else if (!strcmp(cmd, "level")) { g.level = (int16_t)(a - 1); g.arrows = (int16_t)b; g.feathers = (int16_t)c; g.dove = (int16_t)d; }
        else if (!strcmp(cmd, "start")) { if (g.between) game_next_level(&g); }
        else if (!strcmp(cmd, "move")) { g.cursor_x = (int16_t)a; g.cursor_y = (int16_t)b; }
        else if (!strcmp(cmd, "put")) { if (g.obj[a].sprite) { g.obj[a].x = (int16_t)b; g.obj[a].y = (int16_t)c; } }
        else if (!strcmp(cmd, "ld")) game_mouse_down(&g);
        else if (!strcmp(cmd, "lu")) game_mouse_up(&g);
        else if (!strcmp(cmd, "rd")) game_reload(&g);
        else if (!strcmp(cmd, "key")) {
            sscanf(line, "%*s %31s", key);
            if (!strcmp(key, "new")) game_new(&g);
            else if (!strcmp(key, "pause")) game_pause(&g);
            else game_stop(&g);
        } else if (!strcmp(cmd, "step")) {
            while (a--) { game_step(&g, step_us); print_state(&g); }
            continue;
        }
        print_state(&g);
    }
    return 0;
}
