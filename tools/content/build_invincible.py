"""build_invincible.py BASE_DIR OUT_DIR [LEVEL...]: add the Melman and Mort invulnerability cheats.

The original invulnerability cheats are global ValueInfos tested by the shared Generic_Hurt.ai (which removes a hurt before it
reaches the health controller) and HealthController.ai (which skips the damage).  The Alex, Gloria and Marty branches already
exist; Melman has an ActorInfo in eight levels but no branch, and Mort is only playable in Morts_Adventure (Mort_Player).  This
builder adds the same check for DF_Invincible_Melman / DF_Invincible_Mort behind the existing chain, without changing the other
characters or the vanilla path when the cheat is off.

Reads OUT_DIR/LEVEL when an earlier step has written it.  The new test is cloned from the existing Marty check; the actor
reference is an existing ScriptGroupStack pointing at Melman / Mort_Player (or a clone of one, for levels where the compiler
left the Marty placeholder undefined)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, ext_words, is_const
from igzappend import top_list
B, O = sys.argv[1:3]
IX = json.load(open(f'{O}/global_index.json'))
bg = Edit(f'{B}/global.level.bld'); T = [bg.u.name(a) for a in top_list(bg.u)]
MARTY = glob_key(T.index('DF_Invincible_Marty'))
DEFAULT = ['Waterhole', 'IslandFever', 'RitesOfPassage', 'BraveNewWild', 'Prepare2Launch', 'Prepare2Launch_Plane', 'FixThePlane', 'Wooing_Gloria', 'Morts_Adventure']


def stack_actor(e, st):
    u = e.u; li = u.list_info(st)
    if not li or li[2] != 4 or li[1] != 1: return None
    if u.word(li[0]) >> 31: return None
    p = u.ptr(li[0])
    return p if p in u.objects and u.obj_class(p) == 'ActorInfo' else None


def check_for(e, template, actor_name, br):
    """Clone a CheckReference op (the Marty check) and point its ScriptGroupStack at ActorInfo actor_name."""
    u = e.u; actor = e.one('ActorInfo', actor_name)
    old = u.ptr(template + 0x30)
    assert old in u.objects and u.obj_class(old) == 'ScriptGroupStack', u.describe(old)
    if stack_actor(e, old) == actor:
        return e.op(template, br=br)
    direct = [x for x in u.find('ScriptGroupStack') if stack_actor(e, x) == actor]
    if direct:
        return e.op(template, repl={old: direct[0]}, br=br)
    tmpl = next((x for x in u.find('ScriptGroupStack') if stack_actor(e, x)), None)
    if tmpl is None: raise SystemExit(f'{actor_name}: no ScriptGroupStack to copy')
    ref = e.clone(tmpl, repl={stack_actor(e, tmpl): actor})
    return e.op(template, repl={old: ref}, br=br)


def invincible_if(e, op, newkey, br):
    idxs = ext_words(e, op)
    if len(idxs) != 1: raise SystemExit(f'expected one global in invincible test, got {idxs}')
    oldkey = e.u.ext_keys[idxs[0]]
    if oldkey != MARTY: raise SystemExit(f'expected the Marty invulnerability test, got {hex(oldkey)}')
    return e.op(op, ext={oldkey: newkey}, br=br)


def script(e, suffix):
    u = e.u
    a = [x for x in u.find('ScriptInfo') if (u.name(x) or '').endswith(suffix)]
    if len(a) != 1: raise SystemExit(f'{suffix}: {len(a)} scripts')
    return e.script(u.name(a[0]))


def mort_guards(e, newkey):
    """Mort's Adventure has its own one-hit death system (MortIsDying = 1/2, then Goal Failed), not the
    shared health controller (its PlayerHealth stays 0 and Generic_Hurt is unused).  Put the invulnerability
    test in front of every branch that starts a death sequence, so with the cheat on the enemy/hazard keeps
    its normal idle/attack animation but never catches Mort; with it off every branch is unchanged."""
    u = e.u
    # template: the existing "IF [G:DF_Invincible_Marty] > 1 else ..." test (Val 4); clone it as <= 1
    gh = script(e, '/Generic_Hurt.ai')
    cand = [o for o in gh.ops if u.obj_class(o) == 'OpCheckValue' and [u.ext_keys[i] for i in ext_words(e, o)] == [MARTY]]
    if len(cand) != 1: raise SystemExit(f'Morts_Adventure: Generic_Hurt Marty tests {len(cand)}')
    tmpl = cand[0]
    if u.word(tmpl + 0x2c) != 4: raise SystemExit(f'Morts_Adventure: Marty test relation {u.word(tmpl + 0x2c)}')

    def guard(suffix, at, target, why):
        sc = script(e, suffix)
        if not (0 <= at < target < len(sc.ops)): raise SystemExit(f'Morts_Adventure {suffix} guard {at}->{target}')
        o = e.op(tmpl, ext={MARTY: newkey}, br=('pc', target))
        e.words.append(((o.ref, 0x2c), 0))            # <= 1: off/other -> normal branch, on (2) -> skip
        e.insert(sc, at, [o])
        return (suffix, at, target)

    def actor_in(e, op, name):
        return e.one('ActorInfo', name) in e.reach(op) | {op}

    def local_in(e, op, name):
        h = e.u.find('ValueInfo', name)
        return len(h) == 1 and h[0] in e.reach(op) | {op}

    out = []
    # crocs: `IF MortIsDying == 0 else T` followed by `IF collision Mort_Player == 1 else T`
    for suffix, n in (('/CrocSnappy.ai', 1), ('/Croc_LillyPad.ai', 2), ('/Croc_LillyPad2.ai', 2), ('/ResetCollision.ai', 1)):
        sc = script(e, suffix); hits = []
        for pc in range(len(sc.ops) - 1):
            a, b = sc.ops[pc], sc.ops[pc + 1]
            if u.obj_class(a) != 'OpCheckValue' or u.obj_class(b) != 'OpCheckValue': continue
            if not (local_in(e, a, 'MortIsDying') and actor_in(e, b, 'Mort_Player')): continue
            t = sc.br(pc)
            if u.word(a + 0x2c) != 1 or sc.br(pc + 1) != t: continue      # == 0, same else target
            hits.append((pc, t))
        if len(hits) != n: raise SystemExit(f'Morts_Adventure {suffix}: Mort collision guards {hits}, wanted {n}')
        for pc, t in hits: out.append(guard(suffix, pc, t, 'croc'))
    # Tunnel_Croc: collision check -> StopSequence / State toggle / MortIsDying = 2, SetBehavior (twice)
    sc = script(e, '/Tunnel_Croc.ai'); hits = []
    for pc, o in enumerate(sc.ops):
        if u.obj_class(o) != 'OpSetValue' or not local_in(e, o, 'MortIsDying') or not is_const(e, u.ptr(o + 0x28), 2): continue
        prev = [q for q in range(max(0, pc - 4), pc) if u.obj_class(sc.ops[q]) == 'OpCheckValue' and actor_in(e, sc.ops[q], 'Mort_Player')]
        if len(prev) != 1: raise SystemExit(f'Morts_Adventure Tunnel_Croc MortIsDying at {pc}: checks {prev}')
        q = prev[0]
        if not (0 < q < pc and sc.br(q) > pc): raise SystemExit(f'Morts_Adventure Tunnel_Croc guard {q}->{sc.br(q)} at {pc}')
        hits.append((q, sc.br(q)))
    if len(hits) != 2: raise SystemExit(f'Morts_Adventure Tunnel_Croc guards {hits}')
    for pc, t in hits: out.append(guard('/Tunnel_Croc.ai', pc, t, 'tunnel croc'))
    # Lizard: the bite branch that sets $Mort Currently Dying=1 and SetBehavior -> behavior 515 (Mort death)
    sc = script(e, '/Lizard_mort.ai')
    ub = {o: pc for pc, o in enumerate(sc.ops) if u.obj_class(o) == 'OpUserBehavior'}
    sb = [pc for pc, o in enumerate(sc.ops) if u.obj_class(o) == 'OpSetBehavior' and
          any(ub.get(x) == 515 for x in e.reach(o) | {o})]
    if len(sb) != 1: raise SystemExit(f'Morts_Adventure Lizard SetBehavior->515: {sb}')
    pc = sb[0]
    if pc < 4 or u.obj_class(sc.ops[pc - 3]) != 'OpCheckFOV' or u.obj_class(sc.ops[pc - 2]) != 'OpCheckValue' \
       or u.obj_class(sc.ops[pc - 1]) != 'OpSetValue' or sc.br(pc - 3) != sc.br(pc + 1):
        raise SystemExit(f'Morts_Adventure Lizard bite branch differs around {pc}: {[u.obj_class(sc.ops[pc + k]) for k in (-3, -2, -1, 0, 1)]}')
    if not actor_in(e, sc.ops[pc - 3], 'Mort_Player'): raise SystemExit('Morts_Adventure Lizard FOV is not Mort')
    out.append(guard('/Lizard_mort.ai', pc - 2, sc.br(pc - 3), 'lizard'))
    return out


for lv in sys.argv[3:] or DEFAULT:
    p = f'{O}/{lv}.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/{lv}.level.bld'); u = e.u
    mort = lv == 'Morts_Adventure'; key = IX['Invuln_Mort' if mort else 'Invuln_Melman']; newkey = glob_key(key)
    if newkey in u.ext_keys: print(lv, 'invulnerability done already'); continue
    actor = 'Mort_Player' if mort else 'Melman'
    if mort:
        guards = mort_guards(e, newkey)
        e.save(p); print('invulnerability:', lv, actor, 'guards', guards); continue
    # Generic_Hurt.ai: the invulnerability filter before a hurt is put into "pending hurts"
    sc = script(e, '/Generic_Hurt.ai'); cl = [u.obj_class(o) for o in sc.ops]
    if len(cl) != 32 or cl[17] != 'OpCheckReference' or cl[18] != 'OpCheckValue' or cl[21] != 'OpFlow' or cl[22] != 'OpRemove':
        raise SystemExit(f'{lv}: Generic_Hurt.ai looks different: {cl[:26]}')
    if sc.br(19) != 22 or sc.br(21) != 24: raise SystemExit(f'{lv}: Generic_Hurt.ai branches differ')
    if [u.ext_keys[i] for i in ext_words(e, sc.ops[18])] != [MARTY]: raise SystemExit(f'{lv}: Generic_Hurt.ai test is not Marty')
    chk = check_for(e, sc.ops[17], actor, ('pc', 24))           # not this character -> hurt as before; true -> next test
    inel = invincible_if(e, sc.ops[18], newkey, ('pc', 24))     # cheat off -> hurt as before
    skip = e.op(sc.ops[19], br=('pc', 22))                      # cheat on -> Remove SELF (ignore the hurt)
    e.insert(sc, 21, [chk, inel, skip])
    # HealthController.ai: the damage loop, after the Alex/Gloria/Marty tests
    sc = script(e, '/HealthController.ai'); cl = [u.obj_class(o) for o in sc.ops]
    mcs = [pc for pc, o in enumerate(sc.ops) if cl[pc] == 'OpCheckValue' and [u.ext_keys[i] for i in ext_words(e, o)] == [MARTY]]
    if len(mcs) != 1: raise SystemExit(f'{lv}: HealthController.ai Marty tests {mcs}')
    mc = mcs[0]; at = mc + 3
    if [cl[at + k] for k in range(2)] != ['OpCheckReference', 'OpFlow']:
        raise SystemExit(f'{lv}: HealthController.ai chain differs: {cl[mc:mc + 6]} {sc.br(mc + 1)} {sc.br(mc + 2)}')
    hurt, skip_to = sc.br(mc + 2), sc.br(mc + 1)
    if not (at < hurt < skip_to and hurt != skip_to): raise SystemExit(f'{lv}: HealthController.ai branches {at} {hurt} {skip_to}')
    if sc.br(at + 1) != hurt: raise SystemExit(f'{lv}: HealthController.ai placeholder does not go to hurt')
    chk = check_for(e, sc.ops[at], actor, ('pc', hurt))
    inel = invincible_if(e, sc.ops[mc], newkey, ('pc', hurt))
    skip = e.op(sc.ops[mc + 1], br=('pc', skip_to))
    e.insert(sc, at, [chk, inel, skip])
    e.save(p); print('invulnerability:', lv, actor, 'hurt', hurt, 'skip', skip_to, ('guards ' + str(guards)) if guards else '')
