"""Turns the old remake's logo (old-remake/logo.h, sp_nintendologo.*, sp_sixtyfour.*) into src/n64/logo_data.h.

What was wrong with the old one: the normals were drawn as if they were colours, one corner was shared by
faces that need different colours, and gSPPerspNormalize was missing. Here every face has its own three
corners and one plain colour: blue and green outer sides, red insides, yellow tips.
Usage: python tools/make_logo.py (from the repository's folder)"""
import math, re
from collections import Counter
src = open('old-remake/logo.h').read()
V = [tuple(int(x, 0) for x in m.split(',')) for m in re.findall(r'\{ ([-\d, x a-f]+) \}', src)]
slot, T = [None] * 32, []
for m in re.finditer(r'gsSPVertex\(&logoVertices\[(\d+)\], (\d+), (\d+)\)|gsSP1Triangle\((\d+), (\d+), (\d+)', src):
    g = m.groups()
    if g[0]:
        a, n, d = map(int, g[:3])
        for i in range(n): slot[d + i] = a + i
    else: T.append([V[slot[int(x)]][:3] for x in g[3:]])
BLUE, GREEN, RED, YELLOW = (1, 29, 169), (6, 147, 48), (254, 32, 21), (255, 192, 1)
lo, hi = [min(v[i] for v in V) for i in range(3)], [max(v[i] for v in V) for i in range(3)]
faces, used = [], Counter()
for A, B, C in T:
    u, v = [B[k] - A[k] for k in range(3)], [C[k] - A[k] for k in range(3)]
    n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    size = math.sqrt(sum(x * x for x in n))
    if size == 0: continue                               # the old mesh has a few flat ones
    n = [x / size for x in n]
    flat = lambda i, at: all(abs(p[i] - at) <= 1 for p in (A, B, C))
    if abs(n[1]) > .95 and (flat(1, lo[1]) or flat(1, hi[1])): c = YELLOW
    elif abs(n[0]) > .95 and (flat(0, lo[0]) or flat(0, hi[0])): c = BLUE
    elif abs(n[2]) > .95 and (flat(2, lo[2]) or flat(2, hi[2])): c = GREEN
    else: c = RED
    used[c] += 1
    faces.append((A, B, C, c))
mid = [(lo[i] + hi[i]) // 2 for i in range(3)]
def image(name):
    h, t = open(f'old-remake/sp_{name}.h').read(), open(f'old-remake/sp_{name}.c').read()
    w, H, iw = (int(re.search(rf'\b{name}{k}\s+(\d+)', h).group(1)) for k in ('TRUEIMAGEW', 'TRUEIMAGEH', 'IMAGEW'))
    blocks = [[int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]{4}\b', b)] for b in re.findall(r'_sp\[\]\s*=\s*\{(.*?)\};', t, re.S)]
    pad = (w + 3) // 4 * 4
    rows = [[blocks[y // 32 * (iw // 32) + x // 32][y % 32 * 32 + x % 32] if x < w else 0 for x in range(pad)] for y in range(H)]
    return w, pad, H, rows
with open('src/n64/logo_data.h', 'w', newline='\n') as f:
    f.write('/* made by tools/make_logo.py from the old remake\'s logo: every face has its own corners and colour */\n')
    f.write(f'enum {{ LOGO_FACES = {len(faces)} }};\nstatic Vtx logo_vertices[LOGO_FACES * 3] __attribute__((aligned(16))) = {{\n')
    for *pts, c in faces:
        for p in pts:
            x, y, z = (p[i] - mid[i] for i in range(3))
            f.write(f'  {{{{ {{{x}, {y}, {z}}}, 0, {{0, 0}}, {{{c[0]}, {c[1]}, {c[2]}, 255}} }}}},\n')
    f.write('};\n')
    for name in ('nintendologo', 'sixtyfour'):
        w, pad, h, rows = image(name)
        f.write(f'enum {{ {name}_w = {w}, {name}_pad = {pad}, {name}_h = {h} }};\nstatic const u16 {name}[] __attribute__((aligned(16))) = {{\n')
        for r in rows: f.write('  ' + ','.join(f'0x{x:04x}' for x in r) + ',\n')
        f.write('};\n')
print(len(faces), 'faces', dict(used), 'of', len(T))
