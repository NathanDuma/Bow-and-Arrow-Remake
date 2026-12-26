/* synth.c - one voice, like the PC speaker behind Windows 3.1's sound driver.
 * Anything new cuts off what is playing, as the original does (it closes the sound device first).
 *
 * The notes are exact; two things about the driver are our reading, not measured: note 1 is the C at
 * 65.4 Hz, and lengths of effects count milliseconds. Tunes: 120 quarter notes a minute, 7/8 sounding. */
#include "synth.h"
#include "assets.h"

enum { QUEUE = 160, LOUD = 5000 };
typedef struct { uint32_t step, on, off; } Tone;     /* step: phase a sample, 65536 = a whole wave */
static Tone queue[QUEUE];
static int count, at, rate = 22050;
static uint32_t phase, played, noise_seed = 1;

/* C to B from 65.4 Hz, in 1/256 Hz */
static const uint16_t octave[12] = { 16744, 17740, 18795, 19912, 21096, 22351, 23680, 25088, 26579, 28160, 29834, 31608 };

void synth_open(int sample_rate) { rate = sample_rate; synth_stop(); }
void synth_stop(void) { count = at = 0; played = phase = 0; }
int synth_playing(void) { return at < count; }

static void push(uint32_t hz256, uint32_t on, uint32_t off)
{
    if (count >= QUEUE) return;
    queue[count].step = (uint32_t)((uint64_t)hz256 * 256 / (uint32_t)rate);
    queue[count].on = on; queue[count].off = off;
    count++;
}

void synth_music(int n)
{
    synth_stop();
    for (const int16_t (*t)[2] = &tones[music_at[n & 63]]; (*t)[0] != -1; t++) {
        uint32_t len = (uint32_t)(2 * rate / (*t)[1]);           /* a whole note is two seconds */
        int note = (*t)[0] - 1;
        if ((*t)[0] <= 0) push(0, 0, len);
        else push((uint32_t)octave[note % 12] << (note / 12), len * 7 / 8, len - len * 7 / 8);
    }
}

void synth_sound(int n)
{
    if (n < 0 || n > 15 || sound_at[n] < 0) return;
    synth_stop();
    for (const int16_t (*t)[2] = &tones[sound_at[n]]; (*t)[0] != -1; t++)
        push((uint32_t)(*t)[0] * 256, (uint32_t)(*t)[1] * (uint32_t)rate / 1000, 0);
}

void synth_noise(int n)
{
    synth_stop();
    for (int i = 0; i < n; i++) {
        noise_seed = noise_seed * 0x343fdu + 0x269ec3u;
        push(((noise_seed >> 16 & 0x7fff) / 6 + 50) * 256, 6 * (uint32_t)rate / 1000, 0);
    }
}

void synth_render(int16_t *out, int samples)
{
    while (samples-- > 0) {
        while (at < count && played >= queue[at].on + queue[at].off) { played = 0; at++; }
        if (at >= count) { *out++ = 0; continue; }
        *out++ = played < queue[at].on ? (phase & 0x8000 ? LOUD : -LOUD) : 0;
        phase += queue[at].step;
        played++;
    }
}
