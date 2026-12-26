"""level.py DONOR.level.bld LEVEL.stream OUT.level.bld [START OBJECT]: a story level of the first game in Waterhole (prototype, developers; the result holds the first game's data and is never shipped).
Next to OUT comes OUT.area for the game (source/runtime/native_mad1level.h).

World, textures, collision and coins come from the .stream file; characters, camera, display, sounds and the character switch from Waterhole, whose own scenery is hidden and whose story actors are parked.
The first game keeps parts of a level (cutscene rooms, bonus streets) thousands of units apart: areas. They are found by their collision and put side by side; a gate near the start of each leads to the next."""
import sys, os, struct, collections, re, json; H_ = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H_, H_ + '/../sm64_level', H_ + '/../costumes', H_ + '/../content']
import numpy as np, clump, world, mopp, golf_world, golf_visual as gv, golf_hole as gh, sm64_level as s
S = .0258
NAMES = (('ZebraTree_Bark', 'ZebrTree_Branches'), ('ZebraTree_Leaves',), ('Base_DryGrass_', 'Base_HippoGrass', 'Base_LionWall', 'Base_LionGrass', 'Base_BurmToGrass', 'Base_liongrass'))      # gv.Donor
N0 = np.full((16, 16, 4), (0, 128, 0, 128), 'u1')                                                   # flat normal map: x in alpha, y in green
for u_ in (1, 9): gv.FLAT[u_] = gv.FLAT2[u_] = ('n%d' % u_, N0)
for u_ in (4, 11): gv.FLAT2[u_] = ('n%d' % u_, N0)
gv.FLAT2[6] = ('lit6', gv.solid((255, 255, 255)))                                                     # baked light: red sun, green sky
FAR = (3000., -2000., 3000.)
KEEP = {'Alex', 'Gloria', 'Marty', 'Melman', 'Player Switcher', 'Player UI Controller', 'Camera Controller', 'Camera Shaker', 'Button_Icon_Manager', 'Clock Tick SFX Controller', 'Health Controller', 'Edge Climber', 'Attention Getter',
        '_SaveInfoManager', 'A Start of the Level', 'Mango_Thrown', 'Alex_MangoPickup', 'Melman_CopterBlur2', 'Gloria_BubbleShotProjectile', 'Gloria_AirBubble', 'Enemy Death Effects', 'Cam_SideToSide', 'Respawn_marker', 'Alex_RoarCone',
        'GenericTarget', 'Generic_MeasurementActor', 'scratch position actor', 'Home', 'DF_MelmanTarget'}
KEEP_START = ('Clothing_', 'hurt ', 'Hurt 0', 'viewportSettings_', 'Alex_Anims', 'Melman_Anims', 'Gloria_Anims', 'Marty_Anims', 'Button_')
PROPS = {'HayBale', 'garbage_can', 'janitor_cart', 'fort', 'fort_wall', 'Kick_gate', 'PressurePlate', 'jumpRing', 'Horizontal_jumpRing', 'powerstone_stage_new', 'bucket', 'zoovenir_alex_glove', 'zoovenir_alex_crown', 'zoovenir_gloria_flowers', 'zoovenir_marty_strawhat',
         'zoovenir_marty_glasses', 'zoovenir_gloria_starfish', 'zoovenir_melman_clock', 'zoovenir_melman_tissuebox', 'rubba_ducky', 'stuffed_bear'}     # models that just stand there; what moves, talks or is picked up is not in here
# start: the object of the first game where the level begins; who: the character; part: (first area, number of areas) of a level too big for one file
LEVELS = {'kingofny': dict(start='Marty Actor', who='Marty'), 'street': dict(start='Alex Actor', who='Alex'), 'escape': dict(start='checkpoint_x_martys_pen', who='Marty'), 'mutiny': dict(who='Marty'), 'beach': dict(start='Alex Actor', who='Alex'), 'lemurs': dict(start='Marty Actor', who='Marty'),
          'jungle': dict(start='Alex Actor', who='Alex'), 'coming': dict(start='Marty Actor', who='Marty', part=(0, 2)), 'coming2': dict(start='Melman Actor', who='Melman', part=(2, 9)), 'banquet': dict(start='Gloria Actor', who='Gloria'), 'rescue': dict(start='Alex Actor', who='Alex'), 'battle': dict(start='Alex Actor', who='Alex')}


def islands(P, gap=1500.):
    """number of the area of every point (clusters with more than about gap units between them)"""
    q = np.floor(P / gap).astype(int); cells, inv = np.unique(q, axis=0, return_inverse=True); inv = inv.reshape(-1); at = {tuple(c): i for i, c in enumerate(cells.tolist())}; lab = -np.ones(len(cells), int); n = 0; near = [(a, b, c) for a in (-1, 0, 1) for b in (-1, 0, 1) for c in (-1, 0, 1)]
    for i in range(len(cells)):
        if lab[i] >= 0: continue
        todo = [i]; lab[i] = n
        while todo:
            x, y, z = cells[todo.pop()].tolist()
            for a, b, c in near:
                j = at.get((x + a, y + b, z + c))
                if j is not None and lab[j] < 0: lab[j] = n; todo.append(j)
        n += 1
    return lab[inv], n


class Places:
    """where the areas of the first game go"""
    LEAST = 150                                                                                        # triangles; smaller ones are leftovers of cutscenes
    def __init__(m, V, T, part=None):
        lab, n = islands(V[T[:, 0]]); size = np.bincount(lab); order = [i for i in np.argsort(-size, kind='stable') if size[i] >= m.LEAST]; m.box = []; m.to = []; m.lab = np.full(len(T), -1); boxes = []; m.keep = []
        for k, i in enumerate(order): p = V[np.unique(T[lab == i][:, :3])]; boxes.append((p.min(0), p.max(0))); m.lab[lab == i] = k
        a, c = part or (0, len(order)); m.keep = [a <= k < a + c for k in range(len(order))]; put = []                                      # put: (x0, z0, x1, z1) in meters
        for k, (lo, hi) in enumerate(boxes):
            w = (hi - lo)[[0, 2]] * S / 2 + 30; best = (0., 0.)
            if m.keep[k] and put:                                                                     # as near to the middle as there is room
                cand = [(0., 0.)] + [(x, z) for q in put for x in (q[0] - w[0], q[2] + w[0], (q[0] + q[2]) / 2) for z in (q[1] - w[1], q[3] + w[1], (q[1] + q[3]) / 2)]
                best = min((c for c in cand if all(c[0] + w[0] <= q[0] + .01 or c[0] - w[0] >= q[2] - .01 or c[1] + w[1] <= q[1] + .01 or c[1] - w[1] >= q[3] - .01 for q in put)), key=lambda c: max(abs(c[0]) + w[0], abs(c[1]) + w[1]))
            if m.keep[k]: put.append((best[0] - w[0], best[1] - w[1], best[0] + w[0], best[1] + w[1]))
            m.box.append((lo, hi)); m.to.append((best[0], 0., best[1])); print('area', k, size[order[k]], 'triangles, m', ((hi - lo) * S).round().tolist(), '->', np.round(best).tolist() if m.keep[k] else 'left out')
        m.lo, m.hi = (np.stack([b[i] for b in m.box]) for i in (0, 1)); m.org = (m.lo + m.hi) / 2 * [1, 0, 1]; m.org[:, 1] = [lo[1] if abs(lo[1]) > 4000 else 0 for lo in m.lo]; m.to = np.array(m.to)
    def near(m, p):
        """(area, distance to its box in units) of points n*3"""
        p = np.asarray(p, float).reshape(-1, 3); d = np.stack([np.linalg.norm(np.maximum(np.maximum(m.lo[k] - p, p - m.hi[k]), 0), axis=1) for k in range(len(m.lo))]); k = d.argmin(0); return k, d[k, np.arange(len(p))]
    def move(m, p, k): p = np.asarray(p, float); return (p - m.org[k]) * S + m.to[k]


def models(data, names):
    """the placed models with these names as one part of the world, in the first game's coordinates"""
    out = [[], [], [], []]; M = []; n = 0; have = {}; count = collections.Counter()
    for obj, script, dff, mat in clump.placed(data):
        k = dff.rsplit('.', 1)[0]
        if k not in names: continue
        if k not in have: have[k] = clump.model(data, dff)
        P, N, U, C, T, m = have[k]; count[k] += 1; T = T.copy(); T[:, 3] = [len(M) + x for x in T[:, 3]]; T[:, :3] += n; M += m; n += len(P)
        out[0].append(P @ mat[:3, :3] + mat[3, :3]); out[1].append((C * np.array([.5, .5, .5, 1])).astype('u1')); out[2].append(U); out[3].append(T)
    if not M: return None
    P, C, U, T = map(np.concatenate, out); u = list(dict.fromkeys(M)); T[:, 3] = np.array([u.index(x) for x in M])[T[:, 3]]; print('props', dict(count)); return P, C, U, T, u


def blocked(P, a, b):
    """does a triangle (P n*3*3) lie between a and b?"""
    dr = b - a; e1, e2 = P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]; h = np.cross(dr, e2); det = (e1 * h).sum(1); ok = np.abs(det) > 1e-9; f = 1 / np.where(ok, det, 1); q0 = a - P[:, 0]; u = f * (q0 * h).sum(1); q = np.cross(q0, e1); v = f * (q @ dr); t = f * (e2 * q).sum(1)
    return bool((ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0) & (t < 1)).any())


def ring(at, face, r=1.35, w=.16):
    """a gate: a ring that stands on the ground at `at` (meters) and is seen from the direction `face`; (P, C, U, T)"""
    f = np.array([face[0], 0, face[1]]); f /= np.linalg.norm(f); side = np.array([f[2], 0, -f[0]]); up = np.array([0, 1., 0]); P = []; U = []; T = []; n, k = 32, 8
    for i in range(n):
        a = 2 * np.pi * i / n; d = side * np.cos(a) + up * np.sin(a)
        for j in range(k): b = 2 * np.pi * j / k; P.append(at + up * (r + w) + d * (r + w * np.cos(b)) + f * w * np.sin(b)); U.append((i / 4, j / k))
    for i in range(n):
        for j in range(k): q = [i * k + j, i * k + (j + 1) % k, (i + 1) % n * k + (j + 1) % k, (i + 1) % n * k + j]; T += [(q[0], q[1], q[2], 0), (q[0], q[2], q[3], 0)]
    return np.array(P), np.full((len(P), 4), 255, 'u1'), np.array(U), np.array(T)


def panorama(P, C, U, T, M, X, w=1024, h=512):
    """the sky as seen from its middle: a picture h*w (u around, v from the top down)"""
    lo, hi = P.min(0), P.max(0); eye = (lo + hi) / 2; eye[1] = 0 if lo[1] < 0 < hi[1] and hi[1] > .3 * (hi - lo)[0] else eye[1]; Q = P - eye; a = (np.arange(w) + .5) / w * 2 * np.pi; b = (np.arange(h) + .5) / h * np.pi
    D = np.stack([np.sin(b)[:, None] * np.sin(a), np.cos(b)[:, None] * np.ones(w), np.sin(b)[:, None] * np.cos(a)], 2).reshape(-1, 3); out = np.zeros((h * w, 3)); hits = []
    for t in T:
        p = Q[t[:3]]; c = p / np.linalg.norm(p, axis=1)[:, None]; m = c.sum(0); m /= np.linalg.norm(m) + 1e-9; near = np.nonzero(D @ m >= (c @ m).min() - .002)[0]; dr = D[near]; e1, e2 = p[1] - p[0], p[2] - p[0]; x = np.cross(dr, e2); det = x @ e1
        f = 1 / np.where(np.abs(det) < 1e-9, np.inf, det); u = f * (x @ -p[0]); q = np.cross(-p[0], e1); v = f * (dr @ q); z = f * (e2 @ q); ok = (u >= -1e-4) & (v >= -1e-4) & (u + v <= 1.0001) & (z > 0)
        if not ok.any(): continue
        u, v = u[ok, None], v[ok, None]; uv = U[t[0]] * (1 - u - v) + U[t[1]] * u + U[t[2]] * v; col = C[t[0]] * (1 - u - v) + C[t[1]] * u + C[t[2]] * v; im = X.get(M[t[3]]); im = gv.solid((255, 255, 255)) if im is None else im; H, W_ = im.shape[:2]
        px = im[(np.floor(uv[:, 1] * H).astype(int)) % H, (np.floor(uv[:, 0] * W_).astype(int)) % W_].astype(float); hits.append((near[ok], z[ok], px[:, :3] * np.minimum(col[:, :3] / 128, 2), px[:, 3] / 255 * col[:, 3] / 255))
    if hits:                                                                                          # far to near
        i, z, c, al = (np.concatenate(x) for x in zip(*hits)); o = np.lexsort((-z, i)); i, c, al = i[o], c[o], al[o]; first = np.r_[True, i[1:] != i[:-1]]; n = np.arange(len(i)) - np.maximum.accumulate(np.where(first, np.arange(len(i)), 0))
        for k in range(n.max() + 1): s_ = n == k; out[i[s_]] = out[i[s_]] * (1 - al[s_, None]) + c[s_] * al[s_, None]
    return np.dstack([out.reshape(h, w, 3).clip(0, 255), np.full((h, w), 255)]).astype('u1')


def dome(r=1250., n=48, k=24):
    v = np.zeros((k + 1) * (n + 1), gv.VERT); a, b = np.meshgrid(np.arange(n + 1) / n, np.arange(k + 1) / k); a, b = a.reshape(-1), b.reshape(-1); d = np.stack([np.sin(b * np.pi) * np.sin(a * 2 * np.pi), np.cos(b * np.pi), np.sin(b * np.pi) * np.cos(a * 2 * np.pi)], 1)
    v['p'] = d * r; v['c'] = (127, 127, 127, 255); v['uv'][:, 0] = np.stack([a, b], 1); v['uv'][:, 1] = v['uv'][:, 0]; v['n'] = -d; v['t'] = (1, 0, 0); v['b'] = (0, 0, 1); i = (np.arange(k)[:, None] * (n + 1) + np.arange(n)).reshape(-1)
    return v, np.concatenate([np.stack([i, i + 1, i + n + 2], 1), np.stack([i, i + n + 2, i + n + 1], 1)])


def main():
    src, stream, out = sys.argv[1:4]; test = sys.argv[4:]; name = os.path.basename(out).split('.')[0]; name = name if name in LEVELS else os.path.basename(stream).split('.')[0]; name = os.environ.get('PART', name); cfg = LEVELS[name]
    L = gh.level(src); d = bytearray(L.d); data = open(stream, 'rb').read(); W = golf_world.visible(stream); X = golf_world.textures(stream); low = {k.lower(): k for k in X}; col = next(v for k, v in world.load(stream).items() if k.endswith('_Col'))
    V = np.array(col[0]); T = np.array([(a + v, b + v, c + v, x + m) for (a, b, c, x), v, m in col[1]]); acts = clump.placed(data); pl = Places(V, T, cfg.get('part')); keep = [k for k, x in enumerate(pl.keep) if x]
    # ---- collision
    use = np.isin(pl.lab, keep); T1 = T[use]; P = pl.move(V[T1[:, :3]].reshape(-1, 3), np.repeat(pl.lab[use], 3)); u, inv = np.unique(P.round(3), axis=0, return_inverse=True); T2 = inv.reshape(-1, 3); ok = (T2[:, 0] != T2[:, 1]) & (T2[:, 1] != T2[:, 2]) & (T2[:, 0] != T2[:, 2]); T2, M, A2 = T2[ok], T1[ok, 3], pl.lab[use][ok]
    gh.write_collision(d, u, T2, np.zeros(len(T2), int)); print('collision', len(u), len(T2)); tri = u[T2]; T3 = np.c_[T2, M]
    def ground(p, above=1.5, below=8.):
        h, _ = gh.floor(u, T3, p[0], p[2], p[1] + above); return None if h is None or h < p[1] - below else h
    def place(p, **k):
        """a point of the first game: (area, meters) if it lies over the ground of an area that is used"""
        i, far = (x[0] for x in pl.near(p)); 
        if far > 50 or not pl.keep[i]: return None
        q = pl.move(p, i); h = ground(q, **k); return None if h is None else (int(i), q, h)
    def beside(c, r0, r1, away=()):
        """free ground r0..r1 meters from c, seen from there, not near the points of away"""
        for r in np.arange(r0, r1, 1.):
            for w in (45, -45, 67.5, -67.5, 90, -90, 22.5, -22.5, 112.5, -112.5, 135, -135, 0, 157.5, -157.5, 180):
                q = c + r * np.array([np.sin(np.radians(w)), 0, np.cos(np.radians(w))]); h = ground(q, 1.2, 1.5)
                if h is None or abs(h - c[1]) > 1.2 or any(np.linalg.norm(q[[0, 2]] - o[[0, 2]]) < 4 for o in away): continue
                q[1] = h
                if not blocked(tri, c + [0, 1., 0], q + [0, 1., 0]) and not blocked(tri, q + [0, .3, 0], q + [0, 3.2, 0]) and all((g := ground(q + o, 1.2, 1.5)) is not None and abs(g - h) < .5 for o in np.array([[1., 0, 0], [-1, 0, 0], [0, 0, 1], [0, 0, -1]])): return q
        return None
    # ---- where each area begins
    want = [cfg.get('start')] + ['%s Actor' % n for n in ('Alex', 'Marty', 'Gloria', 'Melman')]; score = lambda n: next((i for i, k in enumerate(want) if k == n), None); start = {}
    cand = [(0 if test and n == test[0] else 1 + score(n) if score(n) is not None else 10 if re.match(r'(Marty_|Alex_|Melman_|Gloria_)?Check ?[Pp]oint[ _]*0*[01]?$', n) else 20 if re.search(r'start|check ?point', n, re.I) else 30 if 'coin' in m.lower() else 40 if m else 99, n, mat[3, :3]) for n, sc, m, mat in acts]
    order = sorted((x for x in cand if x[0] < 99), key=lambda x: (x[0], [int(y) if y.isdigit() else y for y in re.split(r'(\d+)', x[1])] if x[0] else []))
    for turn in range(3):                                                                              # first without the cutscenes' own marks and with room for the camera (behind the player = -z)
        for k, n, p in order:
            q = place(p)
            if not q or q[0] in start or k >= 10 and turn < 2 and re.search(r'cutscene|starter|^(end)?cs_', n, re.I): continue
            at = q[1].copy(); at[1] = q[2]
            if not blocked(tri, at + [0, .3, 0], at + [0, 2.2, 0]) and (k < 10 or turn or not blocked(tri, at + [0, 1.5, 0], at + [0, 2.3, -5.])) and (turn == 2 or beside(at, 6, 16) is not None): start[q[0]] = (at, n)
    areas = [k for k in keep if k in start]; first = next((k for k in areas if start[k][1] == (test[0] if test else cfg.get('start'))), areas[0]); areas.sort(key=lambda k: k != first); print('starts', [(k, start[k][1], start[k][0].round(1).tolist()) for k in areas])
    # ---- actors: story away, then the ones that get a new job
    A = {L.name(a): a for a in L.find('ActorInfo')}; put = lambda a, p: struct.pack_into('<3f', d, a + 0x50, *p); script = lambda a: (L.name(L.ptr(a + 0x104) or 0) or '').split('/')[-1]
    for k, a in A.items():
        if k not in KEEP and not (k or '').startswith(KEEP_START): put(a, FAR)
    put(A['Reset Point_post_marty'], start[first][0])
    by = lambda n: [a for k, a in sorted(A.items(), key=lambda x: str(x[0])) if script(a) == n]; lines = []; gates = []
    gate = {k: beside(start[k][0], 6, 16) for k in areas}; gate = {k: beside(start[k][0], 3, 6) if g is None else g for k, g in gate.items()}; areas = [k for k in areas if k == first or gate[k] is not None]; totems = by('Switcher.ai')
    if len(areas) == 1: gate = {}
    for i, k in enumerate(areas):
        c, n = start[k]; lines.append('A %.2f %.2f %.2f %.1f %s' % (*c, u[T2[A2 == k]][..., 1].min() - 12, n)); away = [c]; g = gate.get(k)
        if g is not None: gates.append((g, c)); away.append(g); lines.append('P %.2f %.2f %.2f %d' % (*g, (i + 1) % len(areas)))
        t = beside(c, 5, 16, away) if totems else None
        if t is not None: put(totems[0], t); d[totems[0] + 0x128:totems[0] + 0x138] = L.d[A['Treetop Switcher'] + 0x128:A['Treetop Switcher'] + 0x138]; totems.pop(0)      # the other two only appear with the story
    print('gates', len(gates), 'of', len(areas), '| totems placed', 3 - len(totems))
    def spread(actors, places, what):
        got = [q for q in (place(p, below=12.) for p in places) if q]; step = max(1, len(got) / max(1, len(actors))); got = [got[int(i * step)] for i in range(min(len(actors), len(got)))]; [put(a, q[1]) for a, q in zip(actors, got)]; print(what, len(got), 'of', len(places))
    mats = lambda f: [mat[3, :3] for n, sc, m, mat in acts if f(n, m)]
    spread(by('Generic_Coin.ai'), mats(lambda n, m: 'coin' in m.lower() and 'coin' in n.lower()), 'coins'); print(collections.Counter(script(a) for a in A.values() if 'epper' in script(a) or 'ango' in script(a) or 'ealth' in script(a)))
    s.disable_bnw_grass(d, L)
    # ---- visible world: the donor's away
    dn = gv.Donor(L, d, NAMES, True); used = {x[1] for v in dn.slots.values() for x in v}; more = 0
    for g in L.find('igGeometry'):                                                                  # water and foam have vertices of another make: judged by their boxes
        at_ = s._list_elements(L, L.ptr(g + 0x20), 'igGeometryAttr') if L.ptr(g + 0x20) else []; box = L.ptr(g + 0xc)
        if g in used or not at_ or not box: continue
        lo, hi = np.array(struct.unpack_from('<6f', L.d, box + 8)).reshape(2, 3)
        if np.abs(lo + hi).max() > 12 and L.ptr(at_[0] + 0x14): dn.hide(L.ptr(at_[0] + 0x14)); more += 1
    # ---- the first game's in: only triangles that belong to an area that is used, 500 m around it (skyline)
    parts = {k: v for k, v in W.items() if k in ('Opaque', 'NoShadow', 'Trans', 'YonIgnore')}; pr = models(data, PROPS)
    if pr: parts['Props'] = pr
    for k, (P, C, U, T_, M_) in list(parts.items()):
        i, far = pl.near(P[T_[:, 0]]); ok = np.isin(i, keep) & (far < 20000); parts[k] = (P, C, U, T_[ok], [low.get(m.lower(), m) for m in M_])
    def tri_move(p):
        """corners of triangles, three by three: a triangle stays whole"""
        return pl.move(p, np.repeat(pl.near(p.reshape(-1, 3, 3)[:, 0])[0], 3))
    lum = [(np.linalg.norm(np.cross(P[t[:, 1]] - P[t[:, 0]], P[t[:, 2]] - P[t[:, 0]]), axis=1), C[t[:, 0], :3].max(1).astype(float) * np.array([X[M[j]][..., :3].max(2).mean() / 128 if M[j] in X else 1 for j in range(len(M))])[t[:, 3]]) for P, C, U, t, M in parts.values() if len(t)]
    a_, l_ = np.concatenate([x[0] for x in lum]), np.concatenate([x[1] for x in lum]); l_ = (a_ * l_).sum() / a_.sum(); bright = .85 * float(np.clip(115 / l_, 1, 2)); lift = 10 if l_ < 85 else 0; print('light %.0f -> bright %.2f' % (l_, bright))
    if gates:
        G = [ring(g, (c - g)[[0, 2]]) for g, c in gates]; n = 0; P = []; TT = []
        idx = [next(k for k in areas if start[k][0] is c) for _, c in gates]
        for (p, c, uv, t), a in zip(G, idx): P.append((p - pl.to[a]) / S + pl.org[a]); t = t.copy(); t[:, :3] += n; n += len(p); TT.append(t)
        yy, xx = np.mgrid[:64, :64]; stripe = ((xx + yy) // 16 % 2)[..., None]; X['mad1_gate'] = np.where(stripe, np.array([255, 170, 20, 255]), np.array([255, 235, 120, 255])).astype('u1')
        parts['Gates'] = (np.concatenate(P), np.concatenate([g[1] for g in G]), np.concatenate([g[2] for g in G]), np.concatenate(TT), ['mad1_gate'])
    if 'Sky' in W:
        P, C, U, T_, M_ = W['Sky']; pic = panorama(P, C, U, T_, [low.get(m.lower(), m) for m in M_], X); v, ix = dome(); dn.mesh('sky', {0: ('sky', pic)}, v, ix)
    rep = gv.fill(dn, parts, X, [((-1e9, 1e9, -1e9, 1e9), tri_move)], parts=tuple(parts), most=5000, bright=bright, lift=lift); print('drawn', sum(r[3] for r in rep), 'triangles in', len(dn.log), 'meshes; hidden', more)
    if os.environ.get('MESHES'): json.dump(dn.log, open(os.environ['MESHES'], 'w'))
    d = dn.finish(); print('added', [len(a) >> 10 for a in dn.more], 'KB; left', {k: len(v) for k, v in dn.slots.items()}, len(dn.free)); tmp = out + '.tmp'; open(tmp, 'wb').write(d); open(out.rsplit('.level', 1)[0] + '.area', 'w').write('\n'.join(lines) + '\n')
    # ---- start script: always the block that puts the chosen character at the reset point
    from igs import Edit, rc; e = Edit(tmp); u_ = e.u; sc = e.script(next(u_.name(x) for x in u_.find('ScriptInfo') if u_.name(x).endswith('/Starting Cutscene.ai'))); cl = [u_.obj_class(o) for o in sc.ops]
    who = e.one('ActorInfo', cfg['who']); point = e.one('ActorInfo', 'Reset Point_post_marty'); b = [pc for pc, c in enumerate(cl) if c == 'OpUserBehavior']
    block = [pc for pc in b if any(cl[q] == 'OpSpawn' and point in e.reach(sc.ops[q]) for q in range(pc, pc + 4)) and any(sc.vars['PLAYER TO SPAWN'] in e.reach(sc.ops[q]) for q in range(pc, pc + 9))][0]
    sets = [pc for pc, c in enumerate(cl) if c == 'OpSetBehavior' and sc.ops[block] in e.reach(sc.ops[pc])][0]; assert cl[sets + 1] == 'OpFlowBehavior'
    pick = [pc for pc in e.pcs(sc, 'OpSetReference', sc.vars['PLAYER TO SPAWN']) if any(u_.obj_class(x) == 'ActorInfo' for x in e.reach(sc.ops[pc]))][0]; old = next(x for x in e.reach(sc.ops[pick]) if u_.obj_class(x) == 'ActorInfo')
    at = min(pc for pc in range(b[0], b[1]) if cl[pc] == 'OpCheckValue'); ar = u_.list_info(sc.oplist)[0]                                   # nothing behind `at` runs any more: three pointers of the list are enough
    print('script', dict(block=block, sets=sets, pick=pick, at=at, n=len(cl), old=u_.name(old)))
    for k, pc in enumerate((pick, sets, sets + 1)): e.poke(ar + 4 * (at + k), sc.ops[pc])
    e.poke(sc.ops[sets + 1] + rc.BRANCH_OFF, 0xffffffff)
    if old != who: e.retarget(sc.ops[pick], old, who)
    e.save(out); os.remove(tmp)


if __name__ == '__main__': main()
