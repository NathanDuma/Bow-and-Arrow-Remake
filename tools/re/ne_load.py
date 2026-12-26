"""Loader for 16-bit Windows (NE) programs: segments, relocations, entry points."""
import struct

class NE:
    def __init__(self, path):
        self.d = d = open(path, 'rb').read()
        u16 = lambda o: struct.unpack_from('<H', d, o)[0]
        self.ne = ne = u16(0x3c)
        imp = ne + u16(ne + 0x2a)
        name = lambda o: d[o + 1:o + 1 + d[o]].decode('latin1')
        self.mods = [name(imp + u16(ne + u16(ne + 0x28) + 2 * i)) for i in range(u16(ne + 0x1e))]
        # entry table: ordinal -> (segment, offset)
        self.entries, o, n = {}, ne + u16(ne + 4), 1
        while d[o]:
            count, kind = d[o], d[o + 1]
            o += 2
            for _ in range(count):
                if kind == 0xff:
                    self.entries[n] = (d[o + 3], u16(o + 4)); o += 6
                elif kind:
                    self.entries[n] = (kind, u16(o + 1)); o += 3
                n += 1
        self.segs, self.relocs = [], []
        st, sh = ne + u16(ne + 0x22), u16(ne + 0x32)
        for i in range(u16(ne + 0x1c)):
            off, ln, fl, mn = struct.unpack_from('<4H', d, st + 8 * i)
            off <<= sh
            body = bytearray(d[off:off + ln]) + bytearray(max(0, mn - ln))
            rel = []
            if fl & 0x100:
                p = off + ln
                for k in range(u16(p)):
                    kind, f, src, a, b = struct.unpack_from('<BBHHH', d, p + 2 + 8 * k)
                    chain, s = [], src
                    while s != 0xffff:
                        nxt = struct.unpack_from('<H', body, s)[0]
                        chain.append(s)
                        if f & 4 or f & 3 == 3:
                            break
                        s = nxt
                    if f & 3 == 0:
                        target = self.entries[b] if a & 0xff == 0xff else (a & 0xff, b)
                    elif f & 3 == 1:
                        target = (self.mods[a - 1], b)
                    elif f & 3 == 2:
                        target = (self.mods[a - 1], name(imp + b))
                    else:
                        target = ('OSFIXUP', a)
                    rel.append((kind, f, chain, target))
            self.segs.append(body)
            self.relocs.append(rel)
