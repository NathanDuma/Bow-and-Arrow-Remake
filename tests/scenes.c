/* Scenes drawn by both builds, from the same input: the PC draws them with soft_gfx.c, the Nintendo 64
 * code (run by tests/n64_check.py) as display lists. scene(n, k): plays scene n on to its picture k. */
#include "../src/app/app.h"
#include <string.h>
enum { PICTURES = 8, WIDTH = 608, HEIGHT = 448 };             /* PICTURE_W and _H of src/n64/draw.h */
App scene_app;
static uint8_t saved[SAVE_BYTES];
void platform_save(const uint8_t *d, int n) { memcpy(saved, d, (size_t)n); }
void platform_sound(int k, int n) { (void)k; (void)n; }
static void run(uint32_t held, uint32_t pressed, int frames)
{
    Input in;
    memset(&in, 0, sizeof in);
    while (frames-- > 0) { in.held = held; in.pressed = pressed; pressed = 0; app_frame(&scene_app, &in, 16667); }
}
static const uint32_t menu_keys[4][PICTURES] = {
    { 0, 0, IN_SHOOT, IN_DOWN, IN_SHOOT, IN_RELOAD, IN_DOWN, IN_SHOOT },
    { IN_SHOOT, IN_UP, IN_SHOOT, IN_SHOOT, IN_DOWN, IN_SHOOT, IN_DOWN, IN_SHOOT },
    { IN_SHOOT, IN_SHOOT, IN_PAUSE, IN_DOWN, IN_SHOOT, IN_SHOOT, IN_DOWN, IN_SHOOT },
    { IN_SHOOT, IN_SHOOT, IN_SHOOT, IN_PAUSE, IN_UP, IN_SHOOT, 0, 0 } };
void scene(int n, int k)
{
    App *a = &scene_app;
    if (k == 0) app_init(a, WIDTH, HEIGHT + FRAME_LINES, NULL, 77u + (uint32_t)n, 0);
    if (n < 4) { run(0, menu_keys[n][k], 80); return; }
    if (k == 0) {
        a->menu = MENU_NONE; a->state = APP_GAME;
        a->g.level = (int16_t)(n - 4); a->g.arrows = 60; a->g.feathers = 9; a->g.dove = 1; a->g.score = 1000 * n;
        a->fast = n & 1; a->easy = n >> 1 & 1; a->classic = n % 3 == 0;
        game_resume(&a->g);
        run(0, 0, 30); run(0, IN_SHOOT, 1);
    }
    for (int i = 0; i < 3; i++) {
        run(IN_SHOOT | ((k + i) % 4 == 3 ? IN_UP : IN_DOWN), IN_SHOOT, 17 + 3 * i);
        run(0, 0, 7); run(0, IN_RELOAD, 2);
    }
}
#ifdef __mips__
#include "../src/n64/draw.h"
_Static_assert(WIDTH == PICTURE_W && HEIGHT == PICTURE_H, "the N64's picture has another size");
Gfx test_list[LIST_LENGTH];
LogoMatrices test_matrices;
int test_scene(int n, int k)
{
    scene(n, k);
    draw_begin(test_list, (u16 *)0x80600000);
    app_draw(&scene_app);
    return (int)(draw_end() - test_list);
}
int test_logo(int frame) { draw_logo(test_list, &test_matrices, (u16 *)0x80600000, (u16 *)0x80500000, frame); return (int)(draw_end() - test_list); }
void __osPanic(void) { for (;;) {} }
#else
#include "../src/win/soft_gfx.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)          /* scenes OUTPUT FIRST LAST */
{
    if (argc < 4) return 1;
    picture_w = WIDTH; picture_h = HEIGHT;
    FILE *f = fopen(argv[1], "wb");
    for (int n = atoi(argv[2]); n <= atoi(argv[3]); n++)
        for (int k = 0; k < PICTURES; k++) {
            scene(n, k); app_draw(&scene_app);
            for (int y = 0; y < HEIGHT; y++) fwrite(picture[y], 4, WIDTH, f);
        }
    fclose(f);
    return 0;
}
#endif
