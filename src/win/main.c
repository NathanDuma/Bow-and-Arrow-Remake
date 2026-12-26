/* main.c - Bow and Arrow for 64-bit Windows (SDL2) */
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "soft_gfx.h"
#include "../app/app.h"
#include "../app/synth.h"

static App app;
static char save_path[1024];
static SDL_AudioDeviceID audio;

void platform_save(const uint8_t *data, int size)
{
    FILE *f = save_path[0] ? fopen(save_path, "wb") : NULL;
    if (!f) return;
    fwrite(data, 1, (size_t)size, f);
    fclose(f);
}
void platform_sound(int kind, int n)
{
    if (audio) SDL_LockAudioDevice(audio);
    if (kind == EV_MUSIC) synth_music(n);
    else if (kind == EV_SOUND) synth_sound(n);
    else if (kind == EV_NOISE) synth_noise(n);
    else synth_stop();
    if (audio) SDL_UnlockAudioDevice(audio);
}
static void SDLCALL audio_callback(void *user, Uint8 *out, int bytes) { (void)user; synth_render((int16_t *)(void *)out, bytes / 2); }

static uint32_t key_bit(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP: return IN_UP;
    case SDLK_DOWN: return IN_DOWN;
    case SDLK_LEFT: return IN_LEFT;
    case SDLK_RIGHT: return IN_RIGHT;
    case SDLK_SPACE: case SDLK_RETURN: return IN_SHOOT;
    case SDLK_LCTRL: case SDLK_RCTRL: case SDLK_BACKSPACE: return IN_RELOAD;
    case SDLK_ESCAPE: case SDLK_F3: case SDLK_p: return IN_PAUSE;
    default: return 0;
    }
}
static uint32_t pad_bit(int b)
{
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return IN_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return IN_DOWN;
    case SDL_CONTROLLER_BUTTON_A: return IN_SHOOT;
    case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_X: return IN_RELOAD;
    case SDL_CONTROLLER_BUTTON_START: return IN_PAUSE;
    default: return 0;
    }
}

int main(int argc, char **argv)
{
    int w = 640, h = 480, frames_left = -1;
    for (int i = 1; i < argc; i++) {                 /* the original's field sizes, and a self-test */
        if (!strcmp(argv[i], "--small")) { w = 600; h = 400; }
        else if (!strcmp(argv[i], "--large")) { w = 800; h = 600; }
        else if (!strcmp(argv[i], "--test") && i + 1 < argc) frames_left = SDL_atoi(argv[++i]);
    }
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bow and Arrow", SDL_GetError(), NULL);
        return 1;
    }
    picture_w = w; picture_h = h - 39;
    SDL_DisplayMode mode = { 0 };
    SDL_GetDesktopDisplayMode(0, &mode);
    int scale = 1;
    while (w * (scale + 1) < mode.w * 9 / 10 && h * (scale + 1) < mode.h * 9 / 10) scale++;
    SDL_Window *win = SDL_CreateWindow("Bow and Arrow", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       picture_w * scale, picture_h * scale, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r) r = SDL_CreateRenderer(win, -1, 0);
    SDL_Texture *tex = r ? SDL_CreateTexture(r, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, picture_w, picture_h) : NULL;
    if (!tex) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bow and Arrow", SDL_GetError(), win);
        return 1;
    }
    SDL_RenderSetLogicalSize(r, picture_w, picture_h);

    SDL_AudioSpec want = { 0 }, got;
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 512; want.callback = audio_callback;
    synth_open(want.freq);
    audio = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
    if (audio) SDL_PauseAudioDevice(audio, 0);

    uint8_t save[SAVE_BYTES] = { 0 };
    if (frames_left < 0) {                           /* next to the program, as the original's */
        char *base = SDL_GetBasePath();
        SDL_snprintf(save_path, sizeof save_path, "%sB&ARROW.INI", base ? base : "");
        SDL_free(base);
    }
    FILE *f = save_path[0] ? fopen(save_path, "rb") : NULL;
    size_t have = f ? fread(save, 1, SAVE_BYTES, f) : 0;
    if (f) fclose(f);
    app_init(&app, w, h, have == SAVE_BYTES ? save : NULL, (uint32_t)SDL_GetPerformanceCounter(), 1);

    Uint64 last = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    uint32_t held = 0;
    int stick = 0, left = 0;
    Input in = { 0 };
    while (!app.quit && frames_left != 0) {
        SDL_Event e;
        in.pressed = 0; in.mouse_dy = 0; in.mouse_left_pressed = in.mouse_right_pressed = in.mouse_moved = 0;
        while (SDL_PollEvent(&e)) {
            uint32_t bit = 0;
            if (e.type == SDL_QUIT) app.quit = 1;
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                if (e.key.keysym.sym == SDLK_F11 || (e.key.keysym.sym == SDLK_RETURN && e.key.keysym.mod & KMOD_ALT))
                    SDL_SetWindowFullscreen(win, SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                else bit = key_bit(e.key.keysym.sym);
                in.pressed |= bit; held |= bit;
            } else if (e.type == SDL_KEYUP) held &= ~key_bit(e.key.keysym.sym);
            else if (e.type == SDL_CONTROLLERDEVICEADDED) SDL_GameControllerOpen(e.cdevice.which);
            else if (e.type == SDL_CONTROLLERBUTTONDOWN) { bit = pad_bit(e.cbutton.button); in.pressed |= bit; held |= bit; }
            else if (e.type == SDL_CONTROLLERBUTTONUP) held &= ~pad_bit(e.cbutton.button);
            else if (e.type == SDL_CONTROLLERAXISMOTION && e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                int now = e.caxis.value < -12000 ? -1 : e.caxis.value > 12000 ? 1 : 0;
                if (now != stick) {
                    held &= ~(uint32_t)(IN_UP | IN_DOWN);
                    bit = now < 0 ? IN_UP : now > 0 ? IN_DOWN : 0;
                    held |= bit; in.pressed |= bit; stick = now;
                }
            } else if (e.type == SDL_MOUSEMOTION) {
                in.mouse_x = e.motion.x; in.mouse_y = e.motion.y; in.mouse_dy += e.motion.yrel; in.mouse_moved = 1;
            } else if (e.type == SDL_MOUSEBUTTONDOWN) {
                in.mouse_x = e.button.x; in.mouse_y = e.button.y;
                if (e.button.button == SDL_BUTTON_LEFT) { left = 1; in.mouse_left_pressed = 1; }
                if (e.button.button == SDL_BUTTON_RIGHT) in.mouse_right_pressed = 1;
            } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) left = 0;
            else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) { held = 0; left = 0; }
        }
        in.held = held; in.mouse_left = left;
        Uint64 now = SDL_GetPerformanceCounter();
        app_frame(&app, &in, (uint32_t)((now - last) * 1000000 / freq));
        last = now;
        /* while the bow is drawn the pointer is held, so the archer can follow it past the window's edge */
        SDL_bool grab = app.holding && left ? SDL_TRUE : SDL_FALSE;
        if (SDL_GetRelativeMouseMode() != grab) SDL_SetRelativeMouseMode(grab);
        app_draw(&app);
        SDL_UpdateTexture(tex, NULL, picture, PIC_W * 4);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_RenderCopy(r, tex, NULL, NULL);
        SDL_RenderPresent(r);
        if (frames_left > 0) frames_left--;
    }
    if (audio) SDL_CloseAudioDevice(audio);
    SDL_Quit();
    return 0;
}
