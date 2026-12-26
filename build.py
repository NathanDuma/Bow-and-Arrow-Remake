"""Builds Bow and Arrow for Windows (dist/Bow and Arrow.exe) and the Nintendo 64 (dist/BowAndArrow.z64).

  python build.py            both          python build.py windows | n64 | test
  python build.py --original FOLDER        where B&ARROW.EXE and B&AMUSIC.DLL are (default ../original/ARROW)

Needs: Windows, MSYS2's UCRT64 gcc with SDL2; for the N64 also WSL Ubuntu with the Modern SDK;
for the tests also "pip install unicorn"."""
import glob, os, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
os.chdir(os.path.dirname(os.path.abspath(__file__)))
args = sys.argv[1:]
original = '../original/ARROW'
if '--original' in args:
    i = args.index('--original'); original = args[i + 1]; del args[i:i + 2]
what = args or ['windows', 'n64']
if os.path.isdir('C:/msys64/ucrt64/bin'): os.environ['PATH'] = 'C:\\msys64\\ucrt64\\bin;' + os.environ['PATH']
exe = os.path.join(original, 'B&ARROW.EXE')

def run(name, cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lines = r.stdout.strip().splitlines()
    if r.returncode: raise SystemExit(f'{name} FAILED\n' + '\n'.join(lines[-30:]))
    print(f'{name}: {lines[-1][:170] if lines else "ok"}', flush=True)

def together(jobs):
    with ThreadPoolExecutor(6) as pool: list(pool.map(lambda j: run(*j), jobs))

for d in ('build/assets', 'build/tests', 'build/screens', 'dist'): os.makedirs(d, exist_ok=True)
run('pictures, texts, tunes', [sys.executable, 'tools/build_assets.py', original, 'build/assets'])
CORE = 'src/core/game.c'
APP = [CORE, 'src/app/app.c', 'src/app/synth.c', 'src/win/soft_gfx.c', 'build/assets/assets_gen.c', 'src/app/assets.S', '-Isrc/app', '-Wa,-Ibuild/assets']
WARN = ['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror']
CHECKED = WARN + ['-O1', '-g', '-fsanitize=undefined', '-fsanitize-undefined-trap-on-error']
n64 = ['wsl', '-d', 'Ubuntu', '--cd', os.getcwd(), '--', 'bash', '-lc']
jobs = []
if 'windows' in what or 'test' in what:
    sdl = subprocess.run(['pkg-config', '--cflags', '--libs', '--static', 'sdl2'], capture_output=True, text=True, check=True).stdout.split()
    jobs.append(('Windows', WARN + ['-O2', '-s', '-o', 'dist/Bow and Arrow.exe', 'src/win/main.c', *APP, *sdl, '-static', '-mwindows']))
if 'n64' in what or 'test' in what:
    jobs.append(('Nintendo 64', n64 + ['make -s -j8 -f src/n64/bow.mk dist/BowAndArrow.z64 build/n64/check.elf' + ' 2>&1']))
if 'test' in what:
    jobs += [('replay', CHECKED + ['-o', 'build/tests/replay.exe', 'tests/replay.c', CORE]),
             ('stuck', WARN + ['-O2', '-o', 'build/tests/stuck.exe', 'tests/stuck.c', CORE]),
             ('screens', CHECKED + ['-o', 'build/tests/screens.exe', 'tests/screens.c', *APP]),
             ('scenes', WARN + ['-O2', '-o', 'build/tests/scenes.exe', 'tests/scenes.c', *APP]),
             ('rdp', WARN + ['-O2', '-o', 'build/tests/rdp.exe', 'tests/rdp.c', '-lm'])]
together(jobs)
if 'test' in what:
    check = [sys.executable, 'tests/n64_check.py', 'build/n64/check.elf', 'build/tests/rdp.exe', 'build/tests/scenes.exe']
    together([('screens and menus', [os.path.abspath('build/tests/screens.exe'), 'build/screens']),
              ('levels always end', [os.path.abspath('build/tests/stuck.exe')]),
              ('Windows program', [os.path.abspath('dist/Bow and Arrow.exe'), '--test', '120']),
              *[(f'N64 pictures {a}-{b}', check + [str(a), str(b)]) for a, b in ((0, 6), (7, 13), (14, 19), (20, 25))]])
    # the original's machine code against the remake; its own processes already use every core
    run('parity with the original', [sys.executable, 'tests/parity.py', exe, 'build/tests/replay.exe', '3', '0'])
