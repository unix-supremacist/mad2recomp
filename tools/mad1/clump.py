"""clump.py: models (.dff in a level .stream of the first game) as triangles; which placed object shows which model."""
import struct, re, uuid, numpy as np


def kids(d, a, z):
    while a + 12 <= z:
        t, s, _ = struct.unpack_from('<III', d, a); yield t, a + 12, a + 12 + s; a += 12 + s


def resources(d):
    """[(name, kind, payload start, end, id)] of the 0x716 chunks"""
    o = 0; out = []
    while o + 12 <= len(d):
        t, s, _ = struct.unpack_from('<III', d, o); b = o + 12; o = b + s
        if t != 0x716: continue
        i = b + 4; f = []                              # size of the head, then four length-prefixed fields: name, id, kind, path ...
        for _ in range(5):
            n, = struct.unpack_from('<I', d, i)
            if n > 600: break
            f.append(d[i + 4:i + 4 + n]); i += 4 + n
        out.append((f, i, b + s, b))
    return out


def placed(d):
    """[(object, script, NAME of NAME.dff, matrix 4*4 in rows)] of the placed actors of the first game that show a model"""
    dff = {}; mod = {}; script = {}; act = []; o = 0
    while o + 12 <= len(d):
        t, s, _ = struct.unpack_from('<III', d, o); b = d[o + 12:o + 12 + s]; o += 12 + s
        if t == 0x716:
            n, = struct.unpack_from('<I', b, 4)
            if n < 200:
                nm = b[8:8 + n].split(b'\0')[0].decode('latin1'); m, = struct.unpack_from('<I', b, 8 + n)
                if m == 16: dff[b[12 + n:28 + n]] = nm
                else: dff[b[8 + n:24 + n]] = nm
        if t != 0x704: continue
        i = 4; P = {}; c = cls = ''; gid = None; mat = None
        while i + 8 <= len(b):
            z, k = struct.unpack_from('<II', b, i)
            if z < 8: break
            v = b[i + 8:i + z]; i += z
            if k == 0x20000000: cls = v.split(b'\0')[0].decode('latin1')
            elif k == 0x40000000: gid = v
            elif k == 0x80000000: c = v.split(b'\0')[0].decode('latin1')
            elif c == 'CSystemCommands' and len(v) == 64: mat = np.frombuffer(v, '<f4').reshape(4, 4)
            else: P.setdefault((c, k), v)
        if cls == 'CTFBModel': mod[gid] = P.get(('CSystemCommands', 0))
        elif cls == 'CProtoActor' and mat is not None: act.append((P.get(('CProtoActor', 0), b'').split(b'\0')[0].decode('latin1'), P.get(('CProtoActor', 3)), P.get(('CProtoActor', 2)), mat))
    gu = lambda v: uuid.UUID(re.search(rb'\{([-0-9A-Fa-f]{36})\}', v).group(1).decode()).bytes_le if v and b'{' in v else None
    return [(n, dff.get(gu(sc), ''), dff.get(mod.get(gu(m)) or b'', ''), mat) for n, sc, m, mat in act]


def model(d, name):
    """model NAME.dff in its stored pose: (P n*3, N n*3, UV n*2, C n*4, triangles m*4 (a, b, c, material), [texture names]) in units"""
    f, i, e, b = next(r for r in resources(d) if r[0][0].split(b'\0')[0].decode('latin1') == name)
    at = d.index(b'\x10\0\0\0', i); u = lambda o: struct.unpack_from('<I', d, o)[0]; K = lambda a, z, t: next(((p, q) for x, p, q in kids(d, a, z) if x == t), None)
    a, z = at + 12, at + 12 + u(at + 4); fl = K(a, z, 0xE); p, _ = K(*fl, 1); F = []
    for k in range(u(p)):
        v = struct.unpack_from('<12fi', d, p + 4 + 56 * k); m = np.eye(4); m[:3, :3] = np.reshape(v[:9], (3, 3)); m[3, :3] = v[9:12]; F.append(m @ F[v[12]] if v[12] >= 0 else m)      # row vectors
    G = []; M = []; gl = K(a, z, 0x1A)
    for t, p, q in kids(d, *gl):
        if t != 0xF: continue
        s, _ = K(p, q, 1); fmt, nt, nv, _ = struct.unpack_from('<4I', d, s); s += 16; C = np.full((nv, 4), 255, 'u1')
        if fmt & 8: C = np.frombuffer(d, 'u1', 4 * nv, s).reshape(-1, 4); s += 4 * nv
        sets = fmt >> 16 & 255 or (2 if fmt & 0x80 else 1 if fmt & 4 else 0); U = np.frombuffer(d, '<f4', 2 * nv, s).reshape(-1, 2) if sets else np.zeros((nv, 2)); s += 8 * nv * sets
        T = np.frombuffer(d, '<u2', 4 * nt, s).reshape(-1, 4).astype(int)[:, [1, 0, 3, 2]]; s += 8 * nt + 24; P = np.frombuffer(d, '<f4', 3 * nv, s).reshape(-1, 3); s += 12 * nv; N = np.frombuffer(d, '<f4', 3 * nv, s).reshape(-1, 3) if fmt & 0x10 else np.zeros((nv, 3))
        ml = K(p, q, 8); own = []
        for t2, p2, q2 in kids(d, *ml):
            if t2 == 7: tx = K(p2, q2, 6); own.append(d[(n := K(*tx, 2))[0]:n[1]].split(b'\0')[0].decode('latin1') if tx else '')
        for x in own:
            if x not in M: M.append(x)
        T = np.c_[T[:, :3], [M.index(own[k]) for k in T[:, 3]]]; G.append((P, N, U, C, T))
    out = [[], [], [], [], []]; n = 0
    for t, p, q in kids(d, a, z):
        if t != 0x14: continue
        s, _ = K(p, q, 1); fr, ge = struct.unpack_from('<2I', d, s); P, N, U, C, T = G[ge]; m = F[fr]; out[0].append(P @ m[:3, :3] + m[3, :3]); out[1].append(N @ m[:3, :3]); out[2].append(U); out[3].append(C); out[4].append(T + [n, n, n, 0]); n += len(P)
    return tuple(np.concatenate(x) for x in out) + (M,)


if __name__ == '__main__':
    import sys
    d = open(sys.argv[1], 'rb').read(); R = resources(d); print(len(R))
    for f, i, e, b in R:
        n = f[0].split(b'\0')[0].decode('latin1')
        if any(k in n for k in sys.argv[2:]): print(n, hex(b), e - b, [x[:40] for x in f[1:]], d[i:i + 40].hex(' ', 4))
