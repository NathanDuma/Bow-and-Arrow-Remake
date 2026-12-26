/* synth.h - the PC speaker tunes and effects, as samples */
#ifndef SYNTH_H
#define SYNTH_H
#include <stdint.h>
void synth_open(int sample_rate);
void synth_music(int n);
void synth_sound(int n);
void synth_noise(int n);
void synth_stop(void);
int  synth_playing(void);
void synth_render(int16_t *out, int samples);        /* one channel */
#endif
