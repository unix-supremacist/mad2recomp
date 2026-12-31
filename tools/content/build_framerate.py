"""build_framerate.py BASE_DIR OUT_DIR [LEVEL...]: script arithmetic that only fits 60 frames a second (PHYSICS-NOTES.md).

The scripts multiply what they do every frame by System.Frame Rate Scale (frame time * 60). Two kinds of lines get it wrong:
- pushes that happen ONCE (Mort's see-saws and rollers, the kicks of Prepare2Launch, the roller of FixThePlane): 55 * scale is 55 at 60 fps, 37 at 90 and
  330 at 10. The operator of the product becomes NO_OP, so the plain number is used: the 60 fps behaviour (the moles: twice that, CONSOLE below).
- the golf ball stop: speed / (1.05 * scale) every frame, which makes the ball FASTER above 63 fps. Becomes speed / (1 + Golf_Stop * scale), Golf_Stop = 0.05.
And Mort_Player.ai brakes him by a fixed 0.1 / 0.2 per frame above his top speed while the push of the stick is scaled, so rolling is faster at 25 and 30 fps
(PAL and US PlayStation 2) than at 60, and at 90 he never gets past the top speed. The brakes get the scale: the 60 fps behaviour everywhere."""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key, ihash      # noqa: E402
import frametime                         # noqa: E402
SCALE = ihash('System.Frame Rate Scale'); NO_OP, ADD, MINUS, MULT = 0xffffffff, 0, 1, 2
f32 = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]


BTN_X, BTN_Y, BTN_B = 0xb89e3c72, 0xb289c7f3, 0x3a886025      # buttons in the scripts (CHEAT-REVERSE.md): action 2, action 3, cancel; X and Y tried in the game


class Lines:
    def __init__(self, path):
        self.path = path; self.e = Edit(path); u = self.u = self.e.u; k = u.ext_keys.index(SCALE); self.scale = set()
        for x in u.objects:
            li = u.list_info(x)
            if li and li[2] == 4 and li[1] == 1 and u.word(li[0]) == 0x80000000 | k: self.scale.add(x)
        self.par = {}
        for x in u.objects:
            for o in range(8, u.osize(x), 4):
                t = u.ptr(x + o)
                if t and t in u.objects: self.par.setdefault(t, []).append(x)
        self.script = {}                                          # op -> (script, pc)
        for s in u.objects:
            if u.obj_class(s) == 'ScriptInfo' and u.name(s) and not u.name(s).startswith('^'):
                try: sc = self.e.script(u.name(s))
                except (Exception, SystemExit): continue
                for pc, op in enumerate(sc.ops): self.script[op] = (sc, pc)

    def products(self, cls):
        """(op, product, its other factor) of every op of class cls that multiplies something by the scale"""
        u = self.u
        for x in sorted(u.objects):
            if u.obj_class(x) != 'ValueRHSVariant' or u.ptr(x + 0x10) not in self.scale or u.word(x + 0xc) != MULT: continue
            a = u.ptr(x + 8); v = None
            if u.obj_class(a) == 'RHSValueStack' and u.word(a + 8) == 0: v = u.word(a + 0x20)
            for op in self.par.get(x, []):
                if u.obj_class(op) == cls: yield op, x, v


def once(path, out, want, times=1):
    """want: [(script name ending, {factor: how many lines})]; every such line must be there. times: the numbers get this many times as large"""
    L = Lines(path); d = bytearray(open(path, 'rb').read()); n = 0; left = {(s, k): c for s, w in want for k, c in w.items()}; done = set()
    for op, x, v in L.products('OpDisplace'):
        sc = L.script.get(op); nm = L.u.name(sc[0].si) if sc else ''
        for (s, k), c in left.items():
            if nm.endswith(s) and (k == v or (k == 'my ID' and v is None)):
                left[(s, k)] -= 1; n += 1
                if x in done: pass
                elif times == 1: d[x + 0xc:x + 0x10] = struct.pack("<I", NO_OP)
                else:      # times a plain number of the level instead of the frame time (+4 = reference count)
                    c2 = L.u.ptr(x + 8); T = next(y for y in sorted(L.par) if L.u.obj_class(y) == 'RHSValueStack' and L.u.word(y + 8) == 0 and L.u.word(y + 0x20) == times and L.u.osize(y) == L.u.osize(c2) and L.u.word(y + 0x1c) == L.u.word(c2 + 0x1c))
                    r, = struct.unpack_from('<I', d, T + 4); d[T + 4:T + 8] = struct.pack('<I', r + 1); d[x + 0x10:x + 0x14] = struct.pack('<I', L.u.word(x + 8) - c2 + T)
                done.add(x)
                assert set(L.par[x]) <= {o for o, _, _ in L.products('OpDisplace')}, 'product shared with something else'
    assert not any(left.values()), (path, left)
    for name, (was, now) in WALK.get(os.path.basename(path).split('.')[0], {}).items():
        at = L.u.ptr(L.u.find('ActorInfo', name)[0] + 0x148) + 0xc; assert struct.unpack_from('<3f', d, at) == was, (name, struct.unpack_from('<3f', d, at)); struct.pack_into('<3f', d, at, *now)
    open(out, 'wb').write(d); print(os.path.basename(path), n, 'pushes')


def golf(path, out):
    L = Lines(path); e = L.e; u = L.u
    h = [(op, x, v) for op, x, v in L.products('OpSetValue') if v is not None and v in (f32(1.05),)]
    assert len(h) == 1, (path, [(hex(o), v) for o, _, v in h]); op, x, v = h[0]; sc, pc = L.script[op]
    div = next(y for y in e.reach(sc.ops[pc + 1]) if u.obj_class(y) == 'ValueRHSVariant' and u.word(y + 0xc) == 3); X = u.ptr(div + 0x10)
    plus = e.op(op, repl=None, lit={v: f32(1.0)}); j = plus.ref.job                 # x = 1.0 + x behind x = 0.05 * scale
    assert len(L.par[u.ptr(x + 8)]) == 1 == len(L.par[x])                          # the 1.05 is this line's own
    e.poke((Ref(j, x), 0xc), ADD); e.poke((Ref(j, x), 0x10), e._off(X)); e.poke(X + 4, u.word(X + 4) + 1)      # (+4 = reference count)
    G = json.load(open(os.path.join(os.path.dirname(out), 'global_index.json'))); P = G['places']      # x = Golf_Stop * scale (0.05, stays as it is)
    e.poke(x + 8, e.clone(u.ptr(x + 0x10), ext={SCALE: glob_key(G['Golf_Stop'])}))
    e.insert(sc, pc + 1, [plus])
    # Two more ball cheats, each on its own: the same lines again (cheat is on; button held; braking; sound) with another cheat, button and strength. The divisor is Golf_Div72 / Golf_DivNow * 1.05
    # and comes ready from the program (native_timestep.h), so without the "1 +". Ball Slow = the game's own Ball Stop, B; Ball Speed X; Ball Stop Y.
    exts = lambda o: {u.ext_keys[w & 0xffffff] for y in e.reach(o) | {o} for li in [u.list_info(y)] if li for i in range(li[1]) for w in [u.word(li[0] + 4 * i)] if w >> 31 and (w & 0xffffff) < len(u.ext_keys)}
    cls = lambda n: u.obj_class(sc.ops[n]); c0 = pc - 2; c1 = sc.br(c0); assert cls(c0) == cls(c0 + 1) == 'OpCheckValue' and sc.br(c0 + 1) == c1 and glob_key(P['DF_Minigames_Minigolf_Stop']) in exts(sc.ops[c0]) and BTN_B in exts(sc.ops[c0 + 1]), (path, pc)
    near = [n for n in range(pc, len(sc.ops)) if cls(n) == 'OpCheckValue' and any(u.obj_class(y) == 'RHSValueStack' and u.word(y + 0x20) == f32(-.25) for y in e.reach(sc.ops[n]))]; assert len(near) == 1, near      # the ball is near the ground
    for cheat, button, strength in (('Stop_72', BTN_X, 'Golf_Div72'), ('Stop_Now', BTN_Y, 'Golf_DivNow')):
        o = e.ops(sc, c0, c1, ext={glob_key(P['DF_Minigames_Minigolf_Stop']): glob_key(G[cheat]), BTN_B: button}); jb = o[0].ref.job
        e.poke((Ref(jb, x), 8), e.clone(u.ptr(x + 0x10), ext={SCALE: glob_key(G[strength])})); e.poke((Ref(jb, x), 0x10), e.clone(u.ptr(x + 8)))      # x = strength * 1.05
        if cheat == 'Stop_Now':      # not in the air: a ball that rests there is out of bounds
            n = len(o); o[0].br = ('rel', n + 1); o[1].br = ('rel', n); o.insert(2, e.op(sc.ops[near[0]], br=('rel', n - 1)))
        e.insert(sc, c1, o)
    course(e, sc, G, exts); e.save(out); print(os.path.basename(path), 'ball stop at pc', pc)


def course(e, sc, G, exts):
    """The round with the first game's holes (Mad1_Mode, native_mad1golf.h): 1 = its nine; 4 = this game's course, then its nine with the same players and one total (6, then 5)"""
    P = G['places']; u = e.u; cls = lambda n: u.obj_class(sc.ops[n]); N = range(len(sc.ops)); MODE = glob_key(G['Mad1_Mode'])
    bonus, who = glob_key(P['option_bonusHoles_disable']), glob_key(P['Player_1_Golfer_ID']); lobby, first = glob_key(P['filename_golf_minigame']), glob_key(P['filename_golf_lovelylumps'])
    is_ = lambda v, br: e.const(e.op(next(o for n, o in enumerate(sc.ops) if cls(n) == 'OpCheckValue' and bonus in exts(o) and u.word(o + 0x2c) == 1), ext={bonus: MODE}, br=br), v)
    has = lambda c, key: [n for n in N if cls(n) == c and key in exts(sc.ops[n])]
    end = [n for n in has('OpCheckReference', lobby) if cls(n + 1) == 'OpFindVariable']; ids = [n for n in N if cls(n) == 'OpSetValue' and who in exts(sc.ops[n])]; assert len(end) == 1 and ids, (end, ids)
    goto = lambda: e.op(sc.ops[has('OpSetReference', first)[0]])
    # (6 = on the way, so these lines may run more than once; native_mad1golf.h makes 5 of it when the first game's hole 1 opens)
    def ask(br):      # "is the lobby asked for": the game's own line says "is not" (+0x2c: 5 = !=, 1 = ==)
        assert u.word(sc.ops[end[0]] + 0x2c) == 5; o = e.op(sc.ops[end[0]], br=br); e.poke((o.ref, 0x2c), 1); return o
    e.insert(sc, end[0], [is_(4, ('rel', 3)), ask(('rel', 2)), e.const(e.op(sc.ops[ids[0]], ext={who: MODE}), 6), is_(6, ('rel', 3)), ask(('rel', 2)), goto()])
    if 'launch_minigolf.ai' in {(u.name(x) or '').split('/')[-1] for x in u.find('ScriptInfo')}:      # the level with the menu: the players are chosen, on to hole 1 of the first game
        at = next(n for n in N if n > ids[0] and cls(n) == 'OpSetBehavior'); stay = next(n for n in N if n > at and cls(n) == 'OpFlowBehavior')
        e.insert(sc, at, [is_(1, ('rel', 3)), goto(), e.op(sc.ops[stay])]); print('   lobby', at)


def mort(path, out):
    L = Lines(path); e = L.e; u = L.u; sc = e.script(next(u.name(x) for x in u.objects if u.obj_class(x) == 'ScriptInfo' and (u.name(x) or '').endswith('/Mort_Player.ai')))
    k = [u.ext_keys.index(ihash(n)) for n in ('System.Game Time Scale', 'ActorInfo.velocity', 'VectorMeasurement.length')]
    ext = lambda x: [u.word(u.list_info(x)[0] + 4 * i) & 0xffffff for i in range(u.list_info(x)[1])] if x and u.list_info(x) else []
    num = lambda x: u.word(x + 0x20) if x and u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0 else None
    rhs = lambda op: next((y for y in (u.ptr(op + o) for o in range(8, u.osize(op), 4)) if y and y in u.objects and u.obj_class(y) == 'ValueRHSVariant'), None)
    A = [(pc, op, rhs(op)) for pc, op in enumerate(sc.ops) if u.obj_class(op) == 'OpSetValue' and rhs(op)]
    # the PlayStation 3 has "x = 0.1 * game time scale", then "speed = speed - x" for one of the three: both lines serve as models
    tmp = [a for a in A if u.word(a[2] + 0xc) == MULT and num(u.ptr(a[2] + 8)) == f32(.1) and ext(u.ptr(a[2] + 0x10)) == k[:1]]; assert len(tmp) == 1, tmp
    vel = lambda a: ext(u.ptr(a[2] + 8))[-2:] == k[1:] and u.word(a[2] + 0xc) == 1
    use = [a for a in A if vel(a) and num(u.ptr(a[2] + 0x10)) is None]; plain = [a for a in A if vel(a) and num(u.ptr(a[2] + 0x10)) in (f32(.1), f32(.2))]
    assert len(use) == 1 and [num(u.ptr(a[2] + 0x10)) for a in plain] == [f32(.1), f32(.2)] and tmp[0][0] < use[0][0] <= tmp[0][0] + 3, (use, plain)
    # the numbers are variables (0.1, 0.2) for the cheat Fast Mort (PAL PS2)
    G = json.load(open(os.path.join(os.path.dirname(out), 'global_index.json'))); key = {n: glob_key(G[n]) for n in ('Mort_Push', 'Mort_Brake', 'Mort_Brake2', 'Mort_Platform')}
    scale = u.ptr(tmp[0][2] + 0x10); lst = {n: e.clone(scale, ext={k0: key[n]}) for k0 in [ihash('System.Game Time Scale')] for n in ('Mort_Push', 'Mort_Brake', 'Mort_Brake2')}
    def x(v):
        o = e.op(tmp[0][1], ext={ihash('System.Game Time Scale'): SCALE}); e.poke((Ref(o.ref.job, tmp[0][2]), 8), lst['Mort_Brake' if v == f32(.1) else 'Mort_Brake2']); return o
    e.insert(sc, use[0][0], [x(f32(.1))])                                                             # behind "x = 0.1"
    for pc, op, r in plain:
        assert len(L.par[r]) == 1; e.insert(sc, pc, [x(num(u.ptr(r + 0x10))), e.op(use[0][1])]); e.poke(r + 0xc, NO_OP)      # speed = speed: the old line does nothing
    # pushes that happen once: number * Mort_Push instead of number * frame time (PlayStation 2: frame time, 2 at 30 and 2.4 at 25 fps), and Mort's own
    # hops, which the PC version has without the product. With the cheat the see-saws and bumpers take the PlayStation numbers.
    left = {(s, k): c for s, w in ONCE['Morts_Adventure'] for k, c in w.items()}; done = set(); hop = None
    for op, p, v in L.products('OpDisplace'):
        s2 = L.script.get(op); nm = u.name(s2[0].si) if s2 else ''
        for (s, k), c in left.items():
            if nm.endswith(s) and (k == v or (k == 'my ID' and v is None)):
                left[(s, k)] -= 1; hop = p if v == 55 else hop
                if p not in done: done.add(p); e.poke(p + 0x10, lst['Mort_Push']); assert set(L.par[p]) <= {o for o, _, _ in L.products('OpDisplace')}, 'product shared with something else'
    assert not any(left.values()) and hop, left
    own = 0
    for op in sc.ops:
        for o in range(8, u.osize(op), 4) if u.obj_class(op) == 'OpDisplace' else ():
            p = u.ptr(op + o); v = num(u.ptr(p + 8)) if p and p in u.objects and u.obj_class(p) == 'ValueRHSVariant' and u.word(p + 0xc) == NO_OP else None
            if v in (30, 35): r = e.clone(hop, lit={55: v}); e.poke((r, 0x10), lst['Mort_Push']); e.poke(op + o, r); own += 1
    assert own == 2, own
    PLAT = u.ext_keys.index(ihash('System.Hardware Platform')); n = 0
    for op, (s2, pc) in L.script.items():
        if u.obj_class(op) != 'OpCheckValue' or not (u.name(s2.si) or '').endswith(('Pinball_Launcher.ai', '/Bumper.ai')): continue
        for o in range(8, u.osize(op), 4):
            p = u.ptr(op + o)
            if p and ext(p) == [PLAT]: e.poke(op + o, e.clone(p, ext={ihash('System.Hardware Platform'): key['Mort_Platform']})); n += 1
    assert n == 5, n
    e.save(out); print(os.path.basename(path), 'brakes at pcs', use[0][0], [a[0] for a in plain])


def copter(path):
    """Mort's copter in Fix the Plane (Mort_Lander_Easy.ai). Lift, tilt and roll were made for any frame rate (AdjustmentValue = 48 * frame time), the rest was not: heading - stick, a sideways push of 1.25 and
    "times 0.975 / 0.9 / 0.95" in every frame. At 240 fps it turned 4 times as fast as at 60, was pushed 4 times as hard and leaned less. Now all of it times the frame time, 60 fps as before."""
    e = Edit(path); u = e.u; sc = e.script(next(u.name(x) for x in u.objects if u.obj_class(x) == 'ScriptInfo' and (u.name(x) or '').endswith('/Mort_Lander_Easy.ai')))
    V = frametime.variables(e, sc); N = range(len(sc.ops)); cls = lambda n: u.obj_class(sc.ops[n])[2:]; rhs = lambda n: frametime.rhs(e, sc.ops[n]); left = lambda n: u.ptr(sc.ops[n] + 0x24)
    tmp, adj = V['TempValue'], V['AdjustmentValue']; num = lambda x: u.word(x + 0x20) if x in u.objects and u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0 else None
    push = [n for n in e.pcs(sc, 'OpDisplace', tmp) if num(u.ptr(rhs(n) + 8)) == f32(1.25)]; assert len(push) == 2, push
    slow = [(n, k) for n in N if cls(n) == 'SetValue' and cls(n - 1) != 'FindVariable' and u.word(rhs(n) + 0xc) == MULT for k in (.975, .9, .95) if num(u.ptr(rhs(n) + 0x10)) == f32(k)]; assert len(slow) == 4, slow      # speed forward, roll, tilt, climbing at the ceiling
    scaled = e.pcs(sc, 'OpSetValue', tmp, adj)[0]; stick = scaled - 1; assert cls(stick) == 'SetValue' and tmp in e.reach(left(stick))
    keys = lambda x: [u.ext_keys[u.word(u.list_info(x)[0] + 4 * i) & 0xffffff] for i in range(u.list_info(x)[1])] if x in u.objects and u.list_info(x) and u.word(x + 8) > 1 else []
    turn = [n for n in N if cls(n) == 'SetValue' and u.word(rhs(n) + 0xc) == MINUS and 0x6056da4d in keys(u.ptr(rhs(n) + 0x10))]; assert len(turn) == 2, turn      # (player 1's controller)
    lift = [n for n in e.pcs(sc, 'OpSetValue', V['AfterburnerBuffer']) if num(u.ptr(rhs(n) + 0x10)) == f32(.2)]; assert len(lift) == 2, lift      # the start: + 0.2
    # the edge of the map turns it back: 1.25 degrees a frame, and the second script for farther out 3 (set once when it begins, so with the frame time of that moment)
    edge = [n for n in e.pcs(sc, 'OpSetValue', V['DistanceCheckFacing']) if num(u.ptr(rhs(n) + 0x10)) is None and u.word(rhs(n) + 0xc) in (ADD, MINUS) and u.ptr(rhs(n) + 0x10) in u.objects]; assert len(edge) == 2, edge
    far = e.script(next(u.name(x) for x in u.objects if u.obj_class(x) == 'ScriptInfo' and (u.name(x) or '').endswith('/distance_check.ai'))); F = frametime.variables(e, far)['Facing']
    back = [n for n in e.pcs(far, 'OpSetValue', F) if u.word(frametime.rhs(e, far.ops[n]) + 0xc) == NO_OP]; assert len(back) == 2, back
    for n in back: frametime.per_frame(e, far.ops[n])
    value = lambda: e.clone(u.ptr(rhs(scaled) + 8))      # [TempValue]
    for n in turn + edge + lift:      # temp = stick (or 0.2) * frame time, heading = heading - temp
        o = e.op(sc.ops[stick]); r = rhs(stick); e.poke((o.ref, next(i for i in range(0x28, u.osize(sc.ops[stick]), 4) if u.ptr(sc.ops[stick] + i) == r)), frametime.times(e, u.ptr(rhs(n) + 0x10)))
        e.insert(sc, n, [o]); e.poke(rhs(n) + 0x10, value())
    for n in push: frametime.per_frame(e, sc.ops[n])
    for n, k in slow:      # temp = x * (1 - k) * frame time, x = x - temp
        o = e.op(sc.ops[n]); r = Ref(o.ref.job, rhs(n)); e.poke((o.ref, 0x24), e.clone(left(stick))); q = e.clone(u.ptr(rhs(n) + 0x10)); e.poke((q, 0x20), f32((1 - k) / .8)); e.poke((r, 0x10), q)
        e.insert(sc, n, [o, e.op(sc.ops[scaled])]); e.poke(rhs(n) + 0x10, value()); e.poke(rhs(n) + 0xc, MINUS)
    e.save(path); print('FixThePlane copter: turn', turn, 'edge', edge, back, 'start', lift, 'push', push, 'slower', slow)



# ---- The seven levels of PLAN-AFTER-RC20 item 4: fixed per-frame arithmetic without the frame time --------------------
# System.Frame Rate Scale is 1 at 60 fps. These lines were found by reading the scripts; the selector keys are the
# fields of the stacks from tools/test/script_fields.json (hashes computed here so the names stay visible).
ORIENT = {ihash(n) for n in ('MatrixMeasurement.orientation', 'OrientationMeasurement.facing',
                             'OrientationMeasurement.relative facing', 'OrientationMeasurement.relative roll',
                             'OrientationMeasurement.relative tilt', 'OrientationMeasurement.roll',
                             'OrientationMeasurement.tilt', 'SpriteMatrixMeasurement.orientation')}
FACING = {ihash('OrientationMeasurement.facing')}
REL_FACING = {ihash('OrientationMeasurement.relative facing')}
ROLL = {ihash('OrientationMeasurement.relative roll'), ihash('OrientationMeasurement.roll')}
REL_TILT = {ihash('OrientationMeasurement.relative tilt')}
VEL_LEN = {ihash('VectorMeasurement.length')}
VEL_HEADING = {ihash('VectorMeasurement.heading')}
HORIZ_LEN = {ihash('VectorMeasurement.horizontal length')}
VERT_DIFF = {ihash('VectorMeasurement.vertical difference')}
AIR_MAX = {ihash('ActorPhysics.air max speed')}
VERT_OFF = {ihash('PositionMeasurement.vertical offset')}
ALPHA = {ihash('ColorMeasurement.alpha')}
KICK_RESERVED = {'kick state', 'kick target', 'play_kick_AirHit', 'play_kick_nohit', 'play_kick_AirNoHit',
                 'kick midair spin val', 'play_kick_AirWindup', 'edge climb timer'}      # (build_kick.py)
RATES = ('ConvoyChase', 'FixThePlane', 'MartyRace', 'BraveNewWild', 'RitesOfPassage', 'Waterhole',
         'Prepare2Launch', 'Prepare2Launch_Plane')


class Rates:
    def __init__(self, path):
        self.e = Edit(path); self.u = self.e.u; self.f = frametime.Scaler(self.e)

    def S(self, suffix):
        hits = [x for x in self.u.objects if self.u.obj_class(x) == 'ScriptInfo' and (self.u.name(x) or '').endswith('/' + suffix)]
        if len(hits) != 1: raise SystemExit(f'{suffix}: {len(hits)} scripts')
        return self.e.script(self.u.name(hits[0]))

    def tmp(self, sc, reserved=()): return self.f.scratch(sc, reserved)

    def addlit(self, sc, vals, count=None, **kw):
        pcs = []
        for v in (vals if isinstance(vals, (list, tuple)) else [vals]):
            pcs += self.f.select_set(sc, ops=(ADD, MINUS), literal=v, **kw)
        pcs = list(dict.fromkeys(pcs))
        if count is not None: assert len(pcs) == count, (self.path, len(pcs), count, vals, pcs)
        for pc in pcs: self.f.scale_add(sc, pc, self.tmp(sc))
        return pcs

    def addvar(self, sc, target_any, count=None, **kw):
        pcs = self.f.select_set(sc, ops=(ADD, MINUS), variable_rhs=True, target_any=target_any, **kw)
        if count is not None: assert len(pcs) == count, (self.path, len(pcs), count, pcs)
        for pc in pcs: self.f.scale_add(sc, pc, self.tmp(sc))
        return pcs

    def mul(self, sc, vals, count=None, **kw):
        pcs = []
        for v in (vals if isinstance(vals, (list, tuple)) else [vals]):
            pcs += self.f.select_set(sc, ops=(MULT,), literal=v, **kw)
        pcs = list(dict.fromkeys(pcs))
        if count is not None: assert len(pcs) == count, (self.path, len(pcs), count, vals, pcs)
        for pc in pcs: self.f.scale_mul(sc, pc, self.tmp(sc))
        return pcs

    def inc(self, sc, target_any=None, count=None, which='both'):
        pcs = self.f.select_incdec(sc, target_any=target_any, which=which)
        if count is not None: assert len(pcs) == count, (self.path, len(pcs), count, pcs)
        for pc in pcs: self.f.scale_incdec(sc, pc, self.tmp(sc))
        return pcs

    def displ(self, sc, expression, count=None, lit=None):
        pcs = []
        for pc, op in enumerate(sc.ops):
            if self.u.obj_class(op) != 'OpDisplace': continue
            r = next((self.u.ptr(op + o) for o in range(0x24, self.u.osize(op), 4)
                      if self.u.ptr(op + o) in self.u.objects and self.u.obj_class(self.u.ptr(op + o)) == 'ValueRHSVariant'), None)
            if not r: continue
            oc = self.u.word(r + 0xc)
            if (oc != NO_OP) != expression: continue
            if lit is not None and (oc != NO_OP or not self.f.lit_is(self.u.ptr(r + 8), lit)): continue
            pcs.append(pc)
        if count is not None: assert len(pcs) == count, (self.path, len(pcs), count, expression, lit, pcs)
        for pc in pcs: self.f.scale_displace(sc, pc, self.tmp(sc), expect_expression=expression)
        return pcs

    def apply(self, lv):
        self.path = lv; S = self.S; n = 0
        if lv == 'ConvoyChase':
            sc = S('BoxScript.ai'); n += len(self.mul(sc, .996, 1, recursive=True))       # box drag after its first second
            sc = S('WaterParticleController.ai'); n += len(self.mul(sc, .95, 1))          # water slows a fast car
            sc = S('Patrol_Temp.ai'); n += len(self.mul(sc, [.95, 1.1], 2))               # patrol cars' speed limits
            n += len(self.addlit(sc, 4, 2, target_any=VEL_HEADING))                       # collision heading kick
            n += len(self.displ(sc, True, 2))                                             # collision push (8 + 8)
            sc = S('CollisionBox.ai'); n += len(self.displ(sc, True, 2)) + len(self.addlit(sc, 5, 2))
            sc = S('Racer_Script.ai'); n += len(self.displ(sc, True, 2)) + len(self.addlit(sc, 5, 2))
            sc = S('Player_Temp.ai'); n += len(self.addlit(sc, [2.5, .5, .75, .4], 4))   # throttle and drag
            n += len(self.inc(sc, None, 3, which='dec'))                                  # throttle decay at low speed
            sc = S('Jeep_Guard1.ai'); n += len(self.addlit(sc, 5, 2, target_any=FACING))  # thrown guard tumbling
        elif lv == 'FixThePlane':
            sc = S('Mort_Lander_Easy.ai')
            n += len(self.mul(sc, [1.02, .99, 1.1], 6))                                   # rotor spin-up / spin-down
            n += len(self.addlit(sc, .1, 1, recursive=True))                              # neutral TiltBuffer drift
            n += len(self.mul(sc, [1.05, .975], 3, target_none=HORIZ_LEN))                # reticle particle pulse (visual)
            sc = S('Copter_Crash.ai'); n += len(self.mul(sc, .8, 1))                      # vertical speed loss on the bounce
            sc = S('Bouncy_Wheel.ai')
            n += len(self.addlit(sc, 7, 3, target_any=ORIENT))                            # loose wheel rolling
            n += len(self.addvar(sc, ORIENT, 2))                                          # SpinValue / TiltValue
            sc = S('Lander_Bullseye.ai'); n += len(self.addlit(sc, [.5, 10], 8, target_any=FACING))
            sc = S('Rico_Jeep_Axle.ai'); n += len(self.addlit(sc, 13, 3, target_any=ORIENT))
        elif lv == 'MartyRace':
            sc = S('RhinoRacer.ai'); n += len(self.mul(sc, .9, 1)) + len(self.addlit(sc, [7, 30], 2, target_any=FACING))
            sc = S('EnemyRacer.ai'); n += len(self.addlit(sc, [7, 30], 2, target_any=FACING))
            sc = S('RACEWaterTrap.ai'); n += len(self.mul(sc, .95, 1))                    # player slowed in the water trap
        elif lv == 'BraveNewWild':
            sc = S('BoulderChunk.ai'); n += len(self.mul(sc, .95, 2))
            sc = S('Boulder_MiniChunk.ai'); n += len(self.mul(sc, .95, 1))
            sc = S('BoulderNew.ai'); n += len(self.addlit(sc, 1, 2, target_any=FACING))   # shaking boulder
            sc = S('BeeFlower.ai'); n += len(self.mul(sc, .8, 1)) + len(self.displ(sc, False, 1, lit=.1))
            sc = S('CS_Melman.ai'); n += len(self.addlit(sc, 17, 2, target_any=FACING))
            sc = S('Chunk_Any_Color.ai'); n += len(self.addvar(sc, REL_FACING, 1)) + len(self.inc(sc, REL_TILT, 1))
        elif lv == 'RitesOfPassage':
            sc = S('RoP_DodgeballMango.ai'); n += len(self.addlit(sc, .125, 1, target_any=VEL_LEN)) + len(self.addvar(sc, REL_TILT, 2))
            sc = S('RoP_CanyonPondFish.ai'); n += len(self.addlit(sc, 5, 1, target_any=ROLL))
            sc = S('Rings_Alex_Master.ai'); n += len(self.addlit(sc, 6, 1, target_any=ROLL)) + len(self.inc(sc, ORIENT, 10))
            sc = S('Rings_Alex_collectable.ai'); n += len(self.inc(sc, ORIENT, 3))
            sc = S('RoP_Chairs_Player.ai'); n += len(self.addlit(sc, 2.5, 10))
            sc = S('RoP_Chunk_Any_Color.ai'); n += len(self.addvar(sc, REL_FACING, 1)) + len(self.inc(sc, REL_TILT, 1))
        elif lv == 'Waterhole':
            sc = S('Croc_Boss_Fruit_Thrower.ai'); n += len(self.addlit(sc, .7, 1, target_any=VEL_LEN))
            sc = S('Geyser.ai'); n += len(self.mul(sc, .85, 1, target_any=HORIZ_LEN)) + len(self.addlit(sc, 15, 1, target_any=VERT_DIFF))
            sc = S('Item_Pickup.ai'); n += len(self.addvar(sc, FACING, 2)) + len(self.addlit(sc, .2, 2, target_any=FACING))
            sc = S('MonkeyMover.ai'); n += len(self.addlit(sc, 10, 1, target_any=FACING))
            sc = S('Fish_ambient.ai'); n += len(self.addlit(sc, .2, 1, target_any=AIR_MAX)) + len(self.addlit(sc, 1, 1, target_any=AIR_MAX))
            sc = S('Water_Patrolling_Crocs.ai')
            n += len(self.addlit(sc, [.05, .01], 3, target_any=VERT_OFF)) + len(self.addlit(sc, 1, 1, target_any=ALPHA))
            sc = S('Wirecutter_pickup.ai'); n += len(self.addlit(sc, .2, 1, target_any=VERT_OFF))
            sc = S('Tools_to_pickup.ai'); n += len(self.addlit(sc, .2, 1, target_any=VERT_OFF))
            sc = S('Chunk_Any_Color.ai'); n += len(self.addvar(sc, REL_FACING, 1)) + len(self.inc(sc, REL_TILT, 1))
            sc = S('Plant_Barrier_Explode.ai'); n += len(self.addvar(sc, REL_FACING, 1)) + len(self.inc(sc, REL_TILT, 1))
        elif lv == 'Prepare2Launch':
            sc = S('Player_Marty.ai')
            pcs = self.f.select_set(sc, ops=(ADD, MINUS), literal=2, target_any=ROLL)
            assert len(pcs) == 2, pcs
            for pc in pcs: self.f.scale_add(sc, pc, self.tmp(sc, KICK_RESERVED))          # roll while held by the tip
            n = len(pcs)
        elif lv == 'Prepare2Launch_Plane':
            sc = S('Rings_Alex_Master.ai'); n += len(self.addlit(sc, 6, 1, target_any=ROLL)) + len(self.inc(sc, ORIENT, 10))
            sc = S('Rings_Alex_collectable.ai'); n += len(self.inc(sc, ORIENT, 3))
            sc = S('Rivet_Collectible.ai'); n += len(self.addlit(sc, 3, 1, target_any=FACING))
        else: raise SystemExit('Rates: unknown level ' + lv)
        self.e.save(self.out)
        print(os.path.basename(self.out), 'framerate lines', n)


def rates(path, out, lv):
    r = Rates(path); r.out = out; r.apply(lv)


GOLF = ['Golf_minigame', 'golf_3holes', 'golf_baggagecheck', 'golf_cake', 'golf_cratercrossing', 'golf_crossedpaths', 'golf_foosaBall', 'golf_junkyard',
        'golf_lovelylumps', 'golf_maze', 'golf_ravenousRhinos', 'golf_targetTree']
ONCE = {
    'Morts_Adventure': [('Pinball_Launcher.ai', {27: 1, 55: 1, 24: 1, 45: 1, 33: 1, 70: 1, 30: 1, 60: 1}),      # (24..33: the PlayStation numbers)
                        ('Bumper.ai', {22: 2, 'my ID': 1}), ('Booster3.ai', {'my ID': 1})],
    'Prepare2Launch': [('MoleCarryingCrate.ai', {45: 2, 25: 1, 15: 2, 20: 1})],
    'Prepare2Launch_Plane': [('PepperCharge_minigame.ai', {250: 1})],
    'FixThePlane': [('Crush_Tower.ai', {6: 1}), ('Rico_Jeep_Body.ai', {6: 1}), ('garbage_ball.ai', {'my ID': 1})]}      # ('my ID': a variable)
# Top speed, push and braking of an actor (ActorParameters +0xc, feet and seconds). The engine takes braking * time off the speed, adds push * time, and the physics step then costs a part of the speed: with
# little left between push and braking the top speed is never reached and the pace is halved from 30 to 60 fps. The running moles: 3.0 m/s at 30 fps, 1.5 at 60. Now 10 feet (2.9 m/s) at every rate.
# The moles on barrels had no top speed and more braking than push (0 / 5.5 / 16); their animation pushed them, once a frame: 3.4 m/s at 30 fps, 2.0 at 60, 0.9 at 120. Now 11.5 feet at every rate.
WALK = {'Prepare2Launch': {'MoleCarryingCrate': ((12.0, 60.0, 50.0), (10.0, 200.0, 50.0)), 'MoleRidingBarrel': ((0.0, 5.5, 16.0), (11.5, 200.0, 50.0))}}
# The moles' script is the same on the PlayStation 2, which runs at 30 fps: there a kick is twice the number, on PC at 60 it was half as strong as meant.
CONSOLE = {'Prepare2Launch': 2}
if __name__ == '__main__':
    B, O = sys.argv[1:3]
    for lv in sys.argv[3:] or list(dict.fromkeys([*ONCE, *GOLF, *RATES])):
        out = f'{O}/{lv}.level.bld'
        src = out if (os.path.exists(out) and lv == 'FixThePlane') else f'{B}/{lv}.level.bld'      # (behind build_hats.py)
        if lv == 'Morts_Adventure': mort(src, out)
        elif lv in ONCE: once(src, out, ONCE[lv], CONSOLE.get(lv, 1))
        elif lv in GOLF: golf(src, out)
        elif lv not in RATES: raise SystemExit('build_framerate: unknown level ' + lv)
        if lv in RATES:
            src = out if os.path.exists(out) else f'{B}/{lv}.level.bld'      # (behind build_hats.py/build_card.py/build_convoy.py)
            rates(src, out, lv)
            if lv == 'FixThePlane': copter(out)
