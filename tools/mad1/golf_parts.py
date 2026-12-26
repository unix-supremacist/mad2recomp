"""golf_parts.py: the moving things of a hole: their models go into the mesh of the three bamboo rods of golf_foosaBall (figures 0 to 2, moved by source/runtime/native_mad1golf.h)."""
import struct, numpy as np
import clump
from level_mesh import _list_elements, _tech_geometries
from golf_visual import FLAT
VERT = np.dtype([('uv', '<f4', 2), ('p', '<f4', 3), ('n', '<f4', 3), ('t', '<f4', 3), ('b', '<f4', 3)])      # 56 bytes
S = .0258
# hole: (model, objects of the first game)
PARTS = {1: ('minigolf_gate.dff', ['zoo_gate_visible']), 4: ('lemur_golf_cart.dff', []), 5: ('smallpuff.dff', ['hills_bumper_00', 'hills_bumper_01', 'hills_bumper_02']), 6: ('claw.dff', ['ship_crane_claw']), 8: ('smallpuff.dff', ['hills_bumper_03'])}


def atlas(names, X, U, T):
    """the textures of these materials side by side, each repeated as often as its triangles need: (picture, U per corner m*3*2)"""
    cells = []; out = np.zeros((len(T), 3, 2)); at = 0
    for i, n in names:
        k = T[:, 3] == i; u = U[T[k][:, :3]]; u = u - np.floor(u.min(1, keepdims=True) + 1e-3); r = np.maximum(np.ceil(u.reshape(-1, 2).max(0) - 1e-3).astype(int), 1); img = np.tile(X[n], (r[1], r[0], 1)); f = max(1, -(-img.shape[1] // 512), -(-img.shape[0] // 256)); img = img[::f, ::f]; cells.append((k, u / r, img))
    H = 1 << int(np.ceil(np.log2(max(c[2].shape[0] for c in cells)))); W = 1 << int(np.ceil(np.log2(sum(c[2].shape[1] for c in cells)))); pic = np.zeros((H, W, 4), 'u1')
    for k, u, img in cells:
        h, w = img.shape[:2]; big = np.tile(img, (-(-H // h), 1, 1))[:H]; pic[:, at:at + w] = big; out[k] = u.clip(0, 1) * [(w - 1) / W, h / H] + [(at + .5) / W, 0]; at += w
    return pic, out


def build(d, X, name):
    """[(texture name, picture, vertices, indices)] for two meshes"""
    P, N, U, C, T, M = clump.model(d, name); low = {k.lower(): k for k in X}; X = {**X, 'POD_CAP_3': (X['POD_CAP_3'] * np.array([1, .42, .36, 1])).astype('u1')}; M = [low.get(m.lower(), m) for m in M]; out = []
    span = [np.ptp(U[T[T[:, 3] == i][:, :3]], axis=1).max() for i in range(len(M))]; own = int(np.argmax(span))      # the one that repeats most gets a texture of its own
    for part in ([(own, M[own])], [(i, m) for i, m in enumerate(M) if i != own]):
        if not part: out.append(None); continue
        t = T[np.isin(T[:, 3], [i for i, _ in part])]
        if len(part) == 1: pic, uv, nm = X[part[0][1]], U[t[:, :3]], part[0][1]
        else: (pic, uv), nm = atlas(part, X, U, t), 'atlas ' + name
        i = t[:, :3].reshape(-1); v = np.zeros(len(i), VERT); v['uv'] = uv.reshape(-1, 2); v['p'] = P[i] * S; n = N[i].astype(float); q = P[t[:, :3]]; f = np.repeat(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), 3, 0)
        n = np.where((np.linalg.norm(n, axis=1) < .1)[:, None], f, n); n /= np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]; tt = np.cross(n, [0, 0, 1.]); bad = np.linalg.norm(tt, axis=1) < .1; tt[bad] = np.cross(n[bad], [1., 0, 0]); tt /= np.linalg.norm(tt, axis=1)[:, None]
        v['n'], v['t'], v['b'] = n, tt, np.cross(n, tt); u, ix = np.unique(v, return_inverse=True); out.append((nm, pic, u, ix.reshape(-1)))
    return out


def fill(dn, stream, X, hole, objects, place, tee):
    """the model into the level; returns the lines of the companion file"""
    if hole not in PARTS: return []
    L, d = dn.L, dn.d; w = L.word; model, names = PARTS[hole]; O = {n: np.reshape(m, (4, 4)) for n, m in objects}; rods = [a for a in L.find('ActorInfo') if (L.name(a) or '').startswith('rod') and 'rocket' not in L.name(a)][:3]; assert len(rods) == 3
    mi = L.ptr(rods[0] + 0x144); group = next(L.ptr(L.ptr(mi + o) + p) for o in range(8, L.osize(mi), 4) if L.obj_class(L.ptr(mi + o) or 0) == 'TFBBodyInfo' for p in range(8, L.osize(L.ptr(mi + o)), 4) if L.obj_class(L.ptr(L.ptr(mi + o) + p) or 0) == 'igGroup')
    tech = [x for o in range(8, L.osize(group), 4) if L.obj_class(L.ptr(group + o) or 0) == 'igNodeList' for x in _list_elements(L, L.ptr(group + o)) if L.obj_class(x) == 'igTechniqueInstance']; assert len(tech) == 2
    parts = build(open(stream, 'rb').read(), X, model); allp = np.concatenate([q[2]['p'] for q in parts if q])
    for t, q in zip(tech, parts):
        g, = _tech_geometries(L, t); a = _list_elements(L, L.ptr(g + 0x20), 'igGeometryAttr')[0]; vb, ib = L.ptr(a + 0x10), L.ptr(a + 0x14); assert w(vb + 0x2c) == 56
        if not q: dn.hide(ib); continue
        nm, pic, v, ix = q; pic = pic.copy(); pic[..., :3] = pic[..., :3] * .72; nm += ' dark'; tex = {0: (nm, pic), **FLAT}
        for o in (0x38, 0x48):
            for l in (_list_elements(L, L.ptr(t + o)) if L.ptr(t + o) else []):
                if L.obj_class(l) == 'igAttrList':
                    for i, x in enumerate(_list_elements(L, l)):
                        if L.obj_class(x) == 'igTextureBindAttr2' and w(x + 0x14) in tex: at = L.resolve(w(l + 0x14)) + 4 * i; struct.pack_into('<I', d, at, w(at) - x + dn.bind(w(x + 0x14), *tex[w(x + 0x14)]))
        dn.block(w(vb + 0x14), v.tobytes()); dn.block(w(ib + 0x14), ix.astype('<u2').tobytes()); struct.pack_into('<I', d, ib + 8, len(ix)); struct.pack_into('<I', d, L.ptr(ib + 0x10), len(ix))
        old = w(vb + 8); struct.pack_into('<I', d, vb + 8, len(v))
        if w(L.ptr(vb + 0x10)) == old: struct.pack_into('<I', d, L.ptr(vb + 0x10), len(v))
    for x in {L.ptr(y + 0xc) for y in (group, *tech, *(_tech_geometries(L, t)[0] for t in tech))} | {L.ptr(group + 0xc)}:
        if x: struct.pack_into('<6f', d, x + 8, *(allp.min(0) - .3), *(allp.max(0) + .3))
    f3 = lambda *v: ' '.join('%.9g' % np.float32(x) for y in v for x in np.atleast_1d(y)); lines = []; mark = lambda k: np.array([tee[0] + 3 * k + .0317, tee[1] - 290 + .0173, tee[2] + .0419])
    for k, a in enumerate(rods):
        p = place(O[names[k]][3, :3]) if hole in (5, 8) and k < len(names) else mark(k); struct.pack_into('<3f', d, a + 0x50, *p); p = struct.unpack_from('<3f', d, a + 0x50)
        if k < max(len(names), 3 if hole == 4 else 1): lines.append('O %d ' % k + f3(p))
        if hole in (5, 8) and k < len(names): lines.append('B %d ' % k + f3(p))
    if hole == 1: m = O[names[0]]; lines.append('G 0 ' + f3(place(m[3, :3]), m[2, :3] * 5.2, abs(m[0, :3]) * .22 + abs(m[2, :3]) * 2.4 + [0, 1.55, 0]))
    if hole == 6: lines.append('C ' + f3(place(O['ship_crane_trigger'][3, :3]), place((37995, 60, 48348)), (0, 0, -1)))
    if hole == 4: lines += ['V ' + f3(place(m[3, :3]), m[2, :3], 39.6) for n, m in O.items() if n.startswith('street_intersection')]
    return lines
