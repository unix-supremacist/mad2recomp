"""script_dis.py FILE.ai [FROM TO]: a script of the first game, op by op in file order (blocks follow their op; `len` = size of the block in the game's memory).
Record: op byte (ff = block), u32 = flags | block length << 8 (flag 8: a block follows), size byte, data."""
import struct, sys


def tables(b):
    u32 = lambda o: struct.unpack_from('<I', b, o)[0]
    i = b.index(b'TFB Script') + 14; T = []
    for t in range(3):
        n = u32(i); i += 4; r = []
        for _ in range(n): l = b[i]; r.append(b[i + 1:i + 1 + l].decode('latin1').split('::')[0].strip()); i += 5 + l
        T.append(r)
    return T, i


def records(b, i, ops):
    n = struct.unpack_from('<I', b, i)[0]; i += 4; out = []
    for _ in range(n):
        s = i; op, w, k = struct.unpack_from('<BIB', b, i); d = b[i + 6:i + 6 + k]; i += 6 + k
        out.append((s, 'block' if op == 255 else ops[op], w & 255, w >> 8 if w & 8 else None, d))
    return out, i


if __name__ == '__main__':
    b = open(sys.argv[1], 'rb').read(); (ops, ext, loc), i = tables(b)
    def ref(r):
        if r >> 24 == 0xff:
            k = ((r & 0xffffff) >> 14) - 13
            return (loc[k] if 0 <= k < len(loc) else 'my' if r >> 14 == 0x3ffff else hex(r)) + ('.%x' % (r >> 8 & 0x3f) if r >> 8 & 0x3f else '')
        k = r >> 14; return (ext[k] if k < len(ext) else hex(r)) + ('.%x' % (r >> 8 & 0x3f) if r >> 8 & 0x3f else '')
    def show(name, d):
        if name == 'comment': return repr(d[1:].decode('latin1'))
        if len(d) < 4: return d.hex()
        s = ref(struct.unpack_from('<I', d)[0])
        if name in ('set value', 'check value', 'inc value', 'dec value', 'slide value') and len(d) >= 9:
            t = d[4]; v = struct.unpack_from('<I', d, 5)[0]; f = struct.unpack_from('<f', d, 5)[0]
            return '%s <- [%x] %s %s' % (s, t, v if t & 0x1f == 0 else '%g' % f if t & 0x1f in (1, 0x10) else ref(v), d[9:].hex())
        return s + ' ' + d[4:].hex()
    R, end = records(b, i, ops); lo, hi = (int(x, 16) for x in sys.argv[2:4]) if len(sys.argv) > 3 else (0, 1 << 30)
    for s, name, fl, blk, d in R:
        if lo <= s < hi: print('%05x %02x %s%s %s' % (s, fl, name, '' if blk is None else ' {%d}' % blk, show(name, d)))
