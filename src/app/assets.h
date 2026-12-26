/* assets.h - what tools/build_assets.py makes from the original game */
#ifndef ASSETS_H
#define ASSETS_H
#include <stdint.h>
enum { GLYPHS = 96, FONT_SYSTEM = 0, FONT_SCROLL = 1 };
typedef struct { uint32_t offset; uint16_t width, height; uint16_t start[GLYPHS]; uint8_t advance[GLYPHS]; } Font;
extern const uint8_t assets_bin[];              /* 4 bits a pixel, rows padded to 8 bytes */
extern const uint32_t sprite_offset[];
extern const Font fonts[2];
extern const char *const texts[100];
extern const int16_t tones[][2];                /* (note, 1/length) or (Hz, length); -1 ends */
extern const uint16_t music_at[64];
extern const int16_t sound_at[16];
static inline int glyph_index(char ch)
{
    unsigned char c = (unsigned char)ch;
    return c >= 32 && c < 127 ? c - 32 : c == 0xa9 ? 95 : 0;
}
#endif
