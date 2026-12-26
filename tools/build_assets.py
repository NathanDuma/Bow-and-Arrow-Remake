"""Builds the game's data from the player's own copy of the original (nothing of it is in this repository).

Usage: python build_assets.py FOLDER_WITH_B&ARROW.EXE OUTPUT_FOLDER
Writes assets.bin (pictures and letters, 4 bits a pixel) and assets_gen.c (tables, texts, tunes).
The letters are drawn by Windows with the two fonts the original asks for, so this step needs Windows."""
import ctypes, hashlib, os, struct, sys
from ctypes import wintypes
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 're'))
from ne_load import NE

src, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
exe, dll = NE(os.path.join(src, 'B&ARROW.EXE')), NE(os.path.join(src, 'B&AMUSIC.DLL'))
if not hashlib.sha256(exe.d).hexdigest().startswith('ede4b944'):
    sys.exit('This is not B&ARROW.EXE version 1.03 Unabridged.')
d = exe.d
u16 = lambda o: struct.unpack_from('<H', d, o)[0]

rt = exe.ne + u16(exe.ne + 0x24); shift = u16(rt); o = rt + 2
pics, texts = [], {}
while u16(o):
    kind, n = u16(o), u16(o + 2); o += 8
    for _ in range(n):
        p, ident = u16(o) << shift, u16(o + 6); o += 12
        if kind == 0x8002:
            name = d[rt + ident + 1:rt + ident + 1 + d[rt + ident]].decode()
            w, h = struct.unpack_from('<ii', d, p + 4)
            stride = (w * 4 + 31) // 32 * 4
            px = [[d[p + 104 + (h - 1 - y) * stride + x // 2] >> (0 if x & 1 else 4) & 15 for x in range(w)] for y in range(h)]
            pics.append((name, w, h, px))
        elif kind == 0x8006:
            for j in range(16):
                t = d[p + 1:p + 1 + d[p]]; p += 1 + d[p]
                if t: texts[((ident & 0x7fff) - 1) * 16 + j] = t

# before writing on it, the original floods the scroll's paper with a yellow brush, up to the black
# outline (ShowScroll, 1000:6700: GDI FloodFill from 100,100), which covers the picture's own dots
for name, w, h, px in pics:
    if name == 'SCROLL':
        todo, seen = [(100, 100)], set()
        while todo:
            x, y = todo.pop()
            if 0 <= x < w and 0 <= y < h and (x, y) not in seen and px[y][x] != 0:
                seen.add((x, y)); px[y][x] = 11
                todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
        assert 20000 < len(seen) < 60000 and px[0][0] == 2, 'the paper leaked'

blob = bytearray()
def store(rows, w):                                    # rows padded to 8 bytes, as the N64 wants them
    at, pad = len(blob), (w + 15) // 16 * 16
    for r in rows:
        r = list(r) + [0] * (pad - len(r))
        blob.extend(r[i] << 4 | r[i + 1] for i in range(0, pad, 2))
    return at
offsets = [0] + [store(px, w) for _, w, h, px in pics]

# --- letters ---
gdi = ctypes.windll.gdi32
for f, res, args in (('CreateCompatibleDC', wintypes.HDC, [wintypes.HDC]), ('GetStockObject', wintypes.HANDLE, [ctypes.c_int]),
                     ('SelectObject', wintypes.HANDLE, [wintypes.HDC, wintypes.HANDLE]),
                     ('CreateFontW', wintypes.HANDLE, [ctypes.c_int] * 5 + [wintypes.DWORD] * 8 + [wintypes.LPCWSTR]),
                     ('CreateDIBSection', wintypes.HANDLE, [wintypes.HDC, ctypes.c_void_p, wintypes.UINT, ctypes.POINTER(ctypes.c_void_p), wintypes.HANDLE, wintypes.DWORD]),
                     ('TextOutA', wintypes.BOOL, [wintypes.HDC, ctypes.c_int, ctypes.c_int, ctypes.c_char_p, ctypes.c_int]),
                     ('SetTextColor', wintypes.DWORD, [wintypes.HDC, wintypes.DWORD]), ('SetBkColor', wintypes.DWORD, [wintypes.HDC, wintypes.DWORD]),
                     ('GetTextExtentPoint32A', wintypes.BOOL, [wintypes.HDC, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(wintypes.SIZE)])):
    getattr(gdi, f).restype, getattr(gdi, f).argtypes = res, args
codes = list(range(32, 127)) + [0xa9]
def font(handle):
    dc = gdi.CreateCompatibleDC(None)
    bits = ctypes.c_void_p()
    bmp = gdi.CreateDIBSection(dc, struct.pack('<IiiHHIIiiII', 40, 32, -32, 1, 32, 0, 0, 0, 0, 0, 0), 0, ctypes.byref(bits), None, 0)
    gdi.SelectObject(dc, bmp); gdi.SelectObject(dc, handle)
    gdi.SetTextColor(dc, 0xffffff); gdi.SetBkColor(dc, 0)
    rows, starts, widths, height = None, [], [], 0
    for c in codes:
        ch, size = bytes([c]), wintypes.SIZE()
        gdi.GetTextExtentPoint32A(dc, ch, 1, ctypes.byref(size))
        ctypes.memset(bits, 0, 32 * 32 * 4)
        gdi.TextOutA(dc, 0, 0, ch, 1); gdi.GdiFlush()
        raw = ctypes.string_at(bits, 32 * 32 * 4)
        height = size.cy
        rows = rows or [[] for _ in range(height)]
        starts.append(len(rows[0])); widths.append(size.cx)
        for y in range(height): rows[y] += [15 if raw[(y * 32 + x) * 4] > 127 else 0 for x in range(size.cx)]
    assert len(rows[0]) < 1008, 'too wide for one N64 texture row'
    return store(rows, len(rows[0])), len(rows[0]), height, starts, widths
fonts = [font(gdi.GetStockObject(13)),                 # "System": the status panel
         font(gdi.CreateFontW(-13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0x22, 'MS Sans Serif'))]   # "Helv", 10 points: the scroll

# --- tunes (B&AMUSIC.DLL): pairs, notes (number, 1/length) and effects (Hz, length) ---
mus = bytes(dll.segs[1])
def pairs(at):
    r = []
    while struct.unpack_from('<h', mus, at)[0] != -1: r.append(struct.unpack_from('<hh', mus, at)); at += 4
    return r
MUSIC = {1: 0x4fe, 9: 0x4fe, 2: 0x200, 3: 0x4ac, 4: 0x78, 17: 0x78, 5: 0x26, 10: 0x26, 16: 0x26, 21: 0x26, 6: 0x3cc, 19: 0x3cc, 7: 0x42e, 20: 0x42e,
         8: 0x24e, 13: 0x24e, 22: 0x24e, 12: 0x2c8, 14: 0xea, 15: 0x1ae, 18: 0x14c, 50: 0x33a, 60: 0x10}      # others: 0x200
SOUND = {1: 0x5a4, 2: 0x5c6, 3: 0x6a4, 4: 0x67e, 6: 0x612, 7: 0x588, 8: 0x596, 9: 0x582, 10: 0x578, 11: 0x648}
tone, at_of = [], {}
for a in sorted(set(MUSIC.values()) | set(SOUND.values())):
    at_of[a] = len(tone); tone += pairs(a) + [(-1, 0)]

def cstr(t):
    return '"' + ''.join('\\n' if c == 10 else '\\' + chr(c) if c in b'"\\' else chr(c) if 32 <= c < 127 else f'\\{c:03o}' for c in t if c != 13) + '"'
nums = lambda v: ', '.join(str(x) for x in v)
with open(os.path.join(out, 'assets_gen.c'), 'w', newline='\n') as f:
    f.write('/* made by tools/build_assets.py from the original game: do not publish */\n#include "assets.h"\n')
    f.write(f'const uint32_t sprite_offset[{len(offsets)}] = {{ {nums(offsets)} }};\n')
    f.write('const Font fonts[2] = {\n')
    for at, w, h, starts, widths in fonts:
        f.write(f'  {{ {at}, {w}, {h}, {{ {nums(starts)} }}, {{ {nums(widths)} }} }},\n')
    f.write('};\nconst char *const texts[100] = {\n')
    for k, t in sorted(texts.items()): f.write(f'  [{k}] = {cstr(t)},\n')
    f.write(f'}};\nconst int16_t tones[][2] = {{ {", ".join(f"{{{a},{b}}}" for a, b in tone)} }};\n')
    f.write(f'const uint16_t music_at[64] = {{ {nums(at_of[MUSIC.get(i, 0x200)] for i in range(64))} }};\n')
    f.write(f'const int16_t sound_at[16] = {{ {nums(at_of[SOUND[i]] if i in SOUND else -1 for i in range(16))} }};\n')
open(os.path.join(out, 'assets.bin'), 'wb').write(blob)
print(f'{len(pics)} pictures, {len(texts)} texts, {len(tone)} notes, {len(blob)} bytes')
