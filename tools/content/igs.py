"""Small assembler for script/content edits of PC level.bld files, on top of tools/costumes/igzappend.py.

  ed = Edit('level.bld')
  s  = ed.string('Shop_Upwarp')                 new StringInfo; its text is the next string of the paks (see pak.py)
  v  = ed.value('Cheat_X', 0)                   new ValueInfo (global.bld: goes to the end of the master list -> glob_key(index))
  o  = ed.op(src_op, repl={old: new}, lit={1: 2}, ext={key: key}, br=('rel', 3))   clone of an existing op
  ed.insert(script, pc, [o, ...])               put ops in front of the op that is now at pc
  ed.save('out.bld')

References: an int is the address of an object of the level itself, a Ref is something made by this Edit.
Rules learned the hard way:
- StringInfos take the paks' strings in file order (StringInfo::postRead walks one running pointer; names starting with '^' take none), so a new
  StringInfo needs one more string at the end of EVERY pak. Nothing checks a count or a length.
- every named, non-op object is shared by clones, never copied (a private PlacementReference "Item Icon" crashes the shop).
- OpUserBehavior +0x28 is its own pc.
- copy a block with ops(), not op by op: ops use the results of other ops of their block (a FIND-VAR's variable); a copy that still points at the
  original reads a null there (crash 0x14 in the shop).
"""
import os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'costumes'))
import restore_costumes as rc                                   # noqa: E402
from igzappend import Level, Appender, Job, top_list            # noqa: E402

THIS_PC = 0x28
ASSETS = {'ActorInfo', 'ScriptInfo', 'ScriptSet', 'ValueInfo', 'ModelInfo', 'SoundInfo', 'SpriteInfo', 'StringInfo', 'CameraInfo', 'TFBBodyInfo',
          'ParticleInfo', 'AnimationInfo', 'PathInfo', 'LightInfo'}


def ihash(s):
    """the engine's string hash (igHash), as in tools/costumes/ps3keys.py"""
    d = s.encode('latin1'); n = len(d); M = 0xffffffff; c = n; p = 0
    sx = lambda b: b - 256 if b >= 128 else b
    for _ in range(n >> 2):
        b0, b1, b2, b3 = d[p:p + 4]; p += 4
        c = (b1 + c + (b0 << 8)) & M; t = ((b2 << 8) + b3) & M; b = c
        c = (b ^ (((t << 11) & M) ^ ((b << 16) & M))) & M; c = (c + (c >> 11)) & M
    r = n & 3
    if r == 1:
        c = (c + sx(d[p])) & M; c ^= (c << 10) & M; c = (c + (c >> 1)) & M
    elif r == 2:
        c = (d[p + 1] + c + (d[p] << 8)) & M; c ^= (c << 11) & M; c = (c + (c >> 17)) & M
    elif r == 3:
        c = (d[p + 1] + c + (d[p] << 8)) & M; e = ((((sx(d[p + 2]) * 4) & M) ^ c) << 16) & M; c ^= e; c = (c + (c >> 11)) & M
    c ^= (c << 3) & M; c = (c + (c >> 5)) & M; c ^= (c << 4) & M; c = (c + (c >> 17)) & M; c ^= (c << 25) & M
    return (c + (c >> 6)) & M


def glob_key(i): return ihash('global.bld.%dGLOB_ASSET%d' % (i, i))


assert glob_key(1547) == 0x7df62a56 and glob_key(1322) == 0x0b7479d9


class Ref:
    def __init__(self, job, src): self.job, self.src = job, src


class Op:
    def __init__(self, ref, br): self.ref, self.br = ref, br


class Edit:
    def __init__(self, path):
        self.u = Level(path); self.app = Appender(self.u); self.scripts = {}; self.ins = {}; self.strings = []; self.values = []
        self.words = []            # (address or (Ref, off), value or Ref)
        self.members = {}          # list object -> [new members]

    # ---- lookup
    def one(self, cls, name):
        h = self.u.find(cls, name)
        if len(h) != 1: raise SystemExit(f'{cls} {name!r}: {len(h)} objects')
        return h[0]

    def script(self, name):
        if name not in self.scripts:
            old = rc.CL; rc.CL = ''
            try: self.scripts[name] = rc.Script(self.u, name)
            finally: rc.CL = old
        return self.scripts[name]

    def reach(self, a, stop_named=True, depth=6):
        """objects an op refers to through its stacks (named things are included, not entered)"""
        u = self.u; seen = set(); todo = [(a, 0)]
        while todo:
            x, d = todo.pop()
            if x in seen: continue
            seen.add(x)
            if d >= depth or (d and stop_named and self.shared(x)): continue
            for off in range(4, u.osize(x), 4):
                t = u.ptr(x + off)
                if t and t in u.objects: todo.append((t, d + 1))
            li = u.list_info(x)
            if li and li[2] == 4:
                for j in range(li[1]):
                    t = u.ptr(li[0] + 4 * j)
                    if t and t in u.objects: todo.append((t, d + 1))
        seen.discard(a); return seen

    def pcs(self, sc, cls, *refs):
        """pcs of ops of class cls that refer to every object in refs"""
        return [pc for pc, op in enumerate(sc.ops) if self.u.obj_class(op) == cls and set(refs) <= self.reach(op)]

    def pc1(self, sc, cls, *refs):
        r = self.pcs(sc, cls, *refs)
        if len(r) != 1: raise SystemExit(f'{cls} with {[self.u.describe(x) for x in refs]}: pcs {r}')
        return r[0]

    def shared(self, a):
        c = self.u.obj_class(a)
        return c in ASSETS or c.startswith('ig') or c in rc.VAR_CLASSES or c.startswith('Op') or bool(self.u.name(a))

    # ---- new things
    def clone(self, src, repl=None, ext=None, lit=None, name=None, top=False, inner=()):
        """clone src; everything shared stays shared, unless replaced through repl or listed in inner"""
        repl = repl or {}; inner = set(inner)
        if lit and any(k in (0, 1) for k in lit): raise SystemExit('literal 0/1 is not unique inside an op: clone one with another value')
        def b(a):
            if a == src or a in inner: return None
            if a in repl:
                r = repl[a]; return ('job', r.job, r.src) if isinstance(r, Ref) else ('u', r)
            return ('u', a) if self.shared(a) else None
        j = self.app.add(Job(self.u, [src], boundary=b, ext_remap=ext, lit_remap=lit, renames={src: name} if name else None, top=top,
                             label=name or self.u.describe(src)))
        return Ref(j, src)

    def string(self, name, src=None):
        src = src or self.u.find('StringInfo')[0]
        if name[0] == '^' or self.u.find('StringInfo', name): raise SystemExit('StringInfo name taken: ' + name)
        r = self.clone(src, name=name); self.strings.append(name); return r

    def value(self, name, v, src=None):
        src = src or self.one('ValueInfo', 'Cheat_MirrorMode')
        r = self.clone(src, name=name, top=True)
        self.words += [((r, 0x24), v), ((r, 0x28), v)]; self.values.append((name, r)); return r

    def op(self, src, repl=None, ext=None, lit=None, br=None): return Op(self.clone(src, repl, ext, lit), br)

    def const(self, op, v):
        """set the only integer literal of a cloned op, whatever it was (0 and 1 included)"""
        r = op.ref; u = self.u
        h = [x for x in self.reach(r.src) if not self.shared(x) and u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0]
        if len(h) != 1: raise SystemExit(f'const: {len(h)} literals')
        self.words.append(((Ref(r.job, h[0]), 0x20), v)); return op

    def ops(self, sc, s, e, repl=None, ext=None, lit=None):
        """clone ops s..e-1 of sc, branches relative to the copy (or to the same place outside)"""
        # one job: an op that uses the result of another op of the block (FIND-VAR, spawn, loop) must mean the copy, not the original
        block = {sc.ops[pc] for pc in range(s, e)}; repl = repl or {}
        def b(a):
            if a in block: return None
            if a in repl:
                r = repl[a]; return ('job', r.job, r.src) if isinstance(r, Ref) else ('u', r)
            return ('u', a) if self.shared(a) else None
        j = self.app.add(Job(self.u, [sc.ops[pc] for pc in range(s, e)], boundary=b, ext_remap=ext, lit_remap=lit, top=False, label=f'ops {s}..{e}'))
        out = []
        for pc in range(s, e):
            br = None
            if self.u.obj_class(sc.ops[pc]) in rc.BRANCH_CLASSES:
                v = sc.br(pc)
                if v != 0xFFFFFFFF: br = ('rel', v - pc) if s <= v <= e else ('pc', v)
            out.append(Op(Ref(j, sc.ops[pc]), br))
        return out

    def insert(self, sc, pc, ops): self.ins.setdefault(sc.si, (sc, []))[1].append((pc, ops))

    def add_member(self, lst, ref):
        """append ref to list object lst (or to the first list a ScriptSet points at)"""
        u = self.u
        if not u.list_info(lst):
            c = [u.ptr(lst + o) for o in range(0, u.osize(lst), 4)]; c = [t for t in c if t and t in u.objects and u.list_info(t)]
            if not c: raise SystemExit(f'{u.describe(lst)}: no list')
            lst = c[0]
        self.members.setdefault(lst, []).append(ref)

    def poke(self, a, v): self.words.append((a, v))

    def ext_key(self, idx, key):
        """replace the external key at table index idx (used for unresolved placeholders bound to global assets)"""
        self.app.ext_key_edit[idx] = key

    def retarget(self, owner, old, new):
        """every pointer word reachable from op `owner` that points at old -> new; the stacks must not be shared with other ops"""
        u = self.u; hit = 0
        for x in self.reach(owner) | {owner}:
            if self.shared(x) and x != owner: continue
            locs = [x + o for o in range(4, u.osize(x), 4)]
            li = u.list_info(x)
            if li and li[2] == 4: locs += [li[0] + 4 * j for j in range(li[1])]
            for l in locs:
                if u.ptr(l) == old: self.words.append((l, new)); hit += 1
        if hit != 1: raise SystemExit(f'retarget {u.describe(old)}: {hit} places')

    # ---- output
    def _off(self, r): return r.job.obj_off[r.src] if isinstance(r, Ref) else r - self.u.sec1

    def _splice(self, sc, ins):
        u = self.u; ins = sorted(ins, key=lambda x: x[0]); n = len(sc.ops)
        ext_pc = lambda v: v + sum(len(o) for at, o in ins if v > at)
        own_pc = lambda v: v + sum(len(o) for at, o in ins if v >= at)
        order = []
        for pc in range(n + 1):
            for at, ops in ins:
                if at == pc: order += [(o, None) for o in ops]
            if pc < n: order.append((None, pc))
        ai = self.app.new_array(lambda app: [self._off(o.ref) if o else sc.ops[pc] - u.sec1 for o, pc in order])
        def patch(app):
            sec = app.sec; W = lambda o, v: struct.pack_into('<I', sec, o, v); ol = sc.oplist - u.sec1; m = len(order)
            W(ol + 0x14, app.array_off(ai)); W(ol + 8, m); W(ol + 0xC, m); W(ol + 0x10, (u.word(sc.oplist + 0x10) & 0xff000000) | (m * 4))
            for i, (o, pc) in enumerate(order):
                a = sc.ops[pc] if o is None else o.ref.src; at = self._off(a if o is None else o.ref); cl = (u if o is None else o.ref.job.src).obj_class(a)       # (the op may come from another level)
                if cl == 'OpUserBehavior': W(at + THIS_PC, i)
                if cl not in rc.BRANCH_CLASSES: continue
                if o is None:
                    v = u.word(a + rc.BRANCH_OFF)
                    if v != 0xFFFFFFFF: W(at + rc.BRANCH_OFF, ext_pc(v))
                elif o.br is None: W(at + rc.BRANCH_OFF, i + 1)
                elif o.br[0] == 'end': W(at + rc.BRANCH_OFF, 0xFFFFFFFF)        # the script is done for this frame
                elif o.br[0] == 'rel': W(at + rc.BRANCH_OFF, i + o.br[1])
                elif o.br[0] == 'pc': W(at + rc.BRANCH_OFF, ext_pc(o.br[1]))        # a place outside, given as an old pc
                else: raise ValueError(o.br)
        self.app.post(patch)

    def _extend(self, lst, refs):
        u = self.u; arr, cnt, es, raw = u.list_info(lst); old = [u.word(arr + 4 * i) for i in range(cnt)]
        ai = self.app.new_array(lambda app: old + [self._off(r) for r in refs]); m = cnt + len(refs)
        if any(w >> 24 for w in old): raise SystemExit('list with external members')
        def patch(app):
            o = lst - u.sec1
            for f, v in ((0x14, app.array_off(ai)), (8, m), (0xC, m), (0x10, (u.word(lst + 0x10) & 0xff000000) | (m * 4))): struct.pack_into('<I', app.sec, o + f, v)
        self.app.post(patch)

    def save(self, out):
        for sc, ins in self.ins.values(): self._splice(sc, ins)
        for lst, refs in self.members.items(): self._extend(lst, refs)
        def pokes(app):
            for a, v in self.words:
                o = self._off(a[0]) + a[1] if isinstance(a, tuple) else a - self.u.sec1
                if isinstance(v, float): struct.pack_into('<f', app.sec, o, v)
                else: struct.pack_into('<I', app.sec, o, self._off(v) if isinstance(v, Ref) else (v if isinstance(a, tuple) else (v - self.u.sec1 if v in self.u.objects else v)) & 0xffffffff)
        self.app.post(pokes)
        import contextlib, io
        with contextlib.redirect_stdout(io.StringIO()) as f:
            self.app.plan(); data = self.app.build()
        miss = [j.label for j in self.app.jobs if j.lit_remap and not getattr(j, 'lit_hits', 0)]        # (keys are signed: 0xffffffff is -1)
        if miss: raise SystemExit(f'literal not found in {miss}')
        print(f.getvalue().strip().splitlines()[-1]); open(out, 'wb').write(data)
        n = len(top_list(self.u))
        return {nm: n + i for i, (nm, _) in enumerate(self.values)}


def is_const(e, a, v):
    """a = an RHS that is just the integer v"""
    if not a or e.u.obj_class(a) != 'ValueRHSVariant': return False
    r = e.reach(a); return len(r) == 1 and all(e.u.obj_class(x) == 'RHSValueStack' and e.u.word(x + 8) == 0 and e.u.word(x + 0x20) == v for x in r)       # (+0x1c, the type, is numbered per file)


def ext_words(e, op):
    """places (in the level's table of external names) of the globals an op uses"""
    u = e.u; r = []
    for x in e.reach(op) | {op}:
        li = u.list_info(x)
        if li and li[2] == 4 and not e.shared(x): r += [u.word(li[0] + 4 * i) & 0xffffff for i in range(li[1]) if u.word(li[0] + 4 * i) >> 24 == 0x80]
    return r
