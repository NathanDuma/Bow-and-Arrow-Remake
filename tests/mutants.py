"""Checks the parity test itself: plants one small mistake at a time in the game core and
expects the comparison with the original to notice. Usage: python mutants.py PROGRAM.EXE GCC"""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
here = os.path.dirname(os.path.abspath(__file__)); core = os.path.join(here, '..', 'src', 'core')
M = [  # (level, correct, wrong[, games when the case is rare])
 (1, 'o->y + 5 < ay && ay < o->y + o->h - 0x13) {\n            o->dy = 5;\n', 'o->y + 6 < ay && ay < o->y + o->h - 0x13) {\n            o->dy = 5;\n'),
 (2, 'g->obj[i].score = -400', 'g->obj[i].score = -399'),
 (3, 'if (o->score < 0) o->score = 0;', ''),
 (4, 'o->bounds.left = (int16_t)(o->x - 4); o->sprite = g->dead;\n            fall(g, j); arrow_gone(g, i); sound(g, 3);', 'o->bounds.left = (int16_t)(o->x - 5); o->sprite = g->dead;\n            fall(g, j); arrow_gone(g, i); sound(g, 3);'),
 (5, 'row < 29', 'row < 28', 40),
 (7, 'g->score -= 200', 'g->score -= 201'),
 (9, 'r->y -= 6', 'r->y -= 5'),
 (11, 'if (o->sprite == g->a) { arrow_gone(g, i); return; }', ''),
 (12, 'o->x - 0x3c, o->y, g->b, -13', 'o->x - 0x3c, o->y, g->b, -12'),
 (13, 'o->w = sprite_w[g->b];', ''),
 (14, 'slow_down(&dx, &dy, 0x52)', 'slow_down(&dx, &dy, 0x4a)', 40),
 (20, 'dy = 8; dx', 'dy = -8; dx'),
 (15, 'ay < o->y + 0x1d) {', 'ay < o->y + 0x1e) {', 80),
 (17, 'o->dx = -1; o->dy = 0;', 'o->dx = -1;'),
 (18, 'rnd(g) / 0x15 + 500', 'rnd(g) / 0x15 + 440'),
 (19, 'o->bounds.bottom = (int16_t)(o->y + 100)', 'o->bounds.bottom = (int16_t)(o->y + 99)'),
 (20, 'o->x - 4 * o->dx', 'o->x + 4 * o->dx'),
 (21, 'through_ring && (near || centre)', 'through_ring && centre'),
 (22, 'g->boss_beat > 2', 'g->boss_beat > 3'),
 (22, 'speed = 5;', 'speed = 4;'),
]
def run(k):
    level, old, new, games = (*M[k], 6)[:4]
    src = open(os.path.join(core, 'game.c')).read()
    assert src.count(old) >= 1, old
    with tempfile.TemporaryDirectory() as d:
        for n in ('game.h', 'sprites.inc'): open(os.path.join(d, n), 'w').write(open(os.path.join(core, n)).read())
        open(os.path.join(d, 'game.c'), 'w').write(src.replace(old, new, 1))
        rep = open(os.path.join(here, 'replay.c')).read().replace('../src/core/game.h', 'game.h')
        open(os.path.join(d, 'replay.c'), 'w').write(rep)
        exe = os.path.join(d, 'replay.exe')
        subprocess.run([sys.argv[2], '-O1', '-o', exe, os.path.join(d, 'replay.c'), os.path.join(d, 'game.c')], check=True)
        r = subprocess.run([sys.executable, os.path.join(here, 'parity.py'), sys.argv[1], exe, str(games), '1', str(level)], capture_output=True, text=True)
    return level, new.strip().split('\n')[0], r.returncode == 1 and 'DIFFERS at step' in r.stdout
with ThreadPoolExecutor(3) as ex: res = list(ex.map(run, range(len(M))))
for level, what, ok in res: print('caught' if ok else 'MISSED', f'level {level}: {what}')
sys.exit(not all(r[2] for r in res))
