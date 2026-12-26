"""build_kick.py BASE_DIR OUT_DIR LEVEL...: the cheat Marty's Kick (Cheat_MartyKick): B kicks, with his ordinary movement and with the first game's.

Player_Marty.ai still declares everything for a kick (kick state, kick target, the animation) and every level of his has the sounds marty_kick and marty_kick_whiff; nothing uses them (the plane's half of the launch level has no such sounds: silent there). The rules are the
first game's (Marty_RunAsPlayer.AI, behavior Kick; feet, seconds):
  1 turn     the nearest one who can be hit, in front within 25 or behind within 15: Marty turns his back to it (0.125 s) and slides towards it, 40 a second, up to 5 away; nobody there: 30 a second ahead
  2 strike   0.1 s later everybody within 15 and 45 degrees behind his back is hit
  3 stretch  0.25 s
  4 back     turns to where the stick points, else ahead, 0.125 s
A hit is what Alex's roar, Melman's spin and Gloria's butt bounce do: the victim's value attacked_... = 1; -1 means it cannot be hurt that way. One value per victim, the first it has of: kicked (only in levels
where everybody who has it also reads it), spin, roared, buttbounced_knockdown. attacked_charged (boulders) and attacked_headbashed (rivets) stay the business of Gloria and Melman."""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key, rc      # noqa: E402
import frametime                             # noqa: E402
SELF, NOW, TARGETS, BEHAVIOR, SCRATCH, NOTHING = 0xcfe3d984, 0x946e72c8, 0x52b56335, 0xe2cf5549, 0xa753d6ff, 0xcd4d63c0
AWAY, BEARING, MOTION, ANGLES, FACING = 0x6a4f377b, 0xaa1f8a9e, 0x1f5b6317, 0x14c6a591, 0x3d6e3e47
PAD, STICK, SIZE, PRESSED, A, B_ = 0xba3bf512, 0xe3a92b00, 0x42676e5d, 0x27c98de2, 0xb23149ed, 0x8c4afc35      # controller: left stick, its size; a button: 3 = just pressed
GROUND, HEIGHT, OWN, TOP, UP = 0x25ba8570, 0xd848bc6, 0x23dafff7, 0xa297d42a, 0x8f36bc17                        # the ground below, height; own settings, top speed; speed upwards
LE, EQ, GE, LT, GT, NE = range(6)
ADD, SUB = 0, 1
# variables of Player_Marty.ai that nothing else uses
KICK, TARGET, HAVE, HIT, TIMER, SPIN, HEAD, BACK = 'kick state', 'kick target', 'play_kick_AirHit', 'play_kick_nohit', 'play_kick_AirNoHit', 'kick midair spin val', 'play_kick_AirWindup', 'edge climb timer'


class Kick:
    def __init__(self, src, cheat):
        self.e = Edit(src); self.u = self.e.u; self.cheat = cheat; self.find = self.u.find; rc.CL = ''
        self.names = {a: (self.u.name(a) or '').split('/')[-1] for a in self.find('ScriptInfo')}; self.made = {}

    def once(self, key, make):      # Island Fever has 35 KB left: every value and every left side is made once and shared by the lines
        if key not in self.made: self.made[key] = make()
        return self.made[key]

    def script(self, si):      # (two levels have Player_Marty.ai twice: the one of the actor Marty counts)
        self.u.find = lambda c, n=None: [si] if c == 'ScriptInfo' else self.find(c, n)
        try: return rc.Script(self.u, 'x')
        finally: self.u.find = self.find

    def player(self, who):
        u = self.u
        for si in [a for a in self.names if self.names[a] == f'Player_{who}.ai']:
            for a in self.find('ActorInfo'):
                if u.name(a) in (who, 'TEMP_Player' + who) and any(u.ptr(a + o) == si for o in range(0, u.osize(a), 4)): return self.script(si)
        raise SystemExit(f'no {who}')

    # ---- reading
    def stack(self, p):
        u = self.u; li = u.list_info(p) if p in u.objects else None; r = []
        for i in range(li[1] if li and li[2] == 4 else 0):
            w = u.word(li[0] + 4 * i); t = 0 if w >> 31 else u.resolve(w)
            r.append(u.ext_keys[w & 0xffffff] if w >> 31 else self.back.get(t, u.obj_class(t) if t in u.objects else t))
        return r

    def line(self, cls, left, ok=lambda o: True):
        u = self.u; at = 0x24 if cls in ('OpSetValue', 'OpSetReference', 'OpDisplace') else 0x28
        r = next((o for o in self.sc.ops if u.obj_class(o) == cls and self.stack(u.ptr(o + at)) == left and ok(o)), None)
        if r is None: raise SystemExit(f'no line {cls} {left}')
        return r

    def right(self, o, at=0x28): return self.stack(self.u.ptr(self.u.ptr(o + at) + 8))
    def plain(self, o, at=0x28): return self.u.word(self.u.ptr(o + at) + 0xc) == 0xffffffff

    # ---- values
    def copy(self, p, repl=None, ext=None): return self.once((p, tuple(sorted((repl or {}).items())), tuple(sorted((ext or {}).items()))), lambda: self.e.clone(p, repl, ext))

    def atom(self, v):      # a number, the name of a variable, or a stack made already
        if isinstance(v, Ref): return v
        if isinstance(v, str): return self.copy(self.s_var, {self.V['jump velocity']: self.V[v]})
        def make():
            r = self.e.clone(self.s_zero); whole = isinstance(v, int)
            self.e.words += [((r, 0x20), v if whole else struct.unpack('<I', struct.pack('<f', v))[0]), ((r, 0x1c), self.kind[whole])]; return r
        return self.once((type(v), v), make)

    def value(self, a, how=None, b=None):
        a = self.atom(a); b = self.atom(b) if how is not None else None
        def make():
            t = self.v_plain if how is None else self.v_two[how]; r = self.e.clone(t, {self.u.ptr(t + o): x for o, x in ((8, a), (0x10, b)) if x})
            self.e.poke((r, 8), a)
            if b: self.e.poke((r, 0x10), b)
            return r
        return self.once((id(a), how, id(b)), make)

    # ---- lines
    def like(self, src, right, repl=None, ext=None, br=None):
        """a line like src with other values: right = {offset: value}; what is on its other sides is copied once"""
        u = self.u; side = {o: right[o] if o in right else self.copy(u.ptr(src + o), repl, ext) for o in range(0x24, u.osize(src), 4) if u.ptr(src + o) in u.objects and not self.e.shared(u.ptr(src + o))}
        o = self.e.op(src, {u.ptr(src + k): v for k, v in side.items()}, br=br)
        for k, v in side.items(): self.e.poke((o.ref, k), v)
        return o
    def when(self, src, rel, v, repl=None, ext=None): o = self.like(src, {0x30: self.value(v)}, repl, ext); self.e.words.append(((o.ref, 0x2c), rel)); return o
    def var(self, name, rel, v): return self.when(self.o_check, rel, v, {self.V['jump state']: self.V[name]})
    def put(self, name, *v): return self.like(self.o_set, {0x28: self.value(*v)}, {self.V['jump state']: self.V[name]})
    def due(self): return self.var(TIMER, LE, self.copy(self.s_now))
    def after(self, t): return self.put(TIMER, self.copy(self.s_now), ADD, t)
    def facing(self): return self.copy(self.s_facing)
    def face(self, *v): return self.like(self.o_face, {0x28: self.value(*v)})
    def push(self, speed, *heading):
        return self.like(self.o_push, {0x2c: self.value(speed), 0x30: self.value(*heading), 0x34: self.value(0)})
    def end(self, levels, br): o = self.e.op(self.o_flow); self.e.words.append(((o.ref, 0x28), levels)); o.br = ('rel', br); return o      # leaves that many blocks
    def spin(self):      # SPIN = what is missing to BACK, the short way round; to 0 while he turns
        r = [self.put(SPIN, self.facing(), SUB, BACK)]
        for _ in range(2): r += self.block([self.var(SPIN, LT, -180 & 0xffffffff)], [self.put(SPIN, SPIN, ADD, 360)])
        r += self.block([self.var(SPIN, GT, 180)], [self.put(SPIN, SPIN, SUB, 360)])
        o = self.like(self.o_slide, {0x2c: self.value(0), 0x30: self.value(.125), 0x34: self.value(0), 0x38: self.value(0)}, {self.V['sprint play exclamation']: self.V[SPIN]}, br=('rel', 2))
        return r + [o, self.end(1, 1)]
    def play(self, what, anim=False):
        i = self.sc.ops.index(self.o_anim); o = self.e.ops(self.sc, i, i + 3, repl={self.V['anim - turn in place right']: what})
        if not anim: del o[1]; o[0].br = ('rel', 2)
        return o
    @staticmethod
    def block(tests, body):      # IF ... { IF ... { body } }
        for k, t in enumerate(tests): t.br = ('rel', len(tests) - k + len(body))
        return tests + body

    def everybody(self, heading, arc, far, act, first=False):
        """everybody in that cone who can be hit, nearest first: act(value found, clones). first: only the nearest"""
        e, alex, c = self.e, self.alex, self.cone; mine = {self.VA['actor scratch']: self.V['actor scratch']}
        head = e.ops(alex, c, c + 3, repl=mine); fov, lp = head[0].ref, head[1].ref
        for at, v in ((0x28, self.value(*heading)), (0x2c, self.value(arc)), (0x44, self.value(far))): e.poke((fov, at), v)
        out = []
        for n in self.attacks:
            f, c1 = e.ops(alex, c + 3, c + 5, repl=mine); e.words += [((f.ref, 0x30), n), ((c1.ref, 0x2c), NE)]; b = act(f.ref, fov, lp)
            f.br, c1.br = ('rel', len(b) + 4), ('rel', len(b) + 2); out += [f, c1] + b + [None, self.end(1, 1)]      # FIND { IF != -1 { act; done with this victim } }
        n = len(out); out = [o or self.end(3, n - i + 1) if first else o or self.end(2, n - i) for i, o in enumerate(out)]
        loop = e.op(self.o_loop, br=('rel', -n - 1)); tail = self.end(1, 1)                                             # the loop goes on behind LOOP; first: out of it, to tail
        head[1].br = ('rel', n + 3); head[0].br = ('rel', n + 5)
        return head + out + [loop, tail]

    def choose(self, found, fov, lp):
        o = self.e.op(self.alex.ops[self.cone + 2], {self.VA['actor scratch']: self.V[TARGET], self.alex.ops[self.cone]: fov, self.alex.ops[self.cone + 1]: lp}); return [o, self.put(HAVE, 1)]
    def hurt(self, found, fov, lp):
        o = self.e.op(self.o_hit, {self.alex.ops[self.cone + 3]: found}); self.e.poke((o.ref, 0x28), self.value(1)); return [o, self.put(HIT, 1)]

    def patch(self):
        e, u = self.e, self.u; sc = self.sc = self.player('Marty'); alex = self.alex = self.player('Alex'); V = self.V = frametime.variables(e, sc); self.VA = frametime.variables(e, alex); self.back = {v: k for k, v in V.items()}
        used = [k for k in (TARGET, HAVE, HIT, TIMER, SPIN, HEAD, BACK) for o in sc.ops if V[k] in e.reach(o)]; assert not used, used
        cls = u.obj_class; L = self.line; P = self.plain; R = self.right
        self.o_set = L('OpSetValue', ['jump state'], P); self.v_plain = u.ptr(self.o_set + 0x28); self.s_zero = u.ptr(self.v_plain + 8); assert u.word(self.s_zero + 8) == 0
        ratio = u.ptr(u.ptr(L('OpSetValue', ['framerate ratio']) + 0x28) + 0x10); assert 0x3c000000 < u.word(ratio + 0x20) < 0x3d000000, '0.017'
        self.kind = {True: u.word(self.s_zero + 0x1c), False: u.word(ratio + 0x1c)}      # what kind of number: the numbers of the kinds differ from level to level
        self.v_two = {k: next(x for x in sorted(u.objects) if cls(x) == 'ValueRHSVariant' and u.word(x + 0xc) == k and u.ptr(x + 0x10) in u.objects) for k in (ADD, SUB)}
        self.s_var = u.ptr(u.ptr(L('OpSetValue', [SELF, MOTION, UP], lambda o: P(o) and R(o) == ['jump velocity']) + 0x28) + 8)
        self.s_facing = u.ptr(u.ptr(L('OpSetValue', ['math scratch'], lambda o: R(o) == [SELF, ANGLES, FACING]) + 0x28) + 8)
        self.s_now = u.ptr(u.ptr(L('OpSetValue', ['sprint min release time']) + 0x28) + 8); assert self.stack(self.s_now) == [NOW]
        self.o_check = L('OpCheckValue', ['jump state']); self.o_face = L('OpSetValue', [SELF, ANGLES, FACING], P); self.o_push = L('OpDisplace', [SELF, MOTION], lambda o: u.word(o + 0x28) == 1)
        self.o_slide = L('OpSlideValue', ['sprint play exclamation']); self.o_flow = sc.ops[sc.ops.index(self.o_slide) + 1]; self.o_anim = L('OpStartSequence', ['anim - turn in place right'])
        toward = L('OpSetValue', [SELF, ANGLES, FACING], lambda o: R(o) == ['sprint ramp waypoint', BEARING]); s_toward = u.ptr(u.ptr(toward + 0x28) + 8); near = L('OpCheckValue', ['sprint ramp waypoint', AWAY]); to = {V['sprint ramp waypoint']: V[TARGET]}
        stick = L('OpSetValue', [SCRATCH], lambda o: R(o)[:3] == [SELF, PAD, STICK]); s_scratch = u.ptr(u.ptr(next(o for o in sc.ops if cls(o) == 'OpTurnTo' and self.stack(u.ptr(u.ptr(o + 0x28) + 8)) == [SCRATCH]) + 0x28) + 8)
        s_top = next(x for x in sorted(u.objects) if cls(x) == 'RHSValueStack' and self.stack(x) == [SELF, OWN, TOP]); pushed = L('OpCheckValue', [SELF, PAD, STICK, SIZE])
        a = alex.ops; want = ['OpCheckFOV', 'OpLoopValue', 'OpSetReference', 'OpFindVariable', 'OpCheckValue']
        c = self.cone = next(n for n in range(len(a)) if [cls(x) for x in a[n:n + 5]] == want and TARGETS in self.stack(u.ptr(a[n] + 0x3c)))
        self.o_hit = next(o for o in a[c + 5:c + 40] if cls(o) == 'OpSetValue' and a[c + 3] in e.reach(o)); self.o_loop = next(o for o in a[c + 5:c + 40] if cls(o) == 'OpFlowLoop')
        text = {t: i for i, t in reversed(list(enumerate(u.tstr)))}; careless = []
        for si, n in self.names.items():      # who has attacked_kicked and does not look at it?
            if n.startswith('Player_') or 'attacked_kicked' not in text: continue
            q = self.script(si); w = frametime.variables(e, q).get('attacked_kicked')
            if w and not any(cls(o) in ('OpCheckValue', 'OpChangeMembership', 'OpCheckReference') and w in e.reach(o) for o in q.ops): careless.append(n)
        attacks = [n for n in ([] if careless else ['kicked']) + ['spin', 'roared', 'buttbounced_knockdown'] if 'attacked_' + n in text]; self.attacks = [text['attacked_' + n] for n in attacks]
        sound = lambda n: self.play(next(iter(u.find('SoundInfo', n)))) if u.find('SoundInfo', n) else []; put, var, block = self.put, self.var, self.block
        leader = next(o for o in sc.ops if cls(o) == 'OpCheckReference' and self.stack(u.ptr(o + 0x28)) == [BEHAVIOR] and u.word(o + 0x2c) == NE); there = [o for x in e.reach(leader) if cls(x) == 'ScriptGroupStack' for o in e.reach(x) if cls(o) == 'OpUserBehavior']; assert there and sc.ops.index(there[0]) == next(n for n, o in enumerate(sc.ops) if cls(o) == 'OpUserBehavior')
        def walking(rel): o = self.like(leader, {}); e.words.append(((o.ref, 0x2c), rel)); return o
        flag = next(o for o in sc.ops if cls(o) == 'OpCheckValue' and len(self.stack(u.ptr(o + 0x28))) == 1 and isinstance(self.stack(u.ptr(o + 0x28))[0], int) and self.stack(u.ptr(o + 0x28))[0] > 0xffff and u.word(o + 0x2c) == GT); ground = L('OpCheckValue', [SELF, GROUND, HEIGHT]); button = L('OpCheckValue', [SELF, PAD, A, PRESSED])
        stick_on = lambda: self.when(pushed, GT, .25)
        turn = [put(BACK, HEAD, ADD, 180)] + self.spin()
        prog = block([self.when(flag, GE, 2, ext={self.stack(u.ptr(flag + 0x28))[0]: self.cheat}), var(KICK, EQ, 0), self.when(button, EQ, 3, ext={A: B_}), walking(EQ), self.when(ground, EQ, 0), var('jump state', EQ, 0),
                      var('jump button status', EQ, 0), var('sprinting', EQ, 0), var('hurt', LE, 0), var('disable_kick', LE, 0)],
                     [put(KICK, 1), put(HAVE, 0), put(HIT, 0), put(HEAD, self.facing())] + self.everybody((self.facing(),), 180, 25, self.choose, True) +
                     block([var(HAVE, EQ, 0)], self.everybody((self.facing(), ADD, 180), 180, 15, self.choose, True)) + block([var(HAVE, EQ, 1)], [put(HEAD, self.copy(s_toward, to))]) +
                     turn + [self.after(.125)] + self.play(V['anim - kick'], True))
        prog += block([var(KICK, GT, 0), walking(NE)], [put(KICK, 0)]) + block([var(KICK, GT, 0), self.when(ground, LT, -3 & 0xffffffff)], [put(KICK, 0)]) + block([var(KICK, GT, 0), self.when(ground, GT, 3)], [put(KICK, 0)])      # somebody else has him; off an edge
        none = L('OpSetReference', ['temp cur anim'], lambda o: self.stack(u.ptr(o + 0x28)) == [NOTHING])
        prog += block([var(KICK, EQ, 4), self.due()], [put(KICK, 0), e.op(none)] + block([stick_on()], [self.push(self.copy(s_top), self.facing())]))
        prog += block([var(KICK, EQ, 3), self.due()], [put(KICK, 4), self.after(.125), put(BACK, HEAD)] + block([stick_on()], [e.op(stick), put(BACK, self.copy(s_scratch))]) + self.spin())
        prog += block([var(KICK, EQ, 2), self.due()], [put(KICK, 3), self.after(.25)] + self.everybody((HEAD,), 45, 15, self.hurt) + block([var(HIT, EQ, 1)], sound('marty_kick')) + block([var(HIT, EQ, 0)], sound('marty_kick_whiff')))
        prog += block([var(KICK, EQ, 1), self.due()], [put(KICK, 2), self.after(.1)])
        stop = e.op(next(o for o in sc.ops if cls(o) == 'OpFlowBehavior' and u.word(o + rc.BRANCH_OFF) == 0xffffffff), br=('end',))
        prog += block([var(KICK, GT, 0)], [self.face(BACK, ADD, SPIN)] +
                      block([var(KICK, LE, 2)], block([var(HAVE, EQ, 0)], [self.push(30, HEAD)]) + block([var(HAVE, EQ, 1), self.when(near, GT, 5, to)], [self.push(40, HEAD)]) + block([var(HAVE, EQ, 1), self.when(near, LE, 5, to)], [self.push(0, HEAD)])) +
                      block([var(KICK, GE, 3)], [self.push(0, HEAD)]) + [stop])
        at = next(n for n, o in enumerate(sc.ops) if cls(o) == 'OpUserBehavior') - 1; assert cls(sc.ops[at]) == 'OpFlowBuiltInBehavior', cls(sc.ops[at])      # the end of what runs every frame, before the behaviors
        e.insert(sc, at, prog); hit = sc.ops.index(L('OpCheckValue', ['interrupted?'])); e.insert(sc, hit + 1, [put(KICK, 0)]); e.insert(sc, 2, [put(KICK, 0)])
        return attacks, careless, at, len(prog)


if __name__ == '__main__':
    B, O = sys.argv[1:3]; CHEAT = glob_key(json.load(open(f'{O}/global_index.json'))['Marty_Kick'])
    for lv in sys.argv[3:]:
        src = f'{O}/{lv}.level.bld'; k = Kick(src if os.path.exists(src) else f'{B}/{lv}.level.bld', CHEAT)
        if CHEAT in k.u.ext_keys: print(lv, "Marty's kick done already"); continue
        r = k.patch(); k.e.save(f'{O}/{lv}.level.bld'); print("Marty's kick:", lv, *r)
