/* draw.c - see draw.h. 640x480, 16 bits a pixel. The pictures stay 4 bits a pixel with one palette,
 * a quarter of the memory and texture loading of the old remake's 16-bit sprites. */
#include "draw.h"
#include "../app/app.h"
#include "../app/assets.h"

/* the SDK's OS_K0_TO_PHYSICAL subtracts from the pointer, which the compiler may treat as out of bounds */
#define PHYS(p) ((u32)(p) & 0x1fffffff)
static Gfx *g, *g_limit;
int draw_overflow;
static int mode;                                 /* what the RDP is set up for */
enum { M_NONE, M_FILL, M_SPRITE, M_TEXT };

#define C(r, gr, b) GPACK_RGBA5551(r, gr, b, 1)
#define PALETTE(green) \
    C(0,0,0), C(128,0,0), green, C(128,128,0), C(0,0,128), C(128,0,128), C(0,128,128), C(128,128,128), \
    C(192,192,192), C(255,0,0), C(0,255,0), C(255,255,0), C(0,0,255), C(255,0,255), C(0,255,255), C(255,255,255)
static const u16 colours[COLOURS] = { PALETTE(C(0,128,0)), OWN_COLOURS(C) };
static const u16 tlut[48] __attribute__((aligned(16))) = {
    PALETTE(0),                                  /* sprites: the background green is see-through */
    0, C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), /* letters */
    C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255), C(255,255,255),
    C(248,240,200), C(128,0,0), 0, C(128,128,0), C(0,0,128), C(128,0,128), C(0,128,128), C(128,128,128),    /* icons: black is cream, grey see-through */
    0, C(255,0,0), C(0,255,0), C(255,255,0), C(0,0,255), C(255,0,255), C(0,255,255), C(255,255,255)
};

static void set_mode(int m)
{
    if (mode == m) return;
    gDPPipeSync(g++);
    if (m == M_FILL) {
        gDPSetCycleType(g++, G_CYC_FILL);
        gDPSetRenderMode(g++, G_RM_NOOP, G_RM_NOOP2);
    } else {
        gDPSetCycleType(g++, G_CYC_1CYCLE);
        gDPSetRenderMode(g++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
        if (m == M_SPRITE) { gDPSetCombineMode(g++, G_CC_DECALRGBA, G_CC_DECALRGBA); }
        else { gDPSetCombineMode(g++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM); }
    }
    mode = m;
}

static void begin_screen(u16 *cfb)
{
    gSPSegment(g++, 0, 0);
    gDPPipeSync(g++);
    gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, PHYS(cfb));
    gDPSetScissor(g++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    gDPSetTexturePersp(g++, G_TP_NONE);
    gDPSetTextureFilter(g++, G_TF_POINT);
    gDPSetTextureLOD(g++, G_TL_TILE);
    gDPSetTextureDetail(g++, G_TD_CLAMP);
    gDPSetTextureConvert(g++, G_TC_FILT);
    gDPSetColorDither(g++, G_CD_DISABLE);
    gDPSetAlphaDither(g++, G_AD_DISABLE);
    gDPSetCombineKey(g++, G_CK_NONE);
    gDPSetBlendColor(g++, 0, 0, 0, 128);
    gDPSetAlphaCompare(g++, G_AC_THRESHOLD);
    mode = M_NONE;
}

static void start_list(Gfx *list) { g = list; g_limit = list + LIST_LENGTH - 64; }

void draw_begin(Gfx *list, u16 *cfb)
{
    start_list(list);
    begin_screen(cfb);
    set_mode(M_FILL);
    gDPSetFillColor(g++, C(0,0,0) << 16 | C(0,0,0));
    gDPFillRectangle(g++, 0, 0, SCREEN_W - 1, PICTURE_Y - 1);
    gDPFillRectangle(g++, 0, PICTURE_Y + PICTURE_H, SCREEN_W - 1, SCREEN_H - 1);
    gDPFillRectangle(g++, 0, PICTURE_Y, PICTURE_X - 1, PICTURE_Y + PICTURE_H - 1);
    gDPFillRectangle(g++, PICTURE_X + PICTURE_W, PICTURE_Y, SCREEN_W - 1, PICTURE_Y + PICTURE_H - 1);
    gDPPipeSync(g++);
    gDPSetTextureLUT(g++, G_TT_RGBA16);
    gDPLoadTLUT_pal16(g++, 0, PHYS(tlut));
    gDPLoadTLUT_pal16(g++, 1, PHYS(tlut + 16));
    gDPLoadTLUT_pal16(g++, 2, PHYS(tlut + 32));
}

Gfx *draw_end(void)
{
    gDPFullSync(g++);
    gSPEndDisplayList(g++);
    return g;
}

void gfx_fill(int x, int y, int w, int h, int colour)
{
    x += PICTURE_X; y += PICTURE_Y;
    int x1 = x + w, y1 = y + h;
    if (x < PICTURE_X) x = PICTURE_X;
    if (y < PICTURE_Y) y = PICTURE_Y;
    if (x1 > PICTURE_X + PICTURE_W) x1 = PICTURE_X + PICTURE_W;
    if (y1 > PICTURE_Y + PICTURE_H) y1 = PICTURE_Y + PICTURE_H;
    if (x >= x1 || y >= y1) return;
    if (g > g_limit) { draw_overflow++; return; }
    set_mode(M_FILL);
    gDPPipeSync(g++);
    gDPSetFillColor(g++, (u32)colours[colour] << 16 | colours[colour]);
    gDPFillRectangle(g++, x, y, x1 - 1, y1 - 1);
}

/* w x h pixels at column sx of a 4-bit image, in strips that fit the RDP's 2 KB of texture memory */
static void image(uint32_t offset, int width, int sx, int w, int h, int x, int y, int palette, int scale)
{
    int sy = 0;
    x += PICTURE_X; y += PICTURE_Y;
    if (scale == 2 && (x < PICTURE_X || y < PICTURE_Y || x + w * 2 > PICTURE_X + PICTURE_W || y + h * 2 > PICTURE_Y + PICTURE_H)) return;
    if (x < PICTURE_X) { sx += PICTURE_X - x; w -= PICTURE_X - x; x = PICTURE_X; }
    if (y < PICTURE_Y) { sy = PICTURE_Y - y; h -= sy; y = PICTURE_Y; }
    if (scale == 1 && x + w > PICTURE_X + PICTURE_W) w = PICTURE_X + PICTURE_W - x;
    if (scale == 1 && y + h > PICTURE_Y + PICTURE_H) h = PICTURE_Y + PICTURE_H - y;
    if (w <= 0 || h <= 0) return;
    int left = sx & ~1, right = (sx + w - 1) | 1;            /* whole bytes */
    int rows = 2048 / (((right - left + 1) / 2 + 7) / 8 * 8);
    const uint8_t *from = assets_bin + offset;
    while (h > 0) {
        int n = h < rows ? h : rows;
        if (g > g_limit) { draw_overflow++; return; }
        gDPLoadTextureTile_4b(g++, PHYS(from), G_IM_FMT_CI, (width + 15) / 16 * 16, 0,
                              left, sy, right, sy + n - 1, palette, G_TX_CLAMP, G_TX_CLAMP,
                              G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
        gSPTextureRectangle(g++, x << 2, y << 2, (x + w * scale) << 2, (y + n * scale) << 2, G_TX_RENDERTILE,
                            sx << 5, sy << 5, (1 << 10) / scale, (1 << 10) / scale);
        y += n * scale; sy += n; h -= n;
    }
}

static void sprite(int s, int x, int y, int scale)
{
    if (g > g_limit) { draw_overflow++; return; }
    set_mode(M_SPRITE);
    image(sprite_offset[s], sprite_w[s], 0, sprite_w[s], sprite_h[s], x, y, scale == 2 ? 2 : 0, scale);
}
void gfx_sprite(int s, int x, int y) { sprite(s, x, y, 1); }
void gfx_icon(int s, int x, int y) { sprite(s, x, y, 2); }

void gfx_text(int font, int x, int y, const char *t, int n, int colour, int scale)
{
    const Font *f = &fonts[font];
    u16 c = colours[colour];
    if (g > g_limit) { draw_overflow++; return; }
    set_mode(M_TEXT);
    gDPPipeSync(g++);
    gDPSetPrimColor(g++, 0, 0, (c >> 11) << 3 | c >> 13, (c >> 6 & 31) << 3 | (c >> 8 & 7), (c >> 1 & 31) << 3 | (c >> 3 & 7), 255);
    while (n-- > 0) {
        int k = glyph_index(*t++);
        if (k) image(f->offset, f->width, f->start[k], f->advance[k], f->height, x, y, 1, scale);
        x += f->advance[k] * scale;
    }
}

/* ---- the Nintendo 64 logo ---- */

#include "logo_data.h"

static void logo_image(const u16 *from, int w, int pad, int h, int x, int y, int alpha)
{
    gDPPipeSync(g++);
    gDPSetPrimColor(g++, 0, 0, 255, 255, 255, alpha);
    int rows = 4096 / (pad * 2);
    for (int sy = 0; sy < h; sy += rows) {
        int n = h - sy < rows ? h - sy : rows;
        gDPLoadTextureTile(g++, PHYS(from), G_IM_FMT_RGBA, G_IM_SIZ_16b, pad, h, 0, sy, pad - 1, sy + n - 1, 0,
                           G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
        gSPTextureRectangle(g++, x << 2, (y + sy * 2) << 2, (x + w * 2) << 2, (y + (sy + n) * 2) << 2, G_TX_RENDERTILE,
                            0, sy << 5, 1 << 9, 1 << 9);         /* twice as large */
    }
}

/* The N turns in and comes to rest corner first, then the name fades in under it. */
void draw_logo(Gfx *list, LogoMatrices *m, u16 *cfb, u16 *zbuffer, int frame)
{
    static Vp vp = {{ { SCREEN_W * 2, SCREEN_H * 2, G_MAXZ / 2, 0 }, { SCREEN_W * 2, SCREEN_H * 2 - 200, G_MAXZ / 2, 0 } }};
    u16 persp;
    float left = frame < 120 ? (float)(120 - frame) / 120.0f : 0.0f;
    float size = frame < 30 ? (float)(frame + 1) / 30.0f : 1.0f;

    float a[4][4], b[4][4];
    start_list(list);
    guPerspectiveF(a, &persp, 30.0f, 4.0f / 3.0f, 100.0f, 1000.0f, 1.0f);
    guLookAtF(b, 0.0f, 150.0f, 330.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    guMtxCatF(b, a, a);
    guMtxF2L(a, &m->projection);
    guRotateF(a, 45.0f + left * left * 720.0f, 0.0f, 1.0f, 0.0f);
    guScaleF(b, size, size, size);
    guMtxCatF(a, b, a);
    guMtxF2L(a, &m->model);

    begin_screen(zbuffer);                                   /* clear the depth buffer */
    set_mode(M_FILL);
    gDPSetFillColor(g++, GPACK_ZDZ(G_MAXFBZ, 0) << 16 | GPACK_ZDZ(G_MAXFBZ, 0));
    gDPFillRectangle(g++, 0, 0, SCREEN_W - 1, SCREEN_H - 1);
    begin_screen(cfb);
    set_mode(M_FILL);
    gDPSetFillColor(g++, C(255,255,255) << 16 | C(255,255,255));
    gDPFillRectangle(g++, 0, 0, SCREEN_W - 1, SCREEN_H - 1);

    gDPPipeSync(g++);
    gDPSetCycleType(g++, G_CYC_1CYCLE);
    gDPSetAlphaCompare(g++, G_AC_NONE);
    gDPSetDepthImage(g++, PHYS(zbuffer));
    gDPSetDepthSource(g++, G_ZS_PIXEL);
    gDPSetRenderMode(g++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
    gDPSetCombineMode(g++, G_CC_SHADE, G_CC_SHADE);
    gSPViewport(g++, PHYS(&vp));
    gSPTexture(g++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClipRatio(g++, FRUSTRATIO_2);
    gSPPerspNormalize(g++, persp);
    gSPMatrix(g++, PHYS(&m->projection), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPMatrix(g++, PHYS(&m->model), G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPClearGeometryMode(g++, 0xffffffff);
    gSPSetGeometryMode(g++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | G_CULL_BACK);
    for (int i = 0; i < LOGO_FACES; i += 10) {
        int n = LOGO_FACES - i < 10 ? LOGO_FACES - i : 10;
        gSPVertex(g++, PHYS(&logo_vertices[i * 3]), n * 3, 0);
        for (int k = 0; k < n; k++) gSP1Triangle(g++, k * 3, k * 3 + 1, k * 3 + 2, 0);
    }
    gDPPipeSync(g++);
    gDPSetDepthSource(g++, G_ZS_PIXEL);

    if (frame > 100) {
        int alpha = frame < 130 ? (frame - 100) * 255 / 30 : 255;
        int total = (nintendologo_w + 8 + sixtyfour_w) * 2, x = (SCREEN_W - total) / 2, y = 370;
        gDPSetRenderMode(g++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
        gDPSetCombineMode(g++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
        gDPSetTextureLUT(g++, G_TT_NONE);
        logo_image(nintendologo, nintendologo_w, nintendologo_pad, nintendologo_h, x, y, alpha);
        logo_image(sixtyfour, sixtyfour_w, sixtyfour_pad, sixtyfour_h, x + (nintendologo_w + 8) * 2, y, alpha);
    }
}
