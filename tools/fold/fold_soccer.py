"""Fold the Soccer minigame into IslandFever (one level file, story or Soccer by the global "Minigame Launch Mode").

usage: python3 -I fold_soccer.py ISLANDFEVER_level.bld SOCCER_level.bld OUT.bld [--plan]

IslandFever already holds the whole soccer game and its minigame front end (start_game_menus.ai shows the Soccer menu when the
flag is 1 and removes itself when it is 0). What it lacks, found by walking every ScriptInfo both levels share in parallel
(slots.py logic below): 22 pointer slots that are NULL in IslandFever where Soccer points at a Soccer-only object (the extra team
players and goalie templates, the pick-player UI, player numbers, the awards podium, PLAYER_HEADS/NAMES, Alex Slide Ouch).
This tool
  1. clones those objects (and everything only Soccer has under them) from Soccer into IslandFever (igzappend; an object of the
     same class + name that IslandFever already has is reused, ScriptSets by name + copy index),
  2. fills the 22 slots with the clones (new ROFS entries: IslandFever leaves null slots out of its relocation list),
  3. sets TEMP___ActivateSoccer's activation buffer (+0x12C) to 0: actors with a nonzero buffer only run near the player, and
     this one (it turns "Soccer Start Game" = 1 from the menu into a soccer game) sits at the soccer field, far from the story
     start. In story mode nothing sets "Soccer Start Game" (only the minigame menu does), so an always-live activator is inert.
  4. gates the story in minigame mode: see STORY_GATES.
"""
import os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'costumes'))
sys.path.insert(0, os.path.join(HERE, '..', 'mango_uttp'))
from igzappend import Appender, Job  # noqa: E402
from igz import Level  # noqa: E402

ACTIVATOR = 'TEMP___ActivateSoccer'
ACT_BUFFER = 0x12C   # AbstractPlacement _activationRangeBuffer ("deactivation buffer"); 0 = always live
# Classes whose name identifies the object (paths, unique script names): an IslandFever object of the same class + name (+ copy
# index for the 8 category copies of a ScriptSet) is the same thing. Model internals (igGeometry, igActor2, ... with generic names
# like J_Root) are never matched by name: they come with their model.
REUSE = {'ScriptInfo', 'ActorInfo', 'ModelInfo', 'TFBBodyInfo', 'TFBAnimationInfo', 'igImage2', 'SoundInfo', 'ValueInfo',
         'StringInfo', 'SpriteInfo', 'CameraInfo', 'ScriptSet', 'ScriptReference', 'PlacementReference', 'FontInfo'}
UNDEFINED = 0x07F087A3   # external key of "undefined": how a level stores a reference to an object it does not have


def scripts(u): return {u.name(a): a for a in u.objects if u.obj_class(a) == 'ScriptInfo'}


def null_slots(S, I):
    """[(I slot abs addr, S target obj)] for every pointer slot reachable from a shared ScriptInfo that is set in S, null in I."""
    found, seen = [], set()
    def walk(a, b):
        if (a, b) in seen: return
        seen.add((a, b))
        ca = S.obj_class(a)
        if ca != I.obj_class(b) or S.osize(a) != I.osize(b): return
        if S.name(a) and ca != 'ScriptInfo' and not ca.startswith('Op'): return   # named leaf: compared by its referrer
        pairs = [(a + o, b + o) for o in range(4, S.osize(a), 4) if not (S.is_list_class(ca) and o == 0x14)]
        if S.is_list_class(ca):
            ls, li = S.list_info(a), I.list_info(b)
            if ls and li and ls[2] == 4 and li[2] == 4 and ls[1] == li[1]:
                pairs += [(ls[0] + 4 * j, li[0] + 4 * j) for j in range(ls[1])]
        for sl, il in pairs:
            if sl not in S.fix[6]: continue
            ps = S.ptr(sl); pi = I.ptr(il) if il in I.fix[6] else None
            if ps and not pi and ps in S.objects:
                if il in I.fix[7]:   # IslandFever's dangling reference = external "undefined"; any other external is real
                    if I.ext_keys[I.word(il) & 0x7fffffff] == UNDEFINED: found.append((il, ps))
                    continue
                if any(il in I.fix[k] for k in (4, 0xc)): continue
                if I.word(il) != 0: raise SystemExit(f'slot {il:#x} not null in IslandFever')
                found.append((il, ps)); continue
            if ps and pi and ps in S.objects and pi in I.objects: walk(ps, pi)
    ss, si = scripts(S), scripts(I)
    for n in sorted(set(ss) & set(si)): walk(ss[n], si[n])
    return found


# Flag gates. The level's own pattern (Soccer: start_game_menus.ai pcs 13-15; Juicy Juicy: hungry_hippos_start_game_menus.ai):
#   IF [Minigame Launch Mode] == 0 { OpRemove(self); flow end }
# cloned as the first op of each script's OpStartUp, with the literal set per script:
#   1 = remove in minigame mode (story actors), 0 = remove in story mode (minigame-only actors).
FLAG_KEY = 0x542B4DA4   # external key of "Minigame Launch Mode"
LIT_OFF = 0x20   # RHSValueStack: int literal (checked: start_game_menus pc 12 holds 2 there, pc 13 holds 0)
GATE_SRC = 'start_game_menus.ai'
STORY_GATES = {   # script basename -> flag value that removes the actor
    '_Level_Master_Photog.ai': 1,   # story master: spawns the player at the save point, story state machine
    'CS_IF_Level_Intro.ai': 1,      # starts "Level Intro Cutscene" unconditionally
    'Player_Number.ai': 0,          # Number 1-4 (grafted): Soccer_NPC spawns them in the story match too
}


def gate_literal(I, op):
    """OpCheckValue +0x30 -> ValueRHSVariant, whose +8 points at the RHSValueStack right behind it."""
    lit = I.resolve(I.word(I.ptr(op + 0x30) + 8))
    return lit if I.obj_class(lit) == 'RHSValueStack' else None


def find_gate_block(I, src):
    """First pc of OpCheckValue(flag == 0) + OpRemove + OpFlowBehavior in script src whose value side is the flag external."""
    want = ['OpCheckValue', 'OpRemove', 'OpFlowBehavior']
    for pc in range(len(src.ops) - 2):
        if [I.obj_class(o) for o in src.ops[pc:pc + 3]] != want: continue
        op = src.ops[pc]; vs = I.ptr(op + 0x28); lit = gate_literal(I, op)
        if not vs or vs not in I.objects or lit is None or I.word(lit + LIT_OFF) != 0: continue
        li = I.list_info(vs)   # ValueStack is a list; its element array holds the external
        if li and any(li[0] + 4 * j in I.fix[7] and I.ext_keys[I.word(li[0] + 4 * j) & 0x7fffffff] == FLAG_KEY
                      for j in range(li[1])):
            return pc
    raise SystemExit('no "flag == 0 -> remove self" block in the gate source script')


def add_gates(app, I, gates=None, src_name=GATE_SRC):
    import restore_crown as rc2
    gates = STORY_GATES if gates is None else gates
    full = {I.name(a).split('/')[-1]: I.name(a) for a in I.objects if I.obj_class(a) == 'ScriptInfo'}
    src = rc2.script(I, full[src_name])
    s = find_gate_block(I, src); e = s + 3
    lit = gate_literal(I, src.ops[s])
    named = lambda a: I.obj_class(a).startswith('ig') or (bool(I.name(a)) and not I.obj_class(a).startswith('Op'))
    jobs = []
    for base, val in gates.items():
        sc = rc2.script(I, full[base])
        su = [pc for pc, o in enumerate(sc.ops) if I.obj_class(o) == 'OpStartUp']
        if len(su) != 1: raise SystemExit(f'{base}: {len(su)} OpStartUp')
        job = app.add(Job(I, src.ops[s:e], boundary=lambda a: ('u', a) if named(a) else None, top=False,
                          label=f'gate {base}'))
        app.post(lambda app, job=job, val=val: struct.pack_into('<i', app.sec, job.obj_off[lit] + LIT_OFF, val))
        rc2.splice(app, I, sc, [(su[0] + 1, job, src, s, e)])
        print(f'gate: {base} removes itself when the flag is {val} (StartUp pc {su[0]}; block {src_name} pcs {s}..{e - 1})')
        jobs.append((job, val))
    return jobs


def plan_graft(app, S, I):
    """Queue the clone of every object behind null_slots(S, I); returns (slots, job)."""
    slots = null_slots(S, I)
    roots = sorted({t for _, t in slots})
    print(f'{len(slots)} null slots, {len(roots)} roots:', ', '.join(f'{S.obj_class(t)} {S.name(t)}' for t in roots))
    # reuse map: (class, name, copy index) -> IslandFever object
    def keyed(u):
        m, k = {}, {}
        for a in sorted(u.objects):
            n = u.name(a)
            if not n: continue
            c = u.obj_class(a); i = k.get((c, n), 0); k[(c, n)] = i + 1
            m[(c, n, i)] = a
        return m
    im, sm = keyed(I), keyed(S)
    s_key = {v: k for k, v in sm.items()}
    rootset = set(roots)
    def boundary(a):
        if a in rootset: return None
        k = s_key.get(a)
        if k and k in im and k[0] in REUSE: return ('u', im[k])
        return None
    return slots, app.add(Job(S, roots, boundary=boundary, label='graft'))


def report_graft(S, job):
    from collections import Counter
    named_new = Counter((S.obj_class(a), S.name(a)) for a in job.order if S.name(a))
    print('cloned named objects:', len(named_new))
    for (c, n), v in sorted(named_new.items()): print(f'   {c:22s} {n}' + (f' x{v}' if v > 1 else ''))
    new_str = [a for a in job.order if S.obj_class(a) == 'StringInfo']
    if new_str: print('NEW StringInfos (need pak strings):', [S.name(a) for a in new_str])


def fill_slots(app, I, slots, job):
    """Post step: point the null slots at the clones."""
    for il, t in slots:
        o = il - I.sec1
        struct.pack_into('<I', app.sec, o, job.obj_off[t]); app.extra_rofs.append(o)
        if il in I.fix[7]: app.drop_rext.add(o)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 3: raise SystemExit(__doc__)
    if_path, sc_path, out = args
    I, S = Level(if_path), Level(sc_path)
    app = Appender(I); app.new_section_ok = True   # the extra players' meshes/textures (~8 MB) fit no existing data section
    slots, job = plan_graft(app, S, I)
    add_gates(app, I)
    app.plan()
    report_graft(S, job)
    if '--plan' in sys.argv: return
    act = [a for a in I.objects if I.obj_class(a) == 'ActorInfo' and I.name(a) == ACTIVATOR]
    if len(act) != 1: raise SystemExit(f'{ACTIVATOR}: {len(act)} found')
    def post(app):
        fill_slots(app, I, slots, job)
        struct.pack_into('<f', app.sec, act[0] - I.sec1 + ACT_BUFFER, 0.0)
    app.post(post)
    data = app.build()
    open(out, 'wb').write(data)
    print('fold ->', out, len(data))


if __name__ == '__main__':
    main()
