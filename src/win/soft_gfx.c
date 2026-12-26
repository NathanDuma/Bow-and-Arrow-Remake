#include "soft_gfx.h"
#include "../app/app.h"
#include "../app/assets.h"
uint32_t picture[PIC_H][PIC_W];
int picture_w = 640, picture_h = 441;
#define RGB(r, g, b) (r) << 16 | (g) << 8 | (b)
static const uint32_t palette[COLOURS] = { 0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080,
                                      0xc0c0c0, 0xff0000, 0x00ff00, 0xffff00, 0x0000ff, 0xff00ff, 0x00ffff, 0xffffff,
                                           OWN_COLOURS(RGB) };

/* w x h pixels at (sx, 0) of a 4-bit image; skip: the value not drawn; colour < 0: the image's own */
static void blit(const uint8_t *image, int stride, int sx, int w, int h, int x, int y, int skip, int colour, int scale)
{
    if (scale == 2 && (x < 0 || y < 0 || x + w * 2 > picture_w || y + h * 2 > picture_h)) return;
    for (int j = 0; j < h * scale; j++) {
        if (y + j < 0 || y + j >= picture_h) continue;
        for (int i = 0; i < w * scale; i++) {
            if (x + i < 0 || x + i >= picture_w) continue;
            int s = sx + i / scale, v = image[j / scale * stride + s / 2] >> (s & 1 ? 0 : 4) & 15;
            if (scale == 2 && colour < 0) { if (v == SILVER) continue; if (v == BLACK) v = CREAM; }
            if (v != skip) picture[y + j][x + i] = palette[colour < 0 ? v : colour];
        }
    }
}
void gfx_fill(int x, int y, int w, int h, int colour)
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < picture_h; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < picture_w; i++) picture[j][i] = palette[colour];
}
void gfx_sprite(int s, int x, int y)
{
    blit(assets_bin + sprite_offset[s], (sprite_w[s] + 15) / 16 * 8, 0, sprite_w[s], sprite_h[s], x, y, GREEN, -1, 1);
}
void gfx_icon(int s, int x, int y)
{
    blit(assets_bin + sprite_offset[s], (sprite_w[s] + 15) / 16 * 8, 0, sprite_w[s], sprite_h[s], x, y, GREEN, -1, 2);
}
void gfx_text(int font, int x, int y, const char *t, int n, int colour, int scale)
{
    const Font *f = &fonts[font];
    while (n-- > 0) {
        int c = glyph_index(*t++);
        blit(assets_bin + f->offset, (f->width + 15) / 16 * 8, f->start[c], f->advance[c], f->height, x, y, 0, colour, scale);
        x += f->advance[c] * scale;
    }
}
