"""build_sprint.py BASE_DIR RETAIL_DIR OUT_DIR [LEVEL...]: Marty's sprint (IslandFever, MartyRace, Waterhole, RitesOfPassage, BraveNewWild).

- Infinite Sprint (Cheat_Marty_SprintJuice == 2) fills the carrot meter itself: the game only kept a sprint going, the first one still needed a carrot.
- Waterhole, RitesOfPassage and BraveNewWild (the New Wild) get the sprint while that cheat is on. Player_Marty.ai is the same script in every level (1369 ops); in levels without carrots the links to the
  meter, its pictures, the sounds and the flames are cut (all lead to one missing name). So Marty gets Island Fever's copy of the script with
  everything it needs; whatever the level has under the same name is used from there. Without the cheat it behaves as before (there are no carrots).
Waterhole and RitesOfPassage are read from OUT_DIR (build_hats.py writes them), the others from the base."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Op, Ref, ext_words, glob_key      # noqa: E402
from igzappend import Level, Job                         # noqa: E402
import igs
B, R, O = sys.argv[1:4]
JUICE, NAME = glob_key(1190), '/Player_Marty.ai'
OPS = 1369


def marty(e):
    n = [e.u.name(a) for a in e.u.find('ScriptInfo') if (e.u.name(a) or '').endswith(NAME)]
    if len(n) != 1: raise SystemExit(f'{NAME}: {n}')
    sc = e.script(n[0])
    if len(sc.ops) != OPS: raise SystemExit(f'{NAME}: {len(sc.ops)} ops')
    return sc


def places(f, sc):
    """(IF cheat == 2, meter = its maximum), the two tests "meter == 0: no boost", the tests of disable_sprint before them, the meter's picture"""
    u = f.u; cl = [u.obj_class(o) for o in sc.ops]
    cheat = [pc for pc, o in enumerate(sc.ops) if cl[pc] == 'OpCheckValue' and JUICE in [u.ext_keys[i] for i in ext_words(f, o)]]
    empty = [pc for pc, c in enumerate(cl) if c == 'OpCheckValue' and cl[pc + 1] == 'OpStartSequence' and any(u.name(x) == 'Marty_Sprint_NoBoosts' for x in f.reach(sc.ops[pc + 1]))]
    off = [next(pc for pc in range(p, 0, -1) if cl[pc] == 'OpCheckValue' and any(x in f.reach(sc.ops[pc]) for x in [sc.vars.get(k) for k in sc.vars] if x and u.tstr[u.word(x + 0x2c)] == 'disable_sprint')) for p in empty]
    back = [pc for pc, o in enumerate(sc.ops) if cl[pc] == 'OpSetValue' and any(u.name(x) == 'UI_CarrotBack' for x in f.reach(o))]
    if len(cheat) != 1 or cl[cheat[0] + 1] != 'OpSetValue' or len(empty) != 2 or len(back) != 2: raise SystemExit(f'places: {cheat} {empty} {off} {back}')
    return cheat[0], empty, off, back[0]


def fill(f, sc):
    c, empty, off, back = places(f, sc)
    for p in empty: f.insert(sc, p, [f.op(sc.ops[c], br=('rel', 2)), f.op(sc.ops[c + 1])])
    return c, empty, off, back


def graft(src, out, level):
    f = Edit(f'{R}/IslandFever.level.bld'); fs = marty(f); e = Edit(src); u = e.u; old = marty(e); w = f.u; e.app.new_section_ok = True
    have = {}
    for a in u.objects:
        n, c = u.name(a), u.obj_class(a)
        if n and c in igs.ASSETS: have.setdefault((c, n), []).append(a)
    def boundary(a):
        n, c = w.name(a), w.obj_class(a)
        if a == fs.si or not n or c not in igs.ASSETS: return None
        h = have.get((c, n)); return ('u', h[0]) if h else None
    job = e.app.add(Job(w, [fs.si], boundary=boundary, label='sprint', top=True))
    # the edits of the copied script: ops made from Island Fever's
    c, empty, off, back = places(f, fs); one = lambda pc: Ref(op_job, fs.ops[pc])
    def copy(pc, br=None):
        s = {fs.ops[pc]}
        def b(a):
            if a in s: return None
            if boundary(a): return boundary(a)
            return ('job', job, a) if f.shared(a) else None
        return Op(Ref(e.app.add(Job(w, [fs.ops[pc]], boundary=b, top=False, label=f'op {pc}')), fs.ops[pc]), br)
    ins = [(back, [copy(c, ('pc', back + 2))])]                                  # the meter's picture only with the cheat
    for p, o in zip(empty, off): ins += [(o, [copy(c, ('pc', fs.br(o + 1)))]), (p, [copy(c, ('rel', 2)), copy(c + 1)])]
    splice(e, job, fs, w, ins)
    n = 0
    for a in u.objects:                                                         # whoever uses the old script
        for o in range(4, u.osize(a), 4):
            if u.ptr(a + o) == old.si and u.obj_class(a) != 'ScriptInfo': e.words.append((a + o, Ref(job, fs.si))); n += 1; who = u.describe(a)
    if not n: raise SystemExit('nobody uses the script')
    e.save(out); new = sorted({f'{w.obj_class(a)[:-4]}:{w.name(a)}' for a in job.order if w.name(a) and w.obj_class(a) in igs.ASSETS})
    print(f'{level}: sprint from Island Fever,', n, 'user(s)', who, len(job.order), 'objects,', len(new), 'assets:', ' '.join(new))


def splice(e, job, sc, w, ins):
    """Edit._splice for a script that is itself a copy of the job"""
    import struct
    from igs import rc, THIS_PC
    ins = sorted(ins, key=lambda x: x[0]); n = len(sc.ops)
    ext_pc = lambda v: v + sum(len(o) for at, o in ins if v > at); order = []
    for pc in range(n):
        for at, ops in ins:
            if at == pc: order += [(o, None) for o in ops]
        order.append((None, pc))
    off = lambda a: job.obj_off[a]
    ai = e.app.new_array(lambda app: [e._off(o.ref) if o else off(sc.ops[pc]) for o, pc in order])
    def patch(app):
        W = lambda o, v: struct.pack_into('<I', app.sec, o, v); ol = off(sc.oplist); m = len(order)
        W(ol + 0x14, app.array_off(ai)); W(ol + 8, m); W(ol + 0xC, m); W(ol + 0x10, (w.word(sc.oplist + 0x10) & 0xff000000) | (m * 4))
        for i, (o, pc) in enumerate(order):
            a = sc.ops[pc] if o is None else o.ref.src; at = off(a) if o is None else e._off(o.ref); cl = w.obj_class(a)
            if cl == 'OpUserBehavior': W(at + THIS_PC, i)
            if cl not in rc.BRANCH_CLASSES: continue
            if o is None:
                v = w.word(a + rc.BRANCH_OFF)
                if v != 0xFFFFFFFF: W(at + rc.BRANCH_OFF, ext_pc(v))
            else: W(at + rc.BRANCH_OFF, i + 1 if o.br is None else i + o.br[1] if o.br[0] == 'rel' else ext_pc(o.br[1]))
    e.app.post(patch)


GRAFT = ('Waterhole', 'RitesOfPassage', 'BraveNewWild')
for l in sys.argv[4:] or ('IslandFever', 'MartyRace') + GRAFT:
    first = (f'{O}/{l}.level.bld',) if l in GRAFT[:2] else ()      # (behind build_hats.py)
    src = next(p for p in first + (f'{B}/{l}.level.bld', f'{R}/{l}.level.bld') if os.path.exists(p))
    if l in GRAFT: graft(src, f'{O}/{l}.level.bld', l); continue
    e = Edit(src); print(l, 'carrot meter filled by the cheat at', fill(e, marty(e))[1]); e.save(f'{O}/{l}.level.bld')
