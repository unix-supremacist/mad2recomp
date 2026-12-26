"""golf_world.py: the visible world of the first game's golf level with texture coordinates and vertex colors, and its textures."""
import struct, re, numpy as np
import world as w0


def visible(path):
    """{part: (P n*3, C n*4 (0..255), UV n*2, triangles m*4 (a, b, c, material), [texture names])}"""
    d = open(path, 'rb').read(); out = {}
    def kids(a, z):
        while a + 12 <= z:
            t, s, _ = struct.unpack_from('<III', d, a); yield t, a + 12, a + 12 + s; a += 12 + s
    o = 0
    while o + 12 <= len(d):
        t, s, _ = struct.unpack_from('<III', d, o); b = o + 12; o += 12 + s
        if t != 0x716 or b'rwID_WORLD' not in d[b:b + 200]: continue
        i = d.index(b'\x0b\0\0\0', b + 100); nm = re.search(rb'golf_\w+|[\w]{4,}', d[b:b + 80])[0].decode(); M = []; Pp, Cc, Uu, Tt = [], [], [], []; n = 0
        def rec(a, z):
            nonlocal n
            for t, p, q in kids(a, z):
                if t == 8:
                    ks = list(kids(p, q)); own = [next((d[p4:q4].split(b'\0')[0].decode('latin1') for t3, p3, q3 in kids(p2, q2) if t3 == 6 for t4, p4, q4 in kids(p3, q3) if t4 == 2), '') for t2, p2, q2 in ks if t2 == 7]
                    for x in struct.unpack_from('<%di' % struct.unpack_from('<I', d, ks[0][1])[0], d, ks[0][1] + 4): M.append(own.pop(0) if x < 0 else M[x])      # -1 = a material of its own, else the same as number x
                elif t == 0xA: rec(p, q)
                elif t == 9:
                    _, p2, q2 = next(kids(p, q)); base, nt, nv = struct.unpack_from('<iii', d, p2)
                    if not nv: continue
                    k = p2 + 44; ex = q2 - k - 12 * nv - 8 * nt; Pp.append(np.frombuffer(d, '<f4', 3 * nv, k).reshape(-1, 3)); k += 12 * nv; Cc.append(np.frombuffer(d, 'u1', 4 * nv, k).reshape(-1, 4)); k += 4 * nv
                    Uu.append(np.frombuffer(d, '<f4', 2 * nv, k).reshape(-1, 2) if ex == 12 * nv else np.zeros((nv, 2), 'f4')); x = np.frombuffer(d, '<u2', 4 * nt, q2 - 8 * nt).reshape(-1, 4).astype(int); Tt.append(np.c_[x[:, :3] + n, x[:, 3] + base]); n += nv
        rec(i + 12, i + 12 + struct.unpack_from('<I', d, i + 4)[0]); out[nm.split('_')[-1]] = tuple(np.concatenate(x) for x in (Pp, Cc, Uu, Tt)) + (M,)
    return out


def textures(path):
    """{name: RGBA array}: 16 or 256 colors, one byte per pixel in Xbox order, palette BGRA; only the largest step is read"""
    d = open(path, 'rb').read(); out = {}
    def order(w, h):        # Xbox: the bits of x and y take turns while both have some left
        x, y = np.meshgrid(np.arange(w), np.arange(h)); r = np.zeros((h, w), int); b = 0; i = 0
        while (1 << i) < max(w, h):
            if (1 << i) < w: r |= (x >> i & 1) << b; b += 1
            if (1 << i) < h: r |= (y >> i & 1) << b; b += 1
            i += 1
        return r
    for m in re.finditer(rb'\x15\0\0\0....\S?.{0,3}', d, re.S):
        a = m.start(); s = struct.unpack_from('<I', d, a + 4)[0]; p = a + 24
        if s > 4 << 20 or p + 92 > len(d) or d[a + 12:a + 16] != b'\1\0\0\0' or struct.unpack_from('<I', d, p)[0] != 5: continue
        nm = d[p + 8:p + 40].split(b'\0')[0].decode('latin1'); f, = struct.unpack_from('<I', d, p + 72); w, h = struct.unpack_from('<HH', d, p + 80); k = p + 92; n = 32 if f & 0x4000 else 256
        if not (f & 0x6000) or not w or not h: continue
        pal = np.frombuffer(d, 'u1', 4 * n, k).reshape(-1, 4); px = np.frombuffer(d, 'u1', w * h, k + 4 * n); out[nm] = pal[np.minimum(px, n - 1)][order(w, h)][..., [2, 1, 0, 3]]
    return out
