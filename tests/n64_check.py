"""Runs the Nintendo 64 build's own machine code on an emulated MIPS processor and its display lists in
tests/rdp.c, and compares every pixel with the Windows build playing the same input.
Usage: python tests/n64_check.py ELF RDP SCENES_PROGRAM [FIRST LAST | logo FOLDER]"""
import os, re, struct, subprocess, sys, tempfile
from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_BIG_ENDIAN, UcError
from unicorn.mips_const import *
elf, rdp, scenes = map(os.path.abspath, sys.argv[1:4])
d = open(elf, 'rb').read()
u32, u16 = (lambda o: struct.unpack_from('>I', d, o)[0]), (lambda o: struct.unpack_from('>H', d, o)[0])
uc = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_BIG_ENDIAN)
uc.mem_map(0, 0x800000)
for i in range(u16(44)):
    p = u32(28) + i * 32
    if u32(p) == 1: uc.mem_write(u32(p + 8) & 0x7fffff, d[u32(p + 4):u32(p + 4) + u32(p + 16)])
sec = [struct.unpack_from('>10I', d, u32(32) + i * 40) for i in range(u16(48))]
syms = {}
for s in sec:
    if s[1] == 2:
        names = sec[s[6]][4]
        for o in range(s[4], s[4] + s[5], 16):
            n, v = struct.unpack_from('>II', d, o); e = d.index(b'\0', names + n); syms[d[names + n:e].decode()] = v
uc.reg_write(UC_MIPS_REG_CP0_STATUS, uc.reg_read(UC_MIPS_REG_CP0_STATUS) | 1 << 29)      # floating point on
def call(name, *args):
    uc.reg_write(UC_MIPS_REG_SP, 0x804f0000); uc.reg_write(UC_MIPS_REG_RA, 0x80000100)
    for r, a in zip((UC_MIPS_REG_A0, UC_MIPS_REG_A1), args): uc.reg_write(r, a)
    try: uc.emu_start(syms[name], 0x80000100)
    except UcError as e: sys.exit(f'{name}{args}: {e} at {uc.reg_read(UC_MIPS_REG_PC):08x}')
    return uc.reg_read(UC_MIPS_REG_V0)
def draw(*args):
    with open(ram, 'wb') as f: f.write(uc.mem_read(0, 0x800000))
    r = subprocess.run([rdp, ram, f'{syms["test_list"]:x}', *map(str, args)], capture_output=True, text=True)
    return r.returncode, r.stdout.strip()
with tempfile.TemporaryDirectory() as tmp:
    ram, want = os.path.join(tmp, 'ram'), os.path.join(tmp, 'want')
    if sys.argv[4] == 'logo':
        for k in (10, 60, 110, 200):
            call('test_logo', k); print(k, draw('bmp', os.path.join(sys.argv[5], f'logo{k:03}.bmp'))[1])
        for n, k in ((0, 0), (1, 2), (4, 1), (12, 2), (17, 3), (25, 2)):
            call('test_scene', n, 0); [call('test_scene', n, j) for j in range(1, k + 1)]; draw('bmp', os.path.join(sys.argv[5], f'n64_{n:02}.bmp'))
        sys.exit()
    first, last = int(sys.argv[4]), int(sys.argv[5])
    subprocess.run([scenes, want, str(first), str(last)], check=True)
    bad = longest = most = 0
    for n in range(first, last + 1):
        for k in range(8):
            size = call('test_scene', n, k)
            code, text = draw(want, (n - first) * 8 + k)
            if code: bad += 1; print(f'scene {n} picture {k}: {text}')
            else: longest = max(longest, size); most = max(most, int(re.search(r'(\d+) pixel', text)[1]))
    print(f'scenes {first}-{last}: {bad} of {(last - first + 1) * 8} pictures differ; longest list {longest} commands, most drawing {most} pixel times ({most / 62500:.1f} ms at full speed)')
    sys.exit(bad != 0)
