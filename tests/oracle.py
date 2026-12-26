"""The oracle: runs the ORIGINAL B&ARROW.EXE machine code in an emulated 16-bit CPU.

Windows itself is replaced by small stand-ins, so time, mouse and random numbers are fully
under our control. After every step the complete game state is written out as one text line.
The remake (tests/replay.c) reads the same script and writes the same lines.

Usage: python oracle.py PROGRAM.EXE SCRIPT > trace.txt

Script lines:
  init W H SEED STEP_US   screen size, random seed, microseconds per timer step
  level N ARROWS LIVES DOVE   put the game on the scroll before level N
  start                   any key: begin the level shown on the scroll
  move X Y | ld | lu | rd     mouse move, left down, left up, right down (field coordinates)
  key NAME                pause / stop / new
  put I X Y               place object I somewhere else (to reach rare situations)
  step N                  run N timer steps
"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 're'))
from ne_load import NE
from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import *

CODE, CRT, DATA, STUB, STOP = 0x1000, 0x2000, 0x3000, 0x5000, 0x6000
FRAME, GAME = 0x101, 0x102

# ordinal: (name, bytes of arguments)
API = {
 'KERNEL': {1: ('FatalExit', 2), 3: ('GetVersion', 0), 5: ('LocalAlloc', 4), 23: ('LockSegment', 2), 24: ('UnlockSegment', 2),
   30: ('WaitEvent', 2), 49: ('GetModuleFileName', 8), 51: ('MakeProcInstance', 6), 52: ('FreeProcInstance', 4),
   81: ('lclose', 2), 82: ('lread', 8), 83: ('lcreat', 6), 84: ('llseek', 8), 85: ('lopen', 6), 86: ('lwrite', 8), 102: ('Dos3Call', 0)},
 'GDI': {2: ('SetBkMode', 4), 19: ('LineTo', 6), 20: ('MoveTo', 6), 25: ('FloodFill', 10), 33: ('TextOut', 12), 34: ('BitBlt', 20),
   45: ('SelectObject', 4), 51: ('CreateCompatibleBitmap', 6), 52: ('CreateCompatibleDC', 2), 57: ('CreateFontIndirect', 4),
   66: ('CreateSolidBrush', 4), 68: ('DeleteDC', 2), 69: ('DeleteObject', 2), 80: ('GetDeviceCaps', 4), 82: ('GetObject', 8),
   87: ('GetStockObject', 2), 91: ('GetTextExtent', 8), 128: ('MulDiv', 6)},
 'USER': {1: ('MessageBox', 12), 5: ('InitApp', 2), 6: ('PostQuitMessage', 2), 10: ('SetTimer', 10), 12: ('KillTimer', 4), 17: ('GetCursorPos', 4),
   18: ('SetCapture', 2), 19: ('ReleaseCapture', 0), 28: ('ClientToScreen', 6), 29: ('ScreenToClient', 6), 32: ('GetWindowRect', 6),
   39: ('BeginPaint', 6), 40: ('EndPaint', 6), 41: ('CreateWindow', 30), 42: ('ShowWindow', 4), 45: ('BringWindowToTop', 2),
   50: ('FindWindow', 8), 53: ('DestroyWindow', 2), 56: ('MoveWindow', 12), 57: ('RegisterClass', 4), 62: ('SetScrollPos', 8),
   63: ('GetScrollPos', 4), 64: ('SetScrollRange', 10), 66: ('GetDC', 2), 68: ('ReleaseDC', 4), 70: ('SetCursorPos', 4), 81: ('FillRect', 8),
   85: ('DrawText', 14), 87: ('DialogBox', 12), 88: ('EndDialog', 4), 91: ('GetDlgItem', 4), 107: ('DefWindowProc', 10), 108: ('GetMessage', 10),
   110: ('PostMessage', 10), 111: ('SendMessage', 10), 113: ('TranslateMessage', 4), 114: ('DispatchMessage', 4), 124: ('UpdateWindow', 2),
   125: ('InvalidateRect', 8), 150: ('LoadMenu', 6), 154: ('CheckMenuItem', 6), 155: ('EnableMenuItem', 6), 157: ('GetMenu', 2),
   158: ('SetMenu', 4), 159: ('GetSubMenu', 4), 161: ('GetMenuString', 12), 171: ('WinHelp', 12), 173: ('LoadCursor', 6), 174: ('LoadIcon', 6),
   175: ('LoadBitmap', 6), 176: ('LoadString', 10), 177: ('LoadAccelerators', 6), 178: ('TranslateAccelerator', 8), 179: ('GetSystemMetrics', 2),
   232: ('SetWindowPos', 14), 286: ('GetDesktopWindow', 0), 414: ('ModifyMenu', 12)},
 'SOUND': {2: ('CloseSound', 0), 13: ('CountVoiceNotes', 2)},
 'B&AMUSIC': {1: ('PlayMusic', 2), 5: ('PlaySound', 2), 6: ('WhiteNoise', 2)},
}

class Oracle:
    def __init__(self, exe):
        self.ne = ne = NE(exe)
        self.uc = uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x110000)
        self.calls, self.stub = [], {}
        paras = {1: CODE, 2: CRT, 3: DATA}
        for s, body in enumerate(ne.segs):
            for kind, f, chain, t in ne.relocs[s]:
                if f & 3 == 3:
                    continue                      # floating point: the file already holds real 8087 code
                if f & 3 == 0:
                    seg, off = paras[t[0]], t[1]
                else:
                    if t not in self.stub:
                        self.stub[t] = len(self.calls) * 4
                        self.calls.append(t)
                    seg, off = STUB, self.stub[t]
                    if t[0] == 'KERNEL' and t[1] in (113, 114): off = {113: 12, 114: 0x1000}[t[1]]
                for o in chain:
                    if kind == 3: struct.pack_into('<HH', body, o, off, seg)
                    elif kind == 2: struct.pack_into('<H', body, o, seg)
                    elif kind == 5: struct.pack_into('<H', body, o, off)
                    else: raise SystemExit(f'relocation kind {kind}')
            uc.mem_write(paras[s + 1] << 4, bytes(body))
        uc.mem_write(STUB << 4, b'\xcb' * 0x1000)
        self.w16(0x10, 1, CRT)                   # C runtime: make DOS calls through Windows, not INT 21h
        uc.hook_add(UC_HOOK_CODE, self.on_stub, begin=STUB << 4, end=(STUB << 4) + 0xfff)
        self.names, self.sizes = self.bitmaps()
        self.handles, self.next = {}, 0x400
        self.timers, self.posted, self.cursor, self.now = {}, [], [0, 0], 0
        self.file, self.pos = bytearray(120), 0
        self.log, self.cw = [], 0

    def bitmaps(self):
        d = self.ne.d; u16 = lambda o: struct.unpack_from('<H', d, o)[0]
        rt = self.ne.ne + u16(self.ne.ne + 0x24); sh = u16(rt); o = rt + 2; names, sizes = [None], {}
        while u16(o):
            k, n = u16(o), u16(o + 2); o += 8
            for _ in range(n):
                p, i = u16(o) << sh, u16(o + 6); o += 12
                if k == 0x8002:
                    nm = d[rt + i + 1:rt + i + 1 + d[rt + i]].decode(); names.append(nm)
                    sizes[nm] = struct.unpack_from('<ii', d, p + 4)
        return names, sizes

    # memory helpers
    def r16(self, o, seg=DATA): return struct.unpack('<H', self.uc.mem_read((seg << 4) + o, 2))[0]
    def s16(self, o): v = self.r16(o); return v - 65536 if v > 32767 else v
    def w16(self, o, v, seg=DATA): self.uc.mem_write((seg << 4) + o, struct.pack('<H', v & 0xffff))
    def text(self, o, seg):
        b = bytes(self.uc.mem_read((seg << 4) + o, 300)); return b[:b.index(0)].decode('cp1252')

    def on_stub(self, uc, addr, size, _):
        k = (addr - (STUB << 4)) // 4
        if addr & 3 or k >= len(self.calls): return
        mod, num = self.calls[k]
        name, nargs = API[mod][num]
        sp = uc.reg_read(UC_X86_REG_SP); ss = uc.reg_read(UC_X86_REG_SS)
        st = struct.unpack(f'<{2 + nargs // 2}H', uc.mem_read((ss << 4) + sp, 4 + nargs))
        a = st[2:][::-1]                                  # arguments in source order
        r = getattr(self, 'w_' + name, None)
        v = r(*a) if r else 1
        v = 1 if v is None else v
        uc.reg_write(UC_X86_REG_AX, v & 0xffff)
        if name != 'Dos3Call': uc.reg_write(UC_X86_REG_DX, v >> 16 & 0xffff)
        # return: move the return address over the arguments, then the RETF at this address runs
        uc.mem_write((ss << 4) + sp + nargs, struct.pack('<HH', st[0], st[1]))
        uc.reg_write(UC_X86_REG_SP, sp + nargs)

    # --- Windows stand-ins ---
    def w_GetVersion(self): return 0x0a03
    def w_Dos3Call(self):
        ah = self.uc.reg_read(UC_X86_REG_AX) >> 8
        if ah == 0x47: self.uc.mem_write((self.uc.reg_read(UC_X86_REG_DS) << 4) + self.uc.reg_read(UC_X86_REG_SI), b'ARROW\0')
        elif ah == 0x2a: self.uc.reg_write(UC_X86_REG_CX, 1995); self.uc.reg_write(UC_X86_REG_DX, 0x0401)
        elif ah == 0x2c: self.uc.reg_write(UC_X86_REG_CX, 0x0c00); self.uc.reg_write(UC_X86_REG_DX, 0)
        self.uc.reg_write(UC_X86_REG_EFLAGS, self.uc.reg_read(UC_X86_REG_EFLAGS) & ~1)   # carry clear: no error
        return {0x19: 2, 0x0e: 5}.get(ah, 0)
    def w_MakeProcInstance(self, seg, off, inst): return seg << 16 | off      # DX:AX
    def w_GetModuleFileName(self, inst, seg, off, n):
        self.uc.mem_write((seg << 4) + off, b'C:\\ARROW\\B&ARROW.EXE\0'); return 20
    def w_lopen(self, s, o, m): self.pos = 0; return 5
    def w_lcreat(self, s, o, m): self.pos = 0; return 5
    def w_llseek(self, h, hi, lo, org): self.pos = lo + (120 if org == 2 else 0); return self.pos
    def w_lread(self, h, s, o, n): self.uc.mem_write((s << 4) + o, bytes(self.file[self.pos:self.pos + n])); self.pos += n; return n
    def w_lwrite(self, h, s, o, n): self.file[self.pos:self.pos + n] = self.uc.mem_read((s << 4) + o, n); self.pos += n; return n
    def w_GetTextExtent(self, dc, s, o, n): return 16 << 16 | n * 8
    def w_GetDeviceCaps(self, dc, i): return 96
    def w_MulDiv(self, a, b, c): return a * b // c
    def w_GetSystemMetrics(self, i): return {0: self.W, 1: self.H, 4: 20, 6: 1, 15: 19, 23: 0}.get(i, 0)
    def w_GetWindowRect(self, w, s, o): self.uc.mem_write((s << 4) + o, struct.pack('<4H', 0, 0, self.W, self.H))
    def w_LoadBitmap(self, inst, s, o):
        n = self.text(o, s); self.next += 4; self.handles[self.next] = self.names.index(n); return self.next
    def w_GetObject(self, h, n, s, o):
        w, ht = self.sizes[self.names[self.handles[h]]]
        self.uc.mem_write((s << 4) + o, struct.pack('<HhhhBBI', 0, w, ht, (w + 15) // 16 * 2, 4, 1, 0)); return 14
    def w_CreateWindow(self, *a): return GAME
    def w_SetTimer(self, w, i, ms, s, o): self.timers[w, i] = [self.now + ms * 1000, ms * 1000]; return 1
    def w_KillTimer(self, w, i): self.timers.pop((w, i), None); return 1
    def w_GetCursorPos(self, s, o): self.uc.mem_write((s << 4) + o, struct.pack('<hh', *self.cursor))
    def w_SetCursorPos(self, x, y): self.cursor = [x, y]
    def w_PostMessage(self, w, m, wp, s, o): self.posted.append((w, m, wp))
    def w_SendMessage(self, w, m, wp, lh, ll): self.log.append(f'S{wp:x}'); return 0
    def w_PlayMusic(self, n): self.log.append(f'm{n}')
    def w_PlaySound(self, n): self.log.append(f's{n}')
    def w_WhiteNoise(self, n): self.log.append(f'n{n}')
    def w_LoadString(self, inst, i, s, o, n):
        self.uc.mem_write((s << 4) + o, b'T\0')
        if n == 0xff: self.log.append(f't{i}')
        return 1

    # --- calling the original's window procedures ---
    def call(self, off, *args):
        uc = self.uc; sp = 0xfff0
        for r, v in ((UC_X86_REG_CS, CODE), (UC_X86_REG_DS, DATA), (UC_X86_REG_ES, DATA), (UC_X86_REG_SS, DATA)): uc.reg_write(r, v)
        for a in args: sp -= 2; self.w16(sp, a)
        sp -= 4; self.w16(sp, 0); self.w16(sp + 2, STOP)
        uc.reg_write(UC_X86_REG_SP, sp); uc.reg_write(UC_X86_REG_AX, DATA)
        try:
            uc.emu_start((CODE << 4) + off, STOP << 4)
        except UcError as e:
            raise SystemExit(f'CPU error {e} at {uc.reg_read(UC_X86_REG_CS):x}:{uc.reg_read(UC_X86_REG_IP):x}')

    def send(self, w, msg, wp=0):
        self.call(0x250 if w == FRAME else 0x13d8, w, msg, wp, 0, 0)
        while self.posted:
            q = self.posted.pop(0); self.call(0x250 if q[0] == FRAME else 0x13d8, q[0], q[1], q[2], 0, 0)

    def step(self):
        self.now += self.step_us
        for key in sorted(k for k, t in self.timers.items() if t[0] <= self.now):
            t = self.timers.get(key)
            if t and t[0] <= self.now and key[0] == GAME:
                t[0] = self.now + t[1]
                self.send(GAME, 0x113, key[1])

    def state(self):
        o = []
        for i in range(20):
            b = 0x1628 + 30 * i; h = self.r16(b + 8)
            if h:
                f = [self.s16(b + 2 * k) for k in range(13)]; f[4] = self.handles[h]; f = f[:11]
                o.append(f"{i}:{','.join(map(str, f))},{self.r16(b + 0x16):x},{self.s16(b + 0x1a)},{self.s16(b + 0x1c)}")
        g = self.s16
        score = self.r16(0x1528) | self.r16(0x152a) << 16
        head = f"L{g(0x14de)} S{score} A{g(0x13a0)} F{g(0x710)} D{g(0x14e0)} Y{g(0x159e)} B{self.handles.get(self.r16(0x14ba), 0)} T{g(0x15a0)} H{g(0x13b4)} I{g(0x15aa)} O{g(0x6fe)}{g(0x700)}{g(0x704)} R{self.r16(0xca6) | self.r16(0xca8) << 16}"
        line = head + ' ' + ''.join('[' + x + ']' for x in self.log) + ' ' + ' '.join(o)
        self.log = []
        return line

    def do(self, line):
        """Runs one script line; returns the trace lines it gives."""
        c = line.split()
        if not c or c[0][0] == '#': return []
        n = [int(x) for x in c[1:]] if c[0] != 'key' else c[1:]
        if c[0] == 'init':
            self.W, self.H, seed, self.step_us = n
            self.send(FRAME, 1)
            self.w16(0xca6, seed); self.w16(0xca8, 0)
            self.w16(0x706, 1)
            self.log = []
            self.send(FRAME, 0x111, 0x3f4)
        elif c[0] == 'level':
            self.w16(0x14de, n[0] - 1); self.w16(0x13a0, n[1]); self.w16(0x710, n[2]); self.w16(0x14e0, n[3])
        elif c[0] == 'start': self.send(FRAME, 0x203)
        elif c[0] == 'move': self.cursor = n
        elif c[0] == 'ld': self.send(GAME, 0x201)
        elif c[0] == 'lu': self.send(GAME, 0x202)
        elif c[0] == 'rd': self.send(GAME, 0x204)
        elif c[0] == 'key': self.send(FRAME, 0x111, {'new': 0x3f4, 'pause': 0x3f5, 'stop': 0x3f6}[c[1]])
        elif c[0] == 'put':
            if self.r16(0x1628 + 30 * n[0] + 8): self.w16(0x1628 + 30 * n[0], n[1]); self.w16(0x162a + 30 * n[0], n[2])
        elif c[0] == 'step':
            out = []
            for _ in range(n[0]):
                self.step(); out.append(self.state())
            return out
        return [self.state()]

    def objects(self):
        """(sprite name, x, y, dx, dy, w, h) of everything on the field."""
        o = []
        for i in range(20):
            b = 0x1628 + 30 * i; h = self.r16(b + 8)
            if h: o.append((self.names[self.handles[h]], *(self.s16(b + k) for k in (0, 2, 4, 6, 10, 12))))
        return o

if __name__ == '__main__':
    o = Oracle(sys.argv[1])
    for ln in open(sys.argv[2]):
        for s in o.do(ln): print(s)
