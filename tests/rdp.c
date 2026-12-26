/* rdp.c - runs a Nintendo 64 display list (F3DEX2) on the PC: the commands this game uses, with the real
 * chip's limits (4 KB texture memory, clipping, tile sizes). Anything else is an error.
 * It checks what is drawn, not how long the real chip takes.
 * rdp RAM_FILE LIST_ADDRESS EXPECTED PICTURE_NUMBER  -> compares with picture N of tests/scenes.c's output
 * rdp RAM_FILE LIST_ADDRESS bmp FILE                 -> writes the picture */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t *ram; enum { RAM = 0x800000 };
static uint8_t tmem[4096];
static struct { int fmt, siz, line, addr, pal; int sl, tl, sh, th; } tile[8];
static uint32_t fill, prim, blend, timg, cimg, zimg, om_h, om_l; static uint64_t combine;
static int timg_siz, timg_w, cimg_w, sc[4], commands, textured; static double pixels;
static void die(const char *m, uint32_t a, uint32_t b) { printf("display list error: %s (%08x %08x, command %d)\n", m, a, b, commands); exit(2); }
static uint32_t r32(uint32_t a) { if (a + 4 > RAM) die("address", a, 0); return (uint32_t)ram[a] << 24 | (uint32_t)ram[a + 1] << 16 | (uint32_t)ram[a + 2] << 8 | ram[a + 3]; }
static int s16at(uint32_t a) { return (int16_t)(ram[a] << 8 | ram[a + 1]); }
static uint32_t phys(uint32_t a) { if (a >= 0x80000000u) die("not a physical address", a, 0); if (a >= RAM) die("address", a, 0); return a; }
static void put(int x, int y, uint16_t v) { uint32_t a = cimg + (uint32_t)(y * cimg_w + x) * 2; if (a + 2 > RAM) die("picture address", a, 0); ram[a] = (uint8_t)(v >> 8); ram[a + 1] = (uint8_t)v; pixels++; }
static uint16_t get(int x, int y) { uint32_t a = cimg + (uint32_t)(y * cimg_w + x) * 2; return (uint16_t)(ram[a] << 8 | ram[a + 1]); }
static uint32_t wide(uint16_t c) { int r = c >> 11, g = c >> 6 & 31, b = c >> 1 & 31; return (uint32_t)((r << 3 | r >> 2) << 24 | (g << 3 | g >> 2) << 16 | (b << 3 | b >> 2) << 8 | (c & 1 ? 255 : 0)); }
static uint32_t texel(int t, int s, int v)
{
    s -= tile[t].sl >> 2; v -= tile[t].tl >> 2;
    int ms = (tile[t].sh - tile[t].sl) >> 2, mt = (tile[t].th - tile[t].tl) >> 2;
    s = s < 0 ? 0 : s > ms ? ms : s; v = v < 0 ? 0 : v > mt ? mt : v;
    int at = tile[t].addr * 8 + v * tile[t].line * 8;
    if (tile[t].fmt == 2 && tile[t].siz == 0) {
        if ((om_h >> 14 & 3) != 2) die("palette off", om_h, 0);
        int i = tmem[(at + s / 2) & 2047] >> (s & 1 ? 0 : 4) & 15, e = 2048 + (tile[t].pal * 16 + i) * 8;
        return wide((uint16_t)(tmem[e] << 8 | tmem[e + 1]));
    }
    if (tile[t].fmt == 0 && tile[t].siz == 2) { if (om_h >> 14 & 3) die("palette on for a 16-bit picture", 0, 0); at += s * 2; return wide((uint16_t)(tmem[at & 4095] << 8 | tmem[(at + 1) & 4095])); }
    die("texture format", (uint32_t)tile[t].fmt, (uint32_t)tile[t].siz); return 0;
}
static double proj[4][4], model[4][4]; static float *zb; static struct { double x, y, z, w; uint32_t c; } vtx[32]; static double vs[3], vt[3];
static void matrix(uint32_t a, double m[4][4]) { for (int i = 0; i < 16; i++) m[i / 4][i % 4] = s16at(a + (uint32_t)i * 2) + (ram[a + 32 + (uint32_t)i * 2] << 8 | ram[a + 33 + (uint32_t)i * 2]) / 65536.0; }
static int fill_mode(void) { return (om_h >> 20 & 3) == 3; }
int main(int argc, char **argv)
{
    if (argc < 5) return 1;
    ram = calloc(1, RAM); FILE *f = fopen(argv[1], "rb"); if (!f || !fread(ram, 1, RAM, f)) return 1; fclose(f);
    zb = malloc(640 * 480 * sizeof *zb); for (int i = 0; i < 640 * 480; i++) zb[i] = 1e9f;
    uint32_t pc = (uint32_t)strtoul(argv[2], NULL, 16) & 0x7fffff; int geometry = 0;
    for (;; commands++) {
        uint32_t a = r32(pc), b = r32(pc + 4); pc += 8;
        switch (a >> 24) {
        case 0xdf: goto done;
        case 0xe6: case 0xe7: case 0xe8: case 0xe9: break;
        case 0xdb: if ((a >> 16 & 255) == 6 && b != 0) die("segment", a, b); break;
        case 0xe2: case 0xe3: { int len = (int)(a & 255) + 1, sh = 32 - (int)(a >> 8 & 255) - len; uint32_t m = (len == 32 ? 0xffffffffu : (1u << len) - 1) << sh, *o = a >> 24 == 0xe3 ? &om_h : &om_l; if (b & ~m) die("other mode", a, b); *o = (*o & ~m) | b; break; }
        case 0xff: cimg = phys(b); cimg_w = (int)(a & 0xfff) + 1; if ((a >> 19 & 31) != 2) die("picture format", a, b); break;
        case 0xfe: zimg = phys(b); break;
        case 0xfd: timg = phys(b); timg_siz = a >> 19 & 3; timg_w = (int)(a & 0xfff) + 1; break;
        case 0xed: sc[0] = a >> 14 & 0x3ff; sc[1] = a >> 2 & 0x3ff; sc[2] = b >> 14 & 0x3ff; sc[3] = b >> 2 & 0x3ff; if (sc[2] > 640 || sc[3] > 480) die("scissor", a, b); break;
        case 0xf7: fill = b; break;
        case 0xfa: prim = b; break;
        case 0xf9: blend = b; break;
        case 0xfc: combine = (uint64_t)(a & 0xffffff) << 32 | b; break;
        case 0xf5: { int t = b >> 24 & 7; tile[t].fmt = a >> 21 & 7; tile[t].siz = a >> 19 & 3; tile[t].line = a >> 9 & 511; tile[t].addr = a & 511; tile[t].pal = b >> 20 & 15; break; }
        case 0xf2: { int t = b >> 24 & 7; tile[t].sl = a >> 12 & 4095; tile[t].tl = a & 4095; tile[t].sh = b >> 12 & 4095; tile[t].th = b & 4095; break; }
        case 0xf4: {
            int t = b >> 24 & 7, sl = a >> 14 & 1023, tl = a >> 2 & 1023, sh = b >> 14 & 1023, th = b >> 2 & 1023, by = timg_siz == 2 ? 2 : 1, n = (sh - sl + 1) * by;
            if (timg_siz != 1 && timg_siz != 2) die("load size", a, b);
            if (n > tile[t].line * 8) die("row longer than the tile's line", a, b);
            if (tile[t].addr * 8 + (th - tl + 1) * tile[t].line * 8 > ((om_h >> 14 & 3) ? 2048 : 4096)) die("texture memory overflow", a, b);
            for (int y = tl; y <= th; y++) for (int x = 0; x < n; x++) tmem[tile[t].addr * 8 + (y - tl) * tile[t].line * 8 + x] = ram[timg + (uint32_t)(y * timg_w * by + sl * by + x)];
            break; }
        case 0xf0: { int t = b >> 24 & 7, n = (int)(b >> 14 & 1023) + 1; for (int i = 0; i < n; i++) for (int k = 0; k < 8; k++) tmem[(tile[t].addr * 8 + i * 8 + k) & 4095] = ram[timg + (uint32_t)(i * 2 + (k & 1))]; break; }
        case 0xf6: {
            int x1 = a >> 14 & 1023, y1 = a >> 2 & 1023, x0 = b >> 14 & 1023, y0 = b >> 2 & 1023;
            if (!fill_mode()) die("rectangle outside fill mode", a, b);
            for (int y = y0; y <= y1 && y < sc[3]; y++) for (int x = x0; x <= x1 && x < sc[2]; x++) { put(x, y, (uint16_t)(x & 1 ? fill : fill >> 16)); }
            pixels -= (x1 - x0 + 1) * (y1 - y0 + 1) * .75; break; }
        case 0xe4: {
            int x1 = a >> 12 & 4095, y1 = a & 4095, x0 = b >> 12 & 4095, y0 = b & 4095, t = b >> 24 & 7;
            uint32_t h1 = r32(pc), st = r32(pc + 4), h2 = r32(pc + 8), dd = r32(pc + 12); pc += 16;
            if (h1 >> 24 != 0xe1 || h2 >> 24 != 0xf1) die("texture rectangle halves", h1, h2);
            if (om_h >> 20 & 3) die("texture rectangle outside 1-cycle mode", om_h, 0);
            for (int y = y0 >> 2; y < y1 >> 2 && y < sc[3]; y++) for (int x = x0 >> 2; x < x1 >> 2 && x < sc[2]; x++) {
                int s = (int16_t)(st >> 16) + (((x - (x0 >> 2)) * (int16_t)(dd >> 16)) >> 5), v = (int16_t)st + (((y - (y0 >> 2)) * (int16_t)dd) >> 5);
                uint32_t c = texel(t, s >> 5, v >> 5); int al = c & 255;
                if ((combine >> 52 & 15) == 1 && (combine >> 47 & 31) == 3) {          /* texture x primitive colour */
                    c = ((c >> 24) * (prim >> 24) / 255) << 24 | ((c >> 16 & 255) * (prim >> 16 & 255) / 255) << 16 | ((c >> 8 & 255) * (prim >> 8 & 255) / 255) << 8;
                    if (om_l & 0x4000) al = al * (int)(prim & 255) / 255;
                }
                if ((om_l & 3) == 1 && al < (int)(blend & 255)) continue;
                if (om_l & 0x4000) { if (!al) continue; uint32_t o = wide(get(x, y)); int r = 0; for (int k = 8; k < 32; k += 8) r |= (int)(((c >> k & 255) * (unsigned)al + (o >> k & 255) * (unsigned)(255 - al)) / 255) << k; c = (uint32_t)r; }
                put(x, y, (uint16_t)((c >> 27) << 11 | (c >> 19 & 31) << 6 | (c >> 11 & 31) << 1 | 1));
            }
            textured++; break; }
        case 0xe1: case 0xf1: die("stray half", a, b); break;
        case 0xd7: break;
        case 0xd9: geometry = (int)((geometry & (int)(a & 0xffffff)) | (int)b); break;
        case 0xdc: if ((a & 255) != 8) die("movemem", a, b); for (int i = 0; i < 3; i++) { vs[i] = s16at(phys(b) + (uint32_t)i * 2) / 4.0; vt[i] = s16at(phys(b) + 8 + (uint32_t)i * 2) / 4.0; } break;
        case 0xda: if (((a & 255) ^ 1) & 4) matrix(phys(b), proj); else matrix(phys(b), model); break;
        case 0x01: {
            int n = a >> 12 & 255, v0 = (int)(a >> 1 & 127) - n; if (v0 < 0 || v0 + n > 32) die("vertex buffer", a, b);
            for (int i = 0; i < n; i++) { uint32_t p = phys(b) + (uint32_t)i * 16; double v[4] = { s16at(p), s16at(p + 2), s16at(p + 4), 1 }, m[4] = { 0 }, o[4] = { 0 };
                for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) m[c] += v[r] * model[r][c];
                for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) o[c] += m[r] * proj[r][c];
                if (o[3] <= 0) die("behind the camera", a, b);
                vtx[v0 + i].x = vt[0] + o[0] / o[3] * vs[0]; vtx[v0 + i].y = vt[1] - o[1] / o[3] * vs[1]; vtx[v0 + i].z = o[2] / o[3]; vtx[v0 + i].c = r32(p + 12); }
            break; }
        case 0x05: {
            int i0 = (a >> 16 & 255) / 2, i1 = (a >> 8 & 255) / 2, i2 = (a & 255) / 2;
            double ax = vtx[i0].x, ay = vtx[i0].y, bx = vtx[i1].x, by = vtx[i1].y, cx = vtx[i2].x, cy = vtx[i2].y, ar = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
            if (fill_mode()) die("triangle in fill mode", 0, 0);
            if (ar >= 0 && geometry & 0x400) break;                 /* the screen's y points down */
            for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) { double px = x + .5, py = y + .5, w0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) / ar, w1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) / ar, w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                float z = (float)(w0 * vtx[i0].z + w1 * vtx[i1].z + w2 * vtx[i2].z); if (z >= zb[y * 640 + x]) continue; zb[y * 640 + x] = z;
                uint32_t c = vtx[i0].c; put(x, y, (uint16_t)((c >> 27) << 11 | (c >> 19 & 31) << 6 | (c >> 11 & 31) << 1 | 1)); }
            break; }
        default: die("unknown command", a, b);
        }
    }
done:;
    uint32_t shown = 0x600000;
#define PIXEL(x, y) wide((uint16_t)(ram[shown + (uint32_t)((y) * 640 + (x)) * 2] << 8 | ram[shown + (uint32_t)((y) * 640 + (x)) * 2 + 1]))
    if (!strcmp(argv[3], "bmp")) {
        f = fopen(argv[4], "wb"); uint8_t h[54] = { 'B', 'M' }; uint32_t v[] = { 54 + 640 * 480 * 3, 0, 54, 40, 640, 480, 1 | 24 << 16 }; memcpy(h + 2, v, sizeof v); fwrite(h, 1, 54, f);
        for (int y = 479; y >= 0; y--) for (int x = 0; x < 640; x++) { uint32_t c = PIXEL(x, y); uint8_t p[3] = { (uint8_t)(c >> 8), (uint8_t)(c >> 16), (uint8_t)(c >> 24) }; fwrite(p, 1, 3, f); }
        fclose(f); printf("%d commands, %.0f pixel times\n", commands, pixels); return 0;
    }
    f = fopen(argv[3], "rb"); fseek(f, atol(argv[4]) * 592L * 432 * 4, SEEK_SET);
    int bad = 0;
    for (int y = -24; y < 456; y++) for (int x = -24; x < 616; x++) {        /* the frame around it must be black */
        uint32_t want = 0; if (x >= 0 && x < 592 && y >= 0 && y < 432 && fread(&want, 4, 1, f) != 1) return 1;
        uint32_t c = PIXEL(x + 24, y + 24) >> 8, d = 0;
        for (int k = 0; k < 24; k += 8) d |= (uint32_t)((want >> k & 255) >> 3 != (c >> k & 255) >> 3);
        if (d && !bad++) printf("first difference at %d,%d: %06x, not %06x\n", x, y, c, want);
    }
    printf("%d different, %d commands, %d textures, %.0f pixel times\n", bad, commands, textured, pixels);
    return bad != 0;
}
