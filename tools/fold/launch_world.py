"""Put the scenery and the ground of Prepare2Launch_Plane into Prepare2Launch (LEVEL-MERGE-NOTES.md, "One file for both halves").

Both levels were built around one origin (the plane stands 1400 to the west), so nothing has to be moved. A level has one TFBWorldInfo: a scene group with one child
per set of lights, and one Havok block at +0x18 with a single tfbSimpleMeshShape for the ground."""
import os, struct, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
for d in ('costumes', 'mango_uttp', 'sm64_level', 'mad1', 'content'): sys.path.insert(0, os.path.join(HERE, '..', d))
from igzappend import Job, align  # noqa: E402
import mopp, sm64_level  # noqa: E402

REUSE = {'ScriptInfo', 'ActorInfo', 'ModelInfo', 'TFBBodyInfo', 'TFBAnimationInfo', 'igImage2', 'SoundInfo', 'ValueInfo', 'StringInfo', 'SpriteInfo', 'CameraInfo', 'ScriptSet', 'ScriptReference',
         'PlacementReference', 'FontInfo', 'ParticleInfo', 'DirectionalLightInfo'}


def names(u):
    """{(class, name, how many of that name before it): object}"""
    m, n = {}, {}
    for a in sorted(u.objects):
        if u.name(a): k = (u.obj_class(a), u.name(a)); i = n.get(k, 0); n[k] = i + 1; m[k + (i,)] = a
    return m


def ground(d):
    """(corners in the world, triangles with their fourth number, materials, layout)"""
    L = sm64_level._find_havok_collision_layout(bytes(d)); ds, so = L['data_start'], L['data_start'] + L['shape_off']; n = [struct.unpack_from('<I', d, so + o)[0] for o in (0x48, 0x54, 0x60)]
    a = L['arrays']; at = np.array(struct.unpack_from('<3f', d, ds + L['rigid_off'] + 0xE0 + 48))
    return (np.frombuffer(d, '<f4', n[0], ds + a['vertices']).reshape(-1, 3) + at, np.frombuffer(d, '<u2', n[1], ds + a['triangles']).reshape(-1, 4).copy(),
            np.frombuffer(d, 'u1', n[2], ds + a['materials']).copy(), L, at)


def merged_ground(g, p, inside):
    """g's Havok block with p's triangles added: the arrays and the search tree go behind the block's data, the old ones are blanked"""
    V, T, M, L, at = ground(g); V2, T2, M2, _, _ = ground(p); keep = inside(V2[T2[:, :3]].mean(1)); T2, M2 = T2[keep], M2[keep]
    T2[:, :3] += len(V); W = np.concatenate((V, V2)) - at;      # (all of p's corners in their order: the launcher makes this list from the player's file, see moved()
    X = np.concatenate((T, T2)); Y = np.concatenate((M, M2))
    if len(W) > 65535: raise SystemExit(f'{len(W)} corners')
    W = W.astype('<f4'); X = X.astype('<u2')
    b, ds = L['base'], L['data_start']; head = b + 0x40 + 2 * 0x30 + 20; F = list(struct.unpack_from('<7I', g, head)); size = F[0] + F[6]; blk = bytearray(g[b:b + size]); D = F[0]
    U = lambda o: struct.unpack_from('<I', blk, o)[0]
    code_obj = next(t for _, a, _, t in L['global_entries'] if a == L['query_off'] + 0x10); code, org, scale = mopp.build(W.astype(float), X.astype(int))
    ok, out, _ = mopp.check(code, org, scale, W.astype(float), X.astype(int)); print(f'ground: {len(W)} corners, {len(X)} triangles, tree {len(code)} bytes, each once {ok}, sticks out {out:.3f}')
    if not ok: raise SystemExit('search tree')
    shape = L['shape_off']; new, where = bytearray(), {}
    for slot, cnt, old, data, n in ((shape + 0x44, shape + 0x48, 4, W.tobytes(), W.size), (shape + 0x50, shape + 0x54, 2, X.tobytes(), X.size), (shape + 0x5c, shape + 0x60, 1, Y.tobytes(), Y.size), (code_obj + 0x20, code_obj + 0x24, 1, code, len(code))):
        new += b'\0' * (-len(new) % 16); where[slot] = F[1] + len(new); k = U(D + cnt); o = next(U(q + 4) for q in range(D + F[1], D + F[2], 8) if U(q) == slot)
        blk[D + o:D + o + k * old] = bytes(k * old); struct.pack_into('<2I', blk, D + cnt, n, 0xc0000000 | n); new += data
    if F[1] % 16: raise SystemExit('data end')
    new += b'\0' * (-len(new) % 16)
    for q in range(D + F[1], D + F[2], 8):
        if U(q) in where: struct.pack_into('<I', blk, q + 4, where.pop(U(q)))
    if where: raise SystemExit('local fixups')
    struct.pack_into('<3f', blk, D + code_obj + 0x10, *org); struct.pack_into('<f', blk, D + code_obj + 0x1c, scale); lo, hi = W.min(0), W.max(0)
    r = blk[:D + F[1]] + new + blk[D + F[1]:]; struct.pack_into('<6I', r, head - b + 4, *[x + len(new) for x in F[1:]])
    return bytes(r), (lo, hi)


def moved(ground_file, plane_file):
    """the lists of plane_file (an ORIGINAL level) as merged_ground() writes them, for the "moved" of a patch: corners from one origin to the other, triangles with the ground's corners before theirs"""
    V, _, _, _, at = ground(open(ground_file, 'rb').read()); d = open(plane_file, 'rb').read(); V2, T2, _, L, at2 = ground(d); a, ds = L['arrays'], L['data_start']
    return [{'off': int(ds + a['vertices']), 'n': len(V2), 'corners': True, 'from': at2.tolist(), 'to': at.tolist()}, {'off': int(ds + a['triangles']), 'n': len(T2), 'by': len(V)}]


def add_world(e, w, inside):
    """e: igs.Edit of the ground level, w: Level of the plane. Returns the Job (the plane's other things are to share its pictures)."""
    u, app = e.u, e.app; app.records_ok = True; app.many = []; ours, theirs = names(u), names(w); key = {a: k for k, a in theirs.items()}
    info = lambda l: next(a for a in l.objects if l.obj_class(a) == 'TFBWorldInfo'); P = lambda l, a, o: l.resolve(l.word(a + o)); kids = lambda l, g: P(l, g, 0x1c); items = lambda l, x: [l.resolve(l.word(l.list_info(x)[0] + 4 * i)) for i in range(l.list_info(x)[1])]
    a, b = info(u), info(w); sa, sb = P(u, a, 0x28), P(w, b, 0x28); ga, gb = P(u, sa, 0x14), P(w, sb, 0x14)
    def sky(n): return any(w.name(x) in ('SkyOuter', 'Clouds') for x in items(w, kids(w, n)))
    add = [n for n in items(w, kids(w, gb)) if not sky(n)]; pics = items(w, P(w, sb, 0x3c)); sys.setrecursionlimit(10000)
    def edge(x):
        k = key.get(x); return ('u', ours[k]) if k in ours and k[0] in REUSE else None
    j = app.add(Job(w, add, boundary=edge, top=False, label='scenery')); from igs import Ref
    e._extend(kids(u, ga), [Ref(j, n) for n in add])
    data, box = merged_ground(u.d, w.d, inside); blob = app.new_blob(data)
    def post(app):
        o = a - u.sec1; struct.pack_into('<2I', app.sec, o + 0x14, 0x90000000 | len(data), blob[1])
    app.post(post); return j
