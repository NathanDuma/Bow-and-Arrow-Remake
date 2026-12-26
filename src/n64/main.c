/* main.c - Bow and Arrow for the Nintendo 64 (libultra and NuSystem).
 *
 * Everything runs in NuSystem's graphics callback, once a screen refresh: read the controller, run the
 * game steps that are due, fill the sound buffers, draw. Three 640x480 frame buffers, the depth buffer
 * (only the logo uses it) and the program fit in 4 MB: no Expansion Pak.
 * L + R + C-up shows the speed meter: refreshes missed in the last second, the processor's and the
 * graphics chip's time for a frame in microseconds (a refresh is 16,667, or 20,000 on PAL). */
#include <nusys.h>
#include <string.h>
#include "draw.h"
#include "../app/app.h"
#include "../app/synth.h"

/* the top of the 4 MB: three frame buffers and the depth buffer, each in its own 640 x 480 x 2 bytes */
#define BUFFER_BYTES (SCREEN_W * SCREEN_H * 2)
#define BUFFER(n) ((u16 *)(0x80400000 - BUFFER_BYTES * (4 - (n))))
static u16 *cfbs[3] = { BUFFER(0), BUFFER(1), BUFFER(2) };

static App app;
static Gfx lists[3][LIST_LENGTH] __attribute__((aligned(16)));
static LogoMatrices logo_matrices[3] __attribute__((aligned(16)));
static NUContData pads[4];
static u32 last_retrace, refresh_us;
static int logo_frame, list_at;

/* ---- saves: the cartridge's SRAM: "BOW1", a sum, the original's 120 bytes ---- */

enum { IMAGE = 128 };
static u8 sram_image[IMAGE] __attribute__((aligned(16)));
static OSPiHandle sram;

static void sram_dma(s32 direction)
{
    OSIoMesg io;
    OSMesgQueue queue;
    OSMesg msg;
    osCreateMesgQueue(&queue, &msg, 1);
    if (direction == OS_WRITE) osWritebackDCache(sram_image, IMAGE);
    else osInvalDCache(sram_image, IMAGE);
    io.hdr.pri = OS_MESG_PRI_NORMAL;
    io.hdr.retQueue = &queue;
    io.dramAddr = sram_image;
    io.devAddr = 0;
    io.size = IMAGE;
    osEPiStartDma(&sram, &io, direction);
    osRecvMesg(&queue, NULL, OS_MESG_BLOCK);
}
static u32 sum(const u8 *p) { u32 s = 0x1995; for (int i = 0; i < SAVE_BYTES; i++) s = s * 31 + p[i]; return s; }
static const u8 *sram_open(void)
{
    sram.type = DEVICE_TYPE_SRAM;
    sram.baseAddress = PHYS_TO_K1(PI_DOM2_ADDR2);
    sram.latency = 5; sram.pulse = 12; sram.pageSize = 13; sram.relDuration = 2;
    sram.domain = PI_DOMAIN2;
    osEPiLinkHandle(&sram);
    sram_dma(OS_READ);
    u32 stored;
    memcpy(&stored, sram_image + 4, 4);
    return memcmp(sram_image, "BOW1", 4) == 0 && stored == sum(sram_image + 8) ? sram_image + 8 : NULL;
}
void platform_save(const uint8_t *data, int size)
{
    u32 s = sum(data);
    memcpy(sram_image, "BOW1", 4);
    memcpy(sram_image + 4, &s, 4);
    memcpy(sram_image + 8, data, (size_t)size);
    sram_dma(OS_WRITE);
}

/* ---- sound: one voice, made by the processor, straight to the audio output ---- */

enum { SOUND_BUFFERS = 4, SOUND_MAX = 480 };
static s16 sound[SOUND_BUFFERS][SOUND_MAX * 2] __attribute__((aligned(16)));
static int sound_at, sound_samples;

void platform_sound(int kind, int n)
{
    if (kind == EV_MUSIC) synth_music(n);
    else if (kind == EV_SOUND) synth_sound(n);
    else if (kind == EV_NOISE) synth_noise(n);
    else synth_stop();
}
static void sound_open(void)
{
    int rate = osAiSetFrequency(22050);
    synth_open(rate);
    /* a little longer than a refresh, so the two buffers the output can queue never run dry */
    sound_samples = (int)(((u32)rate * (refresh_us / 100) / 10000 + 40) & ~7u);
    if (sound_samples > SOUND_MAX) sound_samples = SOUND_MAX;
}
static void sound_frame(void)
{
    s16 one[SOUND_MAX];
    while (!(osAiGetStatus() & AI_STATUS_FIFO_FULL)) {
        s16 *out = sound[sound_at];
        synth_render(one, sound_samples);
        for (int i = 0; i < sound_samples; i++) out[i * 2] = out[i * 2 + 1] = one[i];
        osWritebackDCache(out, sound_samples * 4);
        if (osAiSetNextBuffer(out, (u32)sound_samples * 4) != 0) break;
        sound_at = (sound_at + 1) % SOUND_BUFFERS;
    }
}

/* ---- controller ---- */

static u32 held_before;
static void read_pad(Input *in)
{
    memset(in, 0, sizeof *in);
    nuContDataGetEx(pads, 0);
    if (pads[0].errno == 0) {
        u16 b = pads[0].button;
        if (b & (U_JPAD | U_CBUTTONS) || pads[0].stick_y > 28) in->held |= IN_UP;
        if (b & (D_JPAD | D_CBUTTONS) || pads[0].stick_y < -28) in->held |= IN_DOWN;
        if (b & A_BUTTON) in->held |= IN_SHOOT;
        if (b & (B_BUTTON | Z_TRIG)) in->held |= IN_RELOAD;
        if (b & START_BUTTON) in->held |= IN_PAUSE;
    }
    in->pressed = in->held & ~held_before;
    held_before = in->held;
}

/* ---- speed meter ---- */

static struct { int on; u32 refreshes, missed, cpu, rdp, shown_missed, shown_cpu, shown_rdp; } meter;
static char *number(char *p, u32 v) { char d[10]; int n = 0; do d[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *p++ = d[--n]; return p; }
static void draw_meter(void)
{
    char t[80], *p = t;
    if (!meter.on) return;
    memcpy(p, "Missed ", 7); p = number(p + 7, meter.shown_missed);
    memcpy(p, "  Processor ", 12); p = number(p + 12, meter.shown_cpu);
    memcpy(p, "  Graphics ", 11); p = number(p + 11, meter.shown_rdp);
    if (draw_overflow) { memcpy(p, "  LEFT OUT ", 11); p = number(p + 11, (u32)draw_overflow); }
    gfx_text(0, 8, PICTURE_H - 20, t, (int)(p - t), WHITE, 1);
}

/* ---- a frame ---- */

static void frame(int pending)
{
    u32 now = nuScRetraceCounter, passed = now - last_retrace, counters[4];
    OSTime start = osGetTime();
    Input in;
    last_retrace = now;
    if (pending == 0) {                          /* the last picture is done: how long did the RDP work on it */
        osDpGetCounters(counters);
        u32 us = counters[1] * 2 / 125;          /* 62.5 million counts a second */
        if (us > meter.rdp && us < 200000) meter.rdp = us;
    }
    read_pad(&in);
    if (logo_frame < LOGO_FRAMES) {
        if (in.pressed & (IN_SHOOT | IN_PAUSE) && logo_frame > 20) logo_frame = LOGO_FRAMES;
        else logo_frame += (int)passed;
        if (logo_frame >= LOGO_FRAMES) {
            static u8 copy[SAVE_BYTES];
            const u8 *save = sram_open();
            if (save) memcpy(copy, save, SAVE_BYTES);
            app_init(&app, PICTURE_W, PICTURE_H + FRAME_LINES, save ? copy : NULL, osGetCount(), 0);
        }
    } else {
        if ((pads[0].button & (L_TRIG | R_TRIG)) == (L_TRIG | R_TRIG) && pads[0].trigger & U_CBUTTONS) meter.on = !meter.on;
        app_frame(&app, &in, passed * refresh_us);
    }
    sound_frame();

    if (pending < 2) {
        Gfx *list = lists[list_at], *end;
        if (logo_frame < LOGO_FRAMES) {
            draw_logo(list, &logo_matrices[list_at], nuGfxCfb_ptr, BUFFER(3), logo_frame);
            osWritebackDCache(&logo_matrices[list_at], sizeof logo_matrices[0]);
        } else {
            draw_begin(list, nuGfxCfb_ptr);
            app_draw(&app);
            draw_meter();
        }
        end = draw_end();
        if (pending == 0) osDpSetStatus(DPC_CLR_CLOCK_CTR | DPC_CLR_CMD_CTR | DPC_CLR_PIPE_CTR | DPC_CLR_TMEM_CTR);
        osWritebackDCacheAll();
        nuGfxTaskStart(list, (s32)((u8 *)end - (u8 *)list), NU_GFX_UCODE_F3DEX, NU_SC_SWAPBUFFER);
        list_at = (list_at + 1) % 3;
        if (passed > 1) meter.missed += passed - 1;
    } else {
        meter.missed += passed;
    }
    u32 cpu = (u32)OS_CYCLES_TO_USEC(osGetTime() - start);
    if (cpu > meter.cpu) meter.cpu = cpu;
    meter.refreshes += passed;
    if (meter.refreshes >= 60) {
        meter.shown_missed = meter.missed; meter.shown_cpu = meter.cpu; meter.shown_rdp = meter.rdp;
        meter.refreshes = meter.missed = meter.cpu = meter.rdp = 0;
    }
}

void mainproc(void)
{
    nuGfxInit();
    /* 640 x 480 interlaced, with the video chip's flicker filter; the pixels are not smoothed sideways */
    osViSetMode(&osViModeTable[osTvType == OS_TV_PAL ? OS_VI_PAL_HPF1 : osTvType == OS_TV_MPAL ? OS_VI_MPAL_HPF1 : OS_VI_NTSC_HPF1]);
    osViSetSpecialFeatures(OS_VI_GAMMA_OFF | OS_VI_GAMMA_DITHER_OFF | OS_VI_DITHER_FILTER_OFF | OS_VI_DIVOT_OFF);
    osViBlack(TRUE);
    nuGfxSetCfb(cfbs, 3);
    nuContInit();
    refresh_us = osTvType == OS_TV_PAL ? 20000 : 16667;
    sound_open();
    last_retrace = nuScRetraceCounter;
    nuGfxFuncSet((NUGfxFunc)frame);
    nuGfxDisplayOn();
    for (;;) {}
}
