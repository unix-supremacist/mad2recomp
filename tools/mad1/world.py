"""world.py: RenderWare worlds and object positions of the first game's levels.  load(stream) -> {name: (vertices, triangles[(a,b,c,material)], [texture names])}; objects(stream) -> [(class, name, 4x3 matrix)]"""
import struct, re, sys


def load(path):
    d = open(path, 'rb').read(); out = {}; o = 0
    while o + 12 <= len(d):
        t, s, _ = struct.unpack_from('<III', d, o); b = o + 12
        if t == 0x716 and b'rwID_WORLD' in d[b:b + 200]:
            i = d.index(b'\x0b\0\0\0', b + 100); nm = re.search(rb'golf_\w+|[\w]{4,}', d[b:b + 80])[0].decode(); out[nm] = world(d, i)
        o += 12 + s
    return out


def world(d, o):
    e = o + 12 + struct.unpack_from('<I', d, o + 4)[0]; V = []; T = []; M = []
    def kids(a, z):
        while a + 12 <= z:
            t, s, _ = struct.unpack_from('<III', d, a); yield t, a + 12, a + 12 + s; a += 12 + s
    def rec(a, z):
        for t, p, q in kids(a, z):
            if t == 8:
                for t2, p2, q2 in kids(p, q):
                    if t2 == 7:
                        n = [d[p4:q4].split(b'\0')[0].decode('latin1') for t3, p3, q3 in kids(p2, q2) if t3 == 6 for t4, p4, q4 in kids(p3, q3) if t4 == 2]; M.append(n[0] if n else '')
            elif t == 0xA: rec(p, q)
            elif t == 9:
                _, p2, q2 = next(kids(p, q)); base, nt, nv = struct.unpack_from('<iii', d, p2)
                if not nv: continue
                k = p2 + 44; v0 = len(V); V.extend(struct.iter_unpack('<3f', d[k:k + 12 * nv])); r = (q2 - k - 12 * nv - 8 * nt) / nv; A.append(r)
                for x in struct.iter_unpack('<4H', d[q2 - 8 * nt:q2]): T.append((x, v0, base))
    A = []; rec(o + 12, e); return V, T, M, sorted(set(A)), struct.unpack_from('<i3f5iI6f', d, o + 24)


def objects(path):
    d = open(path, 'rb').read(); o = 0; r = []
    while o + 12 <= len(d):
        t, s, _ = struct.unpack_from('<III', d, o); b = d[o + 12:o + 12 + s]; o += 12 + s
        if t != 0x704: continue
        i = 4; cls = c = nm = ''; mat = None
        while i + 8 <= len(b):
            z, k = struct.unpack_from('<II', b, i)
            if z < 8: break
            v = b[i + 8:i + z]
            if k == 0x20000000: cls = v.split(b'\0')[0].decode('latin1')
            elif k == 0x80000000: c = v.split(b'\0')[0]
            elif c in (b'CTFBCommand', b'CProtoActor') and k == 0 and not nm: nm = v.split(b'\0')[0].decode('latin1')
            elif c == b'CSystemCommands' and len(v) == 64: mat = struct.unpack('<16f', v)
            i += z
        r.append((cls, nm, mat, len(b)))
    return r


if __name__ == '__main__':
    for n, (V, T, M, A, h) in load(sys.argv[1]).items(): print(n, len(V), 'vertices', len(T), 'triangles', len([m for m in M if m]), 'textures; bytes per vertex besides position', A, '| header', [round(x, 1) for x in h])
