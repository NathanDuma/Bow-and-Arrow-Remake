"""Extract every BITMAP resource of a 16-bit (NE) program to PNG, plus a contact sheet.
Usage: python -I extract_bitmaps.py PROGRAM.EXE OUTPUT_FOLDER"""
import os, struct, sys, zlib

d = open(sys.argv[1], 'rb').read()
out = sys.argv[2]
os.makedirs(out, exist_ok=True)
u16 = lambda o: struct.unpack_from('<H', d, o)[0]

def png(path, w, h, rows):
    ch = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
    raw = b''.join(b'\0' + bytes(r) for r in rows)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
                           + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))

ne = u16(0x3c)
rt = ne + u16(ne + 0x24)
shift = u16(rt)
o = rt + 2
pics = []
while u16(o):
    kind, n = u16(o), u16(o + 2)
    o += 8
    for _ in range(n):
        off, ident = u16(o) << shift, u16(o + 6)
        o += 12
        if kind != 0x8002:
            continue
        name = d[rt + ident + 1:rt + ident + 1 + d[rt + ident]].decode('ascii')
        hs, w, h, _, bpp, comp = struct.unpack_from('<IiiHHI', d, off)
        assert bpp == 4 and comp == 0, name
        pal = [(d[off + hs + 4 * i + 2], d[off + hs + 4 * i + 1], d[off + hs + 4 * i]) for i in range(16)]
        base, stride = off + hs + 64, (w * 4 + 31) // 32 * 4
        px = [[pal[d[base + (h - 1 - y) * stride + x // 2] >> (0 if x & 1 else 4) & 15] for x in range(w)] for y in range(h)]
        png(os.path.join(out, name + '.png'), w, h, [[v for p in r for v in p] for r in px])
        pics.append((name, w, h, px))
W = 1200
x = y = line = 4
sheet, place = [], []
x, y, line = 4, 4, 0
for name, w, h, px in pics:
    if x + w + 4 > W:
        x, y, line = 4, y + line + 4, 0
    place.append((x, y, w, h, px))
    x += w + 4
    line = max(line, h)
H = y + line + 4
sheet = [[255] * (W * 3) for _ in range(H)]
for x, y, w, h, px in place:
    for j in range(h):
        sheet[y + j][x * 3:(x + w) * 3] = [v for p in px[j] for v in p]
png(os.path.join(out, '_sheet.png'), W, H, sheet)
print(len(pics), 'bitmaps;', sum(((w + 15) // 16 * 8) * h for _, w, h, _ in pics), 'bytes as 4-bit N64 textures')
