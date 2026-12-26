"""Texts of a language pak (<level>.<LANG>.pak).

  p = Pak('title.ENGLISH.pak'); p.texts[3]; p.texts.append('New'); p.save('out.pak')

The texts are one block of NUL-terminated UTF-16 strings at the end of the LanguagePackInfo object (section 1, object 0 of the root list):
size | 0x80000000 at +0x18, pointer at +0x1C, block at +0x20. The engine hands them out in order: one per StringInfo of the level, in file order
(names starting with '^' take none). A block that no longer fits is written at the end of section 1 and the pointer moved there; the later
sections of the file only change their offset in the header. Nothing inside section 1 moves (that crashes the loader).
"""
import struct, sys


class Pak:
    def __init__(self, path):
        d = self.d = bytearray(open(path, 'rb').read())
        if struct.unpack_from('<I', d, 0)[0] != 0x49475a01: raise SystemExit(path + ': not an IGZ file')
        self.secs = []                                       # (header position, offset, size): 4-word records from 0x10
        for h in range(0x10, 0x800 - 16, 16):
            off, size, al = struct.unpack_from('<3I', d, h)
            if h > 0x10 and not off: break
            self.secs.append((h, off, size))
        self.s1 = self.secs[1][1]
        self.lpi = self.s1 + self.u(self.s1 + 0x1c)
        self.size = self.u(self.lpi + 0x18) & 0x7fffffff; self.ptr = self.u(self.lpi + 0x1c)
        blk = bytes(d[self.s1 + self.ptr:self.s1 + self.ptr + self.size])
        t = blk.decode('utf-16le').split('\0'); self.texts = t[:-1] if t[-1] == '' else t
        self.old = list(self.texts)

    def u(self, o): return struct.unpack_from('<I', self.d, o)[0]

    def save(self, path):
        d = bytearray(self.d); blk = ''.join(t + '\0' for t in self.texts).encode('utf-16le'); P = lambda o, v: struct.pack_into('<I', d, o, v)
        if len(blk) <= self.size:
            a = self.s1 + self.ptr; d[a:a + self.size] = blk + bytes(self.size - len(blk))
        else:
            h, off, size = self.secs[1]; end = off + size; new = (size + 15) & ~15; n = (len(blk) + 15) & ~15
            grow = new + n - size
            if self.secs[2:]: grow = (grow + 2047) & ~2047     # later sections keep their alignment
            d[end:end] = bytes(grow); d[off + new:off + new + len(blk)] = blk
            P(self.lpi + 0x18, 0x80000000 | len(blk)); P(self.lpi + 0x1c, new)
            P(h + 4, new + n if not self.secs[2:] else size + grow)
            for h2, o2, _ in self.secs[2:]:
                if o2 < end: raise SystemExit('section order')
                P(h2, o2 + grow)
        open(path, 'wb').write(d)
        chk = Pak(path)
        if chk.texts[:len(self.texts)] != self.texts: raise SystemExit(path + ': texts differ after writing')


if __name__ == '__main__':
    for i, t in enumerate(Pak(sys.argv[1]).texts): print(i, repr(t))
