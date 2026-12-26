"""Plays games on the original's code and on the remake and compares every step.

Usage: python parity.py PROGRAM.EXE REPLAY [GAMES_PER_LEVEL] [FIRST_SEED] [LEVELS, e.g. 9,15]
A third of the games are played at random, a third by a simple player that aims (so that
levels get finished), a third with things moved to random places (for rare situations). REPLAY is the replay program (or "wsl|..." style command, parts split by |).
FIELD=592x471 in the environment plays only in that window size (that one is the Nintendo 64's).
Prints one line per level; exit code 1 if any step differs."""
import os, random, re, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
from oracle import Oracle

AIM = {'APPLE', 'RAT', 'TARGET', 'POT', 'CATAPULT1', 'CATAPULT2', 'RING', 'FLAME'}
SKIP = {'ARROW', 'ARROWBK', 'ARROWUP', 'ARROWDN', 'FARROW', 'GARROW', 'ANGEL', 'EYEBOLT', 'HARROW', 'TBOLT', 'TRIDENT', 'SHIELD', 'ROCK',
        'AXE', 'DBREATH', 'BUTTER1', 'FAIRY2', 'POPPED', 'POPPEDY'}

def play(job):
    exe, replay, level, seed = job
    r = random.Random(level * 100000 + seed)
    o, script, x = Oracle(exe), [], []
    def do(line): script.append(line); x.extend(o.do(line))
    w, h = tuple(map(int, os.environ['FIELD'].split('x'))) if 'FIELD' in os.environ else r.choice([(640, 480), (640, 480), (800, 600), (600, 400), (1024, 768), (592, 471)])
    step = r.choice([54925, 54925, 25000])
    per = 54925 / step
    aims = seed % 3 == 1
    moves = seed % 3 == 2
    do(f'init {w} {h} {r.randrange(65536)} {step}')
    if level: do(f'level {level} {r.choice([20, 60, 200] if aims else [0, 3, 40, 200])} {r.choice([2, 5, 5] if aims else [1, 2, 5, 5])} {r.randrange(4) > 0:d}')
    do('start'); do('step 2')
    for _ in range(60):
        do('rd'); do('ld')
        if aims:
            targets = [t for t in o.objects() if t[0] not in SKIP and t[1] < w - 10]
            t = r.choice(targets) if targets else None
            for _ in range(int(r.choice([40, 80]) * per)):
                do('step 1')
                if not t: break
                now = [q for q in o.objects() if q[0][:4] == t[0][:4]]
                if not now: break
                t = min(now, key=lambda q: abs(q[1] - t[1]) + abs(q[2] - t[2]))
                n, tx, ty, dx, dy, tw, th = t
                time = max(0, (tx + tw / 3 - 118) / (9 - min(dx, 0)))
                aim = ty + dy * time + th * {'CATA': .55, 'DRAG': .21, 'EYE1': .4, 'EYE2': .4, 'TARG': .47}.get(n[:4], .45) + seed % 7 - 3
                centre = o.s16(0x159e) + 70
                want = int(aim - 60 + 70)
                do(f'move 20 {want if abs(want - centre) > 5 else centre}')
                if abs(want - centre) <= 6 and o.r16(0x6fa) and r.random() < .7: break
        else:
            do(f'move {r.choice([20, 20, 20, 20, 200])} {r.randrange(0, h - 60)}')
            do(f'step {int(r.choice([1, 5, 8, 14, 25]) * per) + 1}')
        do('lu')
        if moves:
            for i in range(20):
                if r.random() < .3: do(f'put {i} {r.randrange(-60, w + 60)} {r.randrange(-60, h)}')
        do(f'step {int(r.choice([1, 3, 6, 12]) * per) + 1}')
        k = r.random()
        if k < .02:
            if o.r16(0x700) == 0 and o.r16(0x6fe) == 0:
                for c in ('key pause', 'ld', 'lu', 'step 3', 'key pause'): do(c)
        elif k < .025: do('key stop'); do('step 2'); do('key new'); do('start')
        if o.r16(0x700) or r.random() < .05: do('start')
        if o.r16(0x6fe) and r.random() < .5: do('key new'); do('start')
    do('step 300'); do('start'); do('step 100')
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, 's.txt')
        open(p, 'w', newline='\n').write('\n'.join(script) + '\n')
        if replay.startswith('wsl'): p = '/mnt/' + p[0].lower() + p[2:].replace('\\', '/')
        b = subprocess.run(replay.split('|') + [p], capture_output=True, text=True)
    y = b.stdout.splitlines()
    seen = set(re.findall(r'\[(\w+)\]', ' '.join(x)))
    won = sum(1 for a, c in zip(x, x[1:]) if re.search(r' O\d1', c) and re.search(r' O\d0', a))
    msg = ''
    for n, (s, t) in enumerate(zip(x, y)):
        if s != t: msg = f'step {n}\n  original {s}\n  remake   {t}'; break
    if not msg and (len(x) != len(y) or b.returncode): msg = f'lengths {len(x)} {len(y)} exit {b.returncode} {b.stderr[:300]}'
    if msg and os.environ.get('KEEP'): open(os.environ['KEEP'], 'w').write('\n'.join(script) + '\n')
    return level, seed, len(x), msg, seen, won

if __name__ == '__main__':
    exe = os.path.abspath(sys.argv[1])
    replay = sys.argv[2] if '|' in sys.argv[2] else os.path.abspath(sys.argv[2])
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    first = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    levels = [int(v) for v in sys.argv[5].split(',')] if len(sys.argv) > 5 else range(0, 23)
    jobs = [(exe, replay, lv, s) for lv in levels for s in range(first, first + n)]
    bad, total, res = 0, 0, {}
    with ProcessPoolExecutor(max(1, (os.cpu_count() or 4) // 2)) as ex:
        for lv, seed, steps, msg, seen, won in ex.map(play, jobs):
            q = res.setdefault(lv, [0, 0, set(), 0]); q[0] += steps; q[2] |= seen; q[3] += won; total += steps
            if msg:
                bad += 1; q[1] += 1
                if q[1] == 1: print(f'level {lv} game {seed} DIFFERS at {msg}')
    for lv, q in sorted(res.items()):
        print(f'from level {lv:2}: {q[0]:6} steps, {q[1]} games differ, {q[3]} levels finished, saw {" ".join(sorted(q[2]))}')
    print(f'{len(jobs)} games, {total} steps compared, {bad} games differ')
    sys.exit(bad > 0)
