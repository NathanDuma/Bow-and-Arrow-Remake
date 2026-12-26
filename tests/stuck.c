/* Plays every level with plenty of arrows and feathers and random shots, and counts the games in which the
 * level can no longer end: nothing left on the field, nothing left to come, no scroll.
 * With the original's rules levels 4 and 7 (and others with waves) do that; with the fixes none may. */
#include "../src/core/game.h"
#include <stdio.h>
#include <string.h>
static unsigned seed; static int rnd(int n) { seed = seed * 1103515245u + 12345u; return (int)(seed >> 16 & 0x7fff) % n; }
static int play(int level, int fixes, unsigned s)      /* 0 finished, 1 stuck, 2 still busy at the end */
{
    static Game g; int quiet = 0;
    seed = s * 7919u + (unsigned)level;
    game_init(&g, s & 1 ? 640 : 544, s & 1 ? 480 : 439, s); g.fixes = (int16_t)fixes;
    g.level = (int16_t)(level - 1); g.arrows = 3000; g.feathers = 3000; g.dove = 1;
    game_resume(&g); game_next_level(&g); g.event_count = 0;
    for (int t = 0; t < 12000; t++) {
        if (t % 6 == 0) { game_reload(&g); game_mouse_down(&g); g.cursor_y = (int16_t)rnd(440); }
        if (t % 6 == 4) game_mouse_up(&g);
        game_step(&g, 54925); g.event_count = 0;
        if (g.between || g.over) return 0;
        int others = 0;
        for (int i = 0; i < MAX_OBJECTS; i++) { int p = g.obj[i].sprite; others += p && p != SPR_ARROW && p != SPR_FARROW; }
        quiet = others ? 0 : quiet + 1;
        if (quiet > 400) return 1;
    }
    return 2;
}
int main(void)
{
    int bad = 0, before = 0;
    printf("stuck games of 40 (original rules / with fixes):");
    for (int l = 1; l <= 22; l++) {
        int n[2] = { 0, 0 }, busy = 0;
        for (int f = 0; f < 2; f++) for (unsigned s = 1; s <= 40; s++) { int r = play(l, f, s); n[f] += r == 1; busy += r == 2; }
        if (n[0] || n[1] || busy) printf(" L%d %d/%d%s", l, n[0], n[1], busy ? " (some unfinished)" : "");
        bad += n[1]; before += n[0];
    }
    printf("\n"); return bad || !before;
}
