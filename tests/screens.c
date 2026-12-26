/* Draws every screen of the game to BMP files, and plays every level for a while through the
 * shared shell with made-up input. Usage: screens OUTPUT_FOLDER */
#include "../src/app/app.h"
#include "../src/app/synth.h"
#include "../src/win/soft_gfx.h"
#include <stdio.h>
#include <string.h>
static uint8_t saved[SAVE_BYTES]; static int saves, sounds;
void platform_save(const uint8_t *d, int n) { memcpy(saved, d, (size_t)n); saves++; }
void platform_sound(int k, int n) { sounds++; if (k == EV_MUSIC) synth_music(n); else if (k == EV_SOUND) synth_sound(n); else if (k == EV_NOISE) synth_noise(n); else synth_stop(); }
static App a;
static const char *dir;
static void shot(const char *name)
{
    char path[600]; snprintf(path, sizeof path, "%s/%s.bmp", dir, name);
    app_draw(&a);
    FILE *f = fopen(path, "wb"); if (!f) return;
    int stride = (picture_w * 3 + 3) & ~3, size = stride * picture_h;
    uint8_t h[54] = { 'B', 'M' }; uint32_t v[] = { 54u + (uint32_t)size, 0, 54, 40, (uint32_t)picture_w, (uint32_t)picture_h, 1 | 24 << 16 };
    memcpy(h + 2, v, sizeof v); fwrite(h, 1, 54, f);
    for (int y = picture_h - 1; y >= 0; y--) {
        uint8_t row[PIC_W * 3 + 4] = { 0 };
        for (int x = 0; x < picture_w; x++) { row[x * 3] = (uint8_t)picture[y][x]; row[x * 3 + 1] = (uint8_t)(picture[y][x] >> 8); row[x * 3 + 2] = (uint8_t)(picture[y][x] >> 16); }
        fwrite(row, 1, (size_t)stride, f);
    }
    fclose(f);
}
static void run(uint32_t held, uint32_t pressed, int frames)
{
    int16_t buf[367];
    Input in = { 0 };
    while (frames-- > 0) { in.held = held; in.pressed = pressed; pressed = 0; app_frame(&a, &in, 16667); app_draw(&a); synth_render(buf, 367); }
}
static void press(uint32_t b) { run(0, b, 1); run(0, 0, 25); }
int main(int argc, char **argv)
{
    char name[40];
    if (argc < 2) return 1;
    dir = argv[1];
    synth_open(22050);
    app_init(&a, 640, 480, NULL, 1234, 0);
    shot("title"); run(0, 0, 250); shot("credits");
    press(IN_SHOOT); shot("menu_main");
    press(IN_DOWN); press(IN_DOWN); press(IN_SHOOT); shot("help"); press(IN_SHOOT);
    press(IN_UP); press(IN_UP); press(IN_UP); press(IN_UP); press(IN_DOWN); press(IN_DOWN); press(IN_DOWN); press(IN_SHOOT); shot("menu_options"); press(IN_RELOAD);
    press(IN_UP); press(IN_UP); press(IN_UP); press(IN_SHOOT); shot("scroll01");
    press(IN_RELOAD); press(IN_DOWN); press(IN_SHOOT); press(IN_DOWN); press(IN_SHOOT); press(IN_UP); shot("menu_scroll"); press(IN_SHOOT);
    if (saves < 1 || a.menu != MENU_NONE || !a.g.between) { printf("saving through the menu failed (%d %d)\n", saves, a.menu); return 1; }
    for (int lv = 1; lv <= 22; lv++) {
        a.menu = MENU_NONE; a.state = APP_GAME; a.g.level = (int16_t)(lv - 1); a.g.arrows = 20; a.g.feathers = 5; a.g.dove = 1; a.easy = lv & 1;
        game_resume(&a.g); run(0, 0, 30);
        snprintf(name, sizeof name, "scroll%02d", lv); shot(name);
        press(IN_SHOOT);
        if (a.g.level != lv || a.g.between) { printf("level %d did not start\n", lv); return 1; }
        for (int i = 0; i < 12; i++) { run(IN_SHOOT | (i % 3 ? IN_DOWN : IN_UP), IN_SHOOT, 20 + i); run(0, 0, 8); run(0, IN_RELOAD, 2); if (i == 7) { snprintf(name, sizeof name, "level%02d", lv); shot(name); } }
    }
    a.g.level = 22; a.g.score = 123456; game_resume(&a.g); run(0, 0, 30); shot("victory"); press(IN_SHOOT); shot("the_end");
    game_new(&a.g); a.g.level = 3; a.g.feathers = 1; run(0, 0, 30); press(IN_SHOOT); for (int i = 0; i < 60 && !a.g.over; i++) run(IN_SHOOT | IN_DOWN, IN_SHOOT, 60);
    shot("death");
    a.g.over = 0; game_new(&a.g); run(0, 0, 30); press(IN_SHOOT); run(0, IN_PAUSE, 2); shot("pause");
    /* the save file read back */
    App b; app_init(&b, 640, 480, saved, 1, 0);
    if (b.g.high_score != a.g.high_score || b.g.high_score < 123456) { printf("high score lost: %d %d\n", (int)b.g.high_score, (int)a.g.high_score); return 1; }
    printf("all screens drawn; %d sounds, %d saves\n", sounds, saves);
    return 0;
}
