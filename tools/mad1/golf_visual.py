"""golf_visual.py: the visible world of a hole of the first game in the meshes of golf_foosaBall (whose own course is hidden).
Every mesh keeps its material (shader); it gets new vertex, index and texture blocks at the end of the level file and free texture bindings of its own."""
import struct, collections, numpy as np
from level_mesh import _list_elements, _tech_geometries

SOLID = ('woodOld', 'zpenguins_wood_Lo_wood', 'wood_lighe', 'Lo_wood_med', 'ZebraTree_Bark2')      # diffuse, normals, gloss, two of detail
ALPHA = ('ZebraTree_Leaves15',)                                                                  # one texture, cut out by its alpha
BLEND = ('LionRock_JL_1', 'Grass_Dirt_Blend', 'Grass_Sand_Blend')                                # two of the first kind, mixed by the vertex color's alpha
VERT = np.dtype([('uv', '<f4', (3, 2)), ('p', '<f4', 3), ('c', 'u1', 4), ('n', '<f4', 3), ('t', '<f4', 3), ('b', '<f4', 3)])


def dxt(img, alpha):
    """RGBA h*w*4 -> DXT1 (or DXT5) with all steps down to 4 pixels; colors between the darkest and the brightest pixel of a block"""
    out = b''; n = 0; img = img.astype(float)
    while True:
        h, w = img.shape[:2]; b = img.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4); c = b[..., :3]; a = b[..., 3]; r = np.arange(len(b))
        wt = (a > 8)[..., None] if alpha else np.ones_like(a, bool)[..., None]; wt = np.where(wt.any(1, keepdims=True), wt, True); mean = (c * wt).sum(1, keepdims=True) / wt.sum(1, keepdims=True); q = (c - mean) * wt
        ax = np.array([.3, .59, .11]) + np.zeros((len(b), 3)); cov = np.einsum('bij,bik->bjk', q, q)
        for _ in range(4): ax = np.einsum('bjk,bk->bj', cov, ax); ax = ax / np.maximum(np.linalg.norm(ax, axis=1), 1e-9)[:, None]
        ax = np.where((np.abs(ax).sum(1) < .1)[:, None], .577, ax); ax *= np.sign(ax.sum(1) + 1e-9)[:, None]; k = np.einsum('bij,bj->bi', q, ax); hi = (mean[:, 0] + ax * k.max(1)[:, None]).clip(0, 255); lo = (mean[:, 0] + ax * k.min(1)[:, None]).clip(0, 255)
        p5 = lambda x: ((x[:, 0] * 31 / 255 + .5).astype(int) << 11) | ((x[:, 1] * 63 / 255 + .5).astype(int) << 5) | (x[:, 2] * 31 / 255 + .5).astype(int); u5 = lambda v: np.stack([(v >> 11) * 255 / 31, (v >> 5 & 63) * 255 / 63, (v & 31) * 255 / 31], 1)
        c0, c1 = p5(hi), p5(lo); c0, c1 = np.maximum(c0, c1), np.minimum(c0, c1); e0, e1 = u5(c0), u5(c1); pal = np.stack([e0, e1, (2 * e0 + e1) / 3, (e0 + 2 * e1) / 3], 1); idx = ((c[:, :, None] - pal[:, None]) ** 2).sum(3).argmin(2); idx = np.where((c0 == c1)[:, None], 0, idx)
        col = np.zeros(len(b), [('a', '<u2'), ('b', '<u2'), ('i', '<u4')]); col['a'], col['b'] = c0, c1; col['i'] = (idx << (2 * np.arange(16))).sum(1)
        if alpha:
            a0, a1 = a.max(1).astype(int), a.min(1).astype(int); pa = np.stack([a0, a1] + [((7 - i) * a0 + i * a1) / 7 for i in range(1, 7)], 1); ia = np.abs(a[:, :, None] - pa[:, None]).argmin(2); ia = np.where((a0 == a1)[:, None], 0, ia).astype(np.uint64)
            bits = (ia << (3 * np.arange(16, dtype=np.uint64))).sum(1, dtype=np.uint64); blk = np.zeros((len(b), 16), 'u1'); blk[:, 0], blk[:, 1] = a0, a1; blk[:, 2:8] = bits.astype('<u8').view('u1').reshape(-1, 8)[:, :6]; blk[:, 8:] = np.frombuffer(col.tobytes(), 'u1').reshape(-1, 8); out += blk.tobytes()
        else: out += col.tobytes()
        n += 1
        if min(h, w) <= 4: return out, n
        img = (img[::2, ::2] + img[1::2, ::2] + img[::2, 1::2] + img[1::2, 1::2]) / 4


class Donor:
    def __init__(m, L, d, names=(SOLID, ALPHA, BLEND), new_sections=False):
        """names: beginnings of the material names used for one texture / cut out by alpha / two mixed; new_sections: the new blocks go into sections of their own (16 MB each) instead of the end of section 4"""
        SOLID, ALPHA, BLEND = names; m.more = [] if new_sections else None; m.L, m.d, m.add = L, d, bytearray(); m.tab = next(c['off'] + 0x18 for c in L.chunks if c['type'] == 11); m.sec = 4; m.start = L.sections[4][1]; m.pics = {}; m.log = []; m.slots = collections.defaultdict(list); m.boxes = 0
        x = next(c for c in L.chunks if c['type'] == 2); x = struct.unpack_from('<%dI' % x['count'], L.d, x['off'] + 0x18); m.fmt = [x.index(0x9b23f154), x.index(0xe2befd94)]                 # DXT1, DXT5: numbers in this file's list of outside objects
        w = L.word; m.binds = []; other = set(); img = lambda b: next((L.ptr(L.ptr(b + 0x10) + o) for o in range(8, L.osize(L.ptr(b + 0x10)), 4) if L.obj_class(L.ptr(L.ptr(b + 0x10) + o) or 0) == 'igImage2'), None)
        for t in L.find('igTechniqueInstance'):
            lists = [x for o in (0x38, 0x48) if L.ptr(t + o) for x in _list_elements(L, L.ptr(t + o)) if L.obj_class(x) == 'igAttrList']; b = [(l, i, x) for l in lists for i, x in enumerate(_list_elements(L, l)) if L.obj_class(x) == 'igTextureBindAttr2']; hid = True; n = L.name(t)
            for g in _tech_geometries(L, t):
                at = _list_elements(L, L.ptr(g + 0x20), 'igGeometryAttr') if L.ptr(g + 0x20) else []
                if not at: hid = False; continue
                vb, ib = L.ptr(at[0] + 0x10), L.ptr(at[0] + 0x14); box = L.ptr(g + 0xc); st = w(vb + 0x2c); nv = w(vb + 8); po = {76: 24, 56: 16}.get(st)
                q = np.frombuffer(L.d, 'u1', nv * st, L.handles[w(vb + 0x14)]['base']).reshape(nv, st)[:, po:po + 12].copy().view('<f4') if po and nv else np.zeros((1, 3)); lo, hi = q.min(0), q.max(0)
                if m.more is not None and ':sky:' in n and st == 76: m.slots['sky'].append((n, g, vb, ib, [x for x in (box, L.ptr(t + 0xc)) if x], b)); hid = False; continue
                if not np.isfinite(q).all() or np.abs(lo + hi).max() < 12: hid = False; continue          # a model of an actor (its own coordinates), the sky or a sign
                m.hide(ib); kind = 'solid' if n.startswith(SOLID) else 'alpha' if n.startswith(ALPHA) else 'blend' if n.startswith(BLEND) else None
                if kind and b and box and st == 76: struct.pack_into('<2f', d, t + 0x20, 0, 0); m.slots[kind].append((n, g, vb, ib, [x for x in (box, L.ptr(t + 0xc)) if x], b))
            if hid: m.binds += [x for _, _, x in b if x not in m.binds]
            else: other |= {x for _, _, x in b} | {img(x) for _, _, x in b}
        for a in L.find('igMaterialTreeNodeList'):                                                      # the world's search tree for drawing still knows the old places: let everything through
            at = L.resolve(w(a + 0x14))
            for k in range(w(a + 8)): struct.pack_into('<3f', d, at + 32 * k, -1e4, -1e4, -1e4); struct.pack_into('<3f', d, at + 32 * k + 16, 1e4, 1e4, 1e4)
        for k in m.slots: c = collections.Counter(x[0] for x in m.slots[k]); m.slots[k].sort(key=lambda x: -c[x[0]])      # the most common material first: the others tint (crates came out turquoise)
        m.free = []; used = set()                                                                       # bindings whose picture nobody else shows
        for x in m.binds:
            im = img(x)
            if x not in other and im and im not in other and im not in used: used.add(im); m.free.append(x)
    def hide(m, ib): struct.pack_into('<I', m.d, ib + 8, 0); struct.pack_into('<I', m.d, m.L.ptr(ib + 0x10), 0)
    def block(m, h, data):
        if m.more is not None:
            if not m.more or len(m.more[-1]) + len(data) + 16 > 1 << 24: m.more.append(bytearray())
            a = m.more[-1]; a += b'\0' * (-len(a) % 16); struct.pack_into('<II', m.d, m.tab + 8 * h, len(data), (len(m.L.sections) + len(m.more) - 2) << 24 | len(a)); a += data; return      # pool = number of the section - 1
        m.add += b'\0' * (-len(m.add) % 16); off = m.start + len(m.add); assert off < 1 << 24; struct.pack_into('<II', m.d, m.tab + 8 * h, len(data), (3 << 24) | off); m.add += data
    def bind(m, unit, name, img):
        """a texture binding for this unit and picture (one object per pair)"""
        if (unit, name) in m.pics: return m.pics[unit, name]
        L, d = m.L, m.d; b = m.free.pop(0); ta = L.ptr(b + 0x10); im = next(L.ptr(ta + o) for o in range(8, L.osize(ta), 4) if L.obj_class(L.ptr(ta + o) or 0) == 'igImage2')
        assert im not in m.pics.setdefault('used', set()), 'picture object used twice'; m.pics['used'].add(im); al = img[..., 3].min() < 250; data, n = dxt(img, al); h, w = img.shape[:2]
        struct.pack_into('<4I', d, ta + 0x14, 1, 5, 1, 1); struct.pack_into('<H', d, b + 0xc, unit); struct.pack_into('<I', d, b + 0x14, unit); struct.pack_into('<II', d, im + 0xc, w | h << 16, 1 | n << 16); struct.pack_into('<I', d, im + 0x18, 0x80000000 | m.fmt[int(al)]); m.block(L.word(im + 0x24), data)
        m.pics[unit, name] = b; return b
    def mesh(m, kind, tex, v, idx):
        """tex: {unit: (name, picture)}"""
        n, g, vb, ib, box, b = m.slots[kind].pop(0); L, d = m.L, m.d; m.log.append((kind, tex[0][0], n, len(v), idx.size // 3, v['p'].min(0).tolist(), v['p'].max(0).tolist()))
        for l, i, x in b:
            u = L.word(x + 0x14)
            if u in tex: struct.pack_into('<I', d, L.resolve(L.word(l + 0x14)) + 4 * i, L.word(L.resolve(L.word(l + 0x14)) + 4 * i) - x + m.bind(u, *tex[u]))
        m.block(L.word(vb + 0x14), v.tobytes()); m.block(L.word(ib + 0x14), idx.astype('<u2').tobytes()); struct.pack_into('<I', d, vb + 8, len(v)); struct.pack_into('<I', d, ib + 8, idx.size); struct.pack_into('<I', d, L.ptr(ib + 0x10), idx.size)
        struct.pack_into('<I', d, L.ptr(vb + 0x10), len(v)) if L.word(L.ptr(vb + 0x10)) == L.word(vb + 8) else None; [struct.pack_into('<6f', d, x + 8, *(v['p'].min(0) - .1), *(v['p'].max(0) + .1)) for x in box]
    def finish(m):
        if m.more is not None:
            out = bytearray(m.d); n = len(m.L.sections); assert 0x10 + 16 * (n + len(m.more)) <= m.L.sec0
            for k, a in enumerate(m.more): a += b'\0' * (-len(a) % 16); assert len(out) == sum(struct.unpack_from('<2I', out, 0x10 + 16 * (n + k - 1))), 'no gap allowed'; struct.pack_into('<4I', out, 0x10 + 16 * (n + k), len(out), len(a), 4, 8); out += a
            return out
        L, d = m.L, m.d; so, ss = L.sections[4][:2]; m.add += b'\0' * (-len(m.add) % 16); tail = bytes(d[L.sections[5][0]:]); body = bytes(d[:so + ss]) + bytes(m.add); out = bytearray(body + tail); struct.pack_into('<I', out, 0x10 + 4 * 16 + 4, ss + len(m.add)); struct.pack_into('<I', out, 0x10 + 5 * 16, len(body)); return out


def solid(rgb): return np.full((16, 16, 4), (*rgb, 255), 'u1')
FLAT = {1: ('flat', solid((128, 128, 255))), 2: ('black', solid((0, 0, 0))), 9: ('flat9', solid((128, 128, 255))), 10: ('black10', solid((0, 0, 0)))}
FLAT2 = {**FLAT, 4: ('flat4', solid((128, 128, 255))), 5: ('black5', solid((0, 0, 0))), 6: ('grey6', solid((128, 128, 128))), 11: ('flat11', solid((128, 128, 255))), 12: ('black12', solid((0, 0, 0)))}


def fill(dn, W, X, isles, bright=.85, parts=('Opaque', 'NoShadow', 'Trans'), most=20000, lift=0):
    """isles: [((x0, x1, z0, z1) in the first game, its coordinates -> level)]"""
    lost = 0; jobs = collections.defaultdict(list)                                                         # (kind, texture 1, texture 2) -> pieces
    for (box, move), part in ((i, p) for i in isles for p in parts if p in W):
        P, C, U, T, M = W[part]; ok = (P[:, 0] > box[0]) & (P[:, 0] < box[1]) & (P[:, 2] > box[2]) & (P[:, 2] < box[3]); T = T[ok[T[:, 0]]]; mats = np.unique(T[:, 3]); key = {}; stack = {}
        for k in mats:                                                                           # the same triangles again = another layer on top
            t = T[T[:, 3] == k]; s = frozenset(map(tuple, np.sort(P[t[:, :3]].round(0).reshape(len(t), -1), 1).tolist())); lay = X.get(M[k]); same = next((b for b, q in key.items() if len(q & s) > .5 * len(s)), None)
            if same is None or lay is None or lay[..., 3].min() < 250: key[k] = s; stack[k] = [k]
            else: stack[same].append(k)
        for ks in stack.values():
            ts = [T[T[:, 3] == k][:, :3] for k in ks]; img = X.get(M[ks[0]])
            if len(ks) == 1: jobs['alpha' if img is not None and img[..., 3].min() < 250 else 'solid', M[ks[0]], None].append((P, C, U, ts[0], None, move)); continue
            tri = [{tuple(p.round(1).reshape(-1).tolist()): i for i, p in enumerate(P[t])} for t in ts]; sel = collections.defaultdict(list)
            for kk, i in tri[0].items():
                j = [x.get(kk) for x in tri[1:]]; al = [C[ts[n + 1][q], 3].mean() if q is not None else 0 for n, q in enumerate(j)]
                if len(al) > 1 and al[1] > 12 and (al[0] > 200 or al[1] > al[0]): sel[1, 2].append((j[0] if j[0] is not None else i, j[1])) if j[0] is not None else sel[0, 2].append((i, j[1]))
                elif j[0] is not None: sel[0, 1].append((i, j[0]))
                else: sel[0, 0].append((i, i))
            for n, k in enumerate(ks[1:], 1):                                                        # triangles of the upper layer that lie on nothing of the lower one
                q = np.sort(P[ts[n]].round(0).reshape(len(ts[n]), -1), 1); q = np.array([tuple(x) not in key[ks[0]] for x in q.tolist()]); im = X.get(M[k])
                if q.any(): jobs['alpha' if im is not None and im[..., 3].min() < 250 else 'solid', M[k], None].append((P, C, U, ts[n][q], None, move)); lost += int(q.sum())
            for (a, b), q in sel.items():
                q = np.array(q); jobs['blend', M[ks[a]], M[ks[b]]].append((P, C, U, ts[a][q[:, 0]], ts[b][q[:, 1]], move))      # one layer alone: the same material, so that the light matches its neighbors
    ground = {n for k, a, b in jobs if k == 'blend' for n in (a, b)}                                 # ground of one layer next to ground of two: the same material, or the light differs
    for k, a, b in list(jobs):
        if k == 'solid' and a in ground: jobs['blend', a, a] += [(P, C, U, t, t, m) for P, C, U, t, _, m in jobs.pop((k, a, b))]
    print('   triangles of an upper layer without a lower one', lost); rep = []; none = sorted({a for _, a, _ in jobs if a not in X}); print('   no texture:', none) if none else None
    for (kind, n1, n2), pieces in sorted(jobs.items(), key=lambda j: -sum(len(p[3]) for p in j[1])):
        V = []
        for P, C, U, t, t2, move in pieces:
            i = t.reshape(-1); v = np.zeros(len(i), VERT); v['p'] = move(P[i]); v['c'][:, :3] = ((C[i, 2::-1] + float(lift)) * (bright if kind != 'blend' else bright * .73)).clip(0, 255); v['c'][:, 3] = 255; v['uv'][:, 0] = U[i]; v['uv'][:, 1] = U[t2.reshape(-1)] if t2 is not None else U[i]; v['uv'][:, 2] = .5
            if t2 is not None: v['c'][:, 3] = C[t2.reshape(-1), 3]
            V.append(v)
        v = np.concatenate(V); p = v['p'].reshape(-1, 3, 3).astype(float); f = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); keep = np.linalg.norm(f, axis=1) > 1e-7; v = v.reshape(-1, 3)[keep].reshape(-1); f = f[keep]; un = f / np.linalg.norm(f, axis=1)[:, None]
        # smooth normals over corners at the same place whose faces are less than 60 degrees apart
        q, inv = np.unique(v['p'].round(3), axis=0, return_inverse=True); inv = inv.reshape(-1); s = np.zeros((len(q), 3)); np.add.at(s, inv, np.repeat(f, 3, 0)); s /= np.maximum(np.linalg.norm(s, axis=1), 1e-12)[:, None]; nv = s[inv]; fn = np.repeat(un, 3, 0); nv = np.where(((nv * fn).sum(1) > .5)[:, None], nv, fn); v['n'] = nv
        t = np.cross(nv, [0, 0, 1.]); bad = np.linalg.norm(t, axis=1) < .1; t[bad] = np.cross(nv[bad], [1., 0, 0]); t /= np.linalg.norm(t, axis=1)[:, None]; v['t'] = t; v['b'] = np.cross(nv, t)
        u, ix = np.unique(v, return_inverse=True); ix = ix.reshape(-1, 3); img = X.get(n1); img = solid((200, 200, 200)) if img is None else img
        for a in range(0, len(ix), most):
            q, j = np.unique(ix[a:a + most], return_inverse=True); tex = {0: (n1, img)}
            if kind == 'solid': tex.update(FLAT)
            if kind == 'blend': tex.update(FLAT2); tex[3] = (n2, X[n2] if n2 in X else solid((200, 200, 200)))
            assert len(q) < 65536; dn.mesh(kind, tex, u[q], j)
        rep.append((kind, n1, n2, len(ix), len(u)))
    return rep
