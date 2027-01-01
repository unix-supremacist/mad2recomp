"""build_romhack_policy.py OUT_DIR: romhack counter/price/gate integration patches.

Runs after the normal content builders.  Adds the shared price/counter/gate hooks to the
built files without touching the fixed vanilla save fields:

- Duty Free: every price branch reads the shared global price tier (Give Coins stays fixed
  at 100 -> 99 net); Total Money adds the host-collected extra coin value.
- global PauseController Progress: per-world rows and Total Progress add the extra
  collected/total monkeys and coin value.
- map_master: each area's chimp counter adds the extra collected/total monkeys.
"""
import glob, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, ext_words, is_const
from igzappend import Level, top_list
from lines import Lines

if len(sys.argv) < 3:
    raise SystemExit('usage: build_romhack_policy.py BASE_DIR OUT_DIR')
B, O = sys.argv[1:3]
G = json.load(open(f'{O}/global_index.json'))
GR = {k: glob_key(v) for k, v in G.items() if isinstance(v, int)}
Lines.globals_from(f'{B}/global.level.bld', f'{O}/global_index.json')


def script_by_end(e, suffix):
    u = e.u
    hits = [a for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/' + suffix)]
    if len(hits) != 1: raise SystemExit(f'{suffix}: {len(hits)} scripts')
    return e.script(u.name(hits[0]))


def var(e, sc, name):
    u = e.u
    hits = [v for v in sc.vars.values() if u.tstr[u.word(v + 0x2c)] == name]
    if len(hits) != 1: raise SystemExit(f'variable {name}: {len(hits)}')
    return hits[0]


def ext_key_of(e, op, want_global=None):
    u = e.u
    ws = ext_words(e, op)
    if not ws: raise SystemExit('op has no external key: ' + u.obj_class(op))
    keys = [u.ext_keys[i] for i in ws]
    if want_global:
        k = GR.get(want_global)
        if k not in keys: raise SystemExit(f'op does not reference {want_global}: {[hex(x) for x in keys]}')
        return k
    return keys[0]


def already_has(e, sc, key):
    u = e.u
    for o in sc.ops:
        if any(u.ext_keys[i] == key for i in ext_words(e, o)): return True
    return False


def already_has_obj(e, sc, obj):
    for o in sc.ops:
        if obj in e.reach(o): return True
    return False


def patch_dutyfree():
    p = f'{O}/DutyFree.level.bld'
    e = Edit(p); u = e.u
    sc = script_by_end(e, 'DutyFree_master.ai')
    CI = var(e, sc, 'Current Item Cost')
    PUR = var(e, sc, 'Current Item Purchased?')
    # price tier ops: after each cost set-reference, rebind Current Item Cost to the shared global tier.
    tier_keys = {n: GR['RH_Price_%d' % n] for n in (5, 10, 25, 50)}
    changed = False
    if not any(already_has(e, sc, k) for k in tier_keys.values()):
        tmpl = next(o for o in sc.ops if u.obj_class(o) == 'OpSetReference' and PUR in e.reach(o) and ext_words(e, o))
        old_key = ext_key_of(e, tmpl)
        refs = []
        for pc, o in enumerate(sc.ops):
            if u.obj_class(o) != 'OpSetReference' or CI not in e.reach(o): continue
            vi = next((x for x in e.reach(o) if u.obj_class(x) == 'ValueInfo' and (u.name(x) or '').startswith('cost_')), None)
            if vi is None: continue
            price = u.word(vi + 0x24); cname = u.name(vi)
            if cname == 'cost_Give_Coins':
                if price != 100: raise SystemExit(f'{cname}: unexpected Give Coins price {price}')
                continue
            if price not in tier_keys: raise SystemExit(f'{cname}: no shared tier for price {price}')
            refs.append((pc, price))
        if len(refs) < 35: raise SystemExit(f'DutyFree price sites: {len(refs)}')
        for pc, price in sorted(refs, reverse=True):
            e.insert(sc, pc + 1, [e.op(tmpl, {PUR: CI}, ext={old_key: tier_keys[price]})])
        print('romhack-policy: DutyFree price sites ->', len(refs), 'tiers'); changed = True
    # Total Money += extra collected coin value
    extra_key = GR['RH_Extra_CoinValue_Collected']
    if not already_has(e, sc, extra_key):
        tm = e.one('ValueInfo', 'Total Money')
        cands = [pc for pc, o in enumerate(sc.ops) if u.obj_class(o) == 'OpSetValue'
                 and tm in e.reach(u.ptr(o + 0x24)) and len(ext_words(e, o)) >= 1]
        if not cands: raise SystemExit('DutyFree Total Money chain not found')
        pc = cands[-1]; op = sc.ops[pc]; old_key = ext_key_of(e, op)
        e.insert(sc, pc + 1, [e.op(op, ext={old_key: extra_key})])
        print('romhack-policy: DutyFree Total Money adds extra coin value'); changed = True
    if changed: e.save(p)


def add_chain(e, sc, at, cond_tmpl, add_tmpl, add_old_key, flow_tmpl, plan):
    """Insert a compare-and-add chain before `at`.

    plan = [(cond_repl, cond_ext, [(src_var, dst_var, new_global_key), ...]), ...]
    A matching condition executes its additions and jumps past the chain; a failing one
    tries the next group, and none falls through to the original op.
    """
    ops = []; flows = []
    for cond_repl, cond_ext, adds in plan:
        cond = e.op(cond_tmpl, cond_repl, ext=cond_ext, br=None)
        ops.append(cond)
        block_start = len(ops)
        for src_var, dst_var, key in adds:
            ops.append(e.op(add_tmpl, {src_var: dst_var}, ext={add_old_key: key}))
        fl = e.op(flow_tmpl, br=None); ops.append(fl); flows.append(len(ops) - 1)
        cond.br = ('rel', 1 + (len(ops) - block_start))
    end = len(ops)
    for i in flows: ops[i].br = ('rel', end - i)
    e.insert(sc, at, ops)
    return len(ops)


def add_chain_direct(e, sc, at, cond_tmpl, add_tmpl, old_global, flow_tmpl, plan):
    """Same chain for global.level.bld, where globals are ordinary top-level ValueInfo objects."""
    ops = []; flows = []
    for cond_repl, adds in plan:
        cond = e.op(cond_tmpl, cond_repl, br=None)
        ops.append(cond)
        block_start = len(ops)
        for src_var, dst_var, g in adds:
            ops.append(e.op(add_tmpl, {src_var: dst_var, old_global: g}))
        fl = e.op(flow_tmpl, br=None); ops.append(fl); flows.append(len(ops) - 1)
        cond.br = ('rel', 1 + (len(ops) - block_start))
    end = len(ops)
    for i in flows: ops[i].br = ('rel', end - i)
    e.insert(sc, at, ops)
    return len(ops)


def patch_global():
    # global script patch first (PauseController in global.level.bld)
    p = f'{O}/global.level.bld'
    e = Edit(p); u = e.u
    sc = script_by_end(e, 'PauseController.ai'); cls = [u.obj_class(o) for o in sc.ops]
    V = lambda n: var(e, sc, n)
    cur, cmax, mcur, mmax = (V(n) for n in ('goal menu coins cur', 'goal menu coins max', 'goal menu monkeys cur', 'goal menu monkeys max'))
    marker = e.one('ValueInfo', 'RH_Extra_Monkeys_Collected')
    if not already_has_obj(e, sc, marker):
        # condition template: IF selected item text == String:levelName_BraveNewWild
        cond_pc = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpCheckReference' and e.one('StringInfo', 'levelName_BraveNewWild') in e.reach(o))
        cond_src = sc.ops[cond_pc]
        old_str = e.one('StringInfo', 'levelName_BraveNewWild')
        # join: after the BraveNewWild max assignment, its GOTO target
        maxpc = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and e.one('ValueInfo', '03_BraveNewWild_MonkeyCount') in e.reach(o))
        flow_pc = next(pc for pc in range(maxpc + 1, len(sc.ops)) if cls[pc] == 'OpFlow')
        join = sc.br(flow_pc)
        # add template: coin cur = coin cur + [global coin value] (old-style direct ValueInfo in global.bld)
        add_pc = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and cur in e.reach(o)
                      and any(u.word(x + 0xc) == 0 for x in e.reach(o) if u.obj_class(x) == 'ValueRHSVariant')
                      and any(u.obj_class(x) == 'ValueInfo' for x in e.reach(o)))
        add_src = sc.ops[add_pc]
        add_old = next(x for x in e.reach(add_src) if u.obj_class(x) == 'ValueInfo')
        flow_tmpl = next(sc.ops[pc] for pc in range(join, len(sc.ops)) if cls[pc] == 'OpFlow')
        groups = [
            ('levelName_BraveNewWild', 'BraveNewWild'), ('levelName_DamBusters', 'DamBusters'),
            ('levelName_FixThePlane', 'FixThePlane'), ('levelName_IslandFever', 'IslandFever'),
            ('levelName_JeepChase', 'JeepChase'), ('levelName_MortsAdventure', 'MortsAdventures'),
            ('levelName_PenguinSafari', 'PenguinSafari'), ('levelName_PrepareToLaunch', 'PrepareToLaunch'),
            ('levelName_RitesOfPassage', 'RitesOfPassage'), ('levelName_VolcanoRave', 'VolcanoRave'),
            ('levelName_WaterCaves', 'WaterCaves'), ('levelName_Waterhole', 'Waterhole'),
            ('levelName_WooingGloria', 'WooingGloria')]
        plan = []
        for sname, g in groups:
            s = e.one('StringInfo', sname)
            plan.append(({old_str: s}, [
                (cur, cur, e.one('ValueInfo', 'RH_%s_CoinValue_Collected' % g)),
                (cur, cmax, e.one('ValueInfo', 'RH_%s_CoinValue_Total' % g)),
                (cur, mcur, e.one('ValueInfo', 'RH_%s_Monkeys_Collected' % g)),
                (cur, mmax, e.one('ValueInfo', 'RH_%s_Monkeys_Total' % g)),
            ]))
        st = e.one('StringInfo', 'Paused_Opt_Goals_TotalProgress')
        plan.append(({old_str: st}, [
            (cur, cur, e.one('ValueInfo', 'RH_Extra_CoinValue_Collected')),
            (cur, cmax, e.one('ValueInfo', 'RH_Extra_CoinValue_Total')),
            (cur, mcur, e.one('ValueInfo', 'RH_Extra_Monkeys_Collected')),
            (cur, mmax, e.one('ValueInfo', 'RH_Extra_Monkeys_Total')),
        ]))
        add_chain_direct(e, sc, join, cond_src, add_src, add_old, flow_tmpl, plan)
        print('romhack-policy: Pause Progress rows ->', len(plan))
        e.save(p)


def patch_map():
    p = f'{O}/map.level.bld'
    if not os.path.exists(p): return
    e = Edit(p); u = e.u
    sc = script_by_end(e, 'map_master.ai'); cls = [u.obj_class(o) for o in sc.ops]
    marker = GR['RH_BraveNewWild_Monkeys_Collected']
    if already_has(e, sc, marker):
        print('romhack-policy: map already patched'); return
    def V(n):
        return var(e, sc, n)
    cur, mmax = V('goal menu monkeys cur'), V('goal menu monkeys max')
    # global top name -> global key for levelName strings
    gl = Level(f'{O}/global.level.bld')
    gtops = [u2 for u2 in top_list(gl)]
    gnames = {gl.name(a): i for i, a in enumerate(gtops) if a in gl.objects and gl.name(a)}
    # condition template: CheckReference goal menu remembered selection == G:levelName_BraveNewWild
    old_key = GR.get('levelName_BraveNewWild')
    if old_key is None:
        old_key = glob_key(gnames['levelName_BraveNewWild'])
    cond_pc = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpCheckReference' and old_key in [u.ext_keys[i] for i in ext_words(e, o)])
    cond_src = sc.ops[cond_pc]
    # join after BraveNewWild max SetValue + GOTO
    bw_count_key = glob_key(gnames['03_BraveNewWild_MonkeyCount'])
    maxpc = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue'
                 and bw_count_key in [u.ext_keys[i] for i in ext_words(e, o)])
    flow_pc = next(pc for pc in range(maxpc + 1, len(sc.ops)) if cls[pc] == 'OpFlow')
    join = sc.br(flow_pc)
    # add template: mmax = mmax + [G:16_MartyRace_MonkeyCount]
    add_pc = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and mmax in e.reach(o)
                  and any(u.word(x + 0xc) == 0 for x in e.reach(o) if u.obj_class(x) == 'ValueRHSVariant') and ext_words(e, o))
    add_src = sc.ops[add_pc]; add_old = ext_key_of(e, add_src)
    flow_tmpl = next(sc.ops[pc] for pc in range(join, len(sc.ops)) if cls[pc] == 'OpFlow')
    groups = ['BraveNewWild', 'Waterhole', 'RitesOfPassage', 'JeepChase', 'WooingGloria', 'WaterCaves', 'VolcanoRave']
    plan = []
    for g in groups:
        k = GR.get('levelName_' + g) or glob_key(gnames['levelName_' + g])
        plan.append((None, {old_key: k}, [
            (mmax, cur, GR['RH_%s_Monkeys_Collected' % g]),
            (mmax, mmax, GR['RH_%s_Monkeys_Total' % g]),
        ]))
    add_chain(e, sc, join, cond_src, add_src, add_old, flow_tmpl, plan)
    e.save(p)
    print('romhack-policy: map monkey rows ->', len(plan))


def has_script(e, suffix):
    return any((e.u.name(a) or '').endswith('/' + suffix) for a in e.u.find('ScriptInfo'))


def patch_playerui(e, sc):
    """Current-level coin HUD: count extra collected coin value in the same update path and trigger."""
    u = e.u
    V = {u.tstr[u.word(v + 0x2c)]: v for v in sc.vars.values()}
    mem, gained, mathv = (V['money remembered'], V['money gained'], V['math scratch'])
    LK = Lines.known['Level_CoinCount']
    conds = []
    for pc, o in enumerate(sc.ops):
        if u.obj_class(o) != 'OpCheckValue': continue
        if mem not in e.reach(o): continue
        if LK not in [u.ext_keys[i] for i in ext_words(e, o)]: continue
        if sc.br(pc) != 0xFFFFFFFF and sc.br(pc) > pc: conds.append(pc)
    if not conds: raise SystemExit('PlayerUI money condition not found')
    c = max(conds); target = sc.br(c)
    init = None
    for pc in range(0, c):
        o = sc.ops[pc]
        if u.obj_class(o) != 'OpSetValue' or mem not in e.reach(u.ptr(o + 0x24)): continue
        if LK in [u.ext_keys[i] for i in ext_words(e, o)]: init = pc
    if init is None: raise SystemExit('PlayerUI money init not found')
    pop = gain = rem = if_gained = None
    for pc in range(c + 1, min(target + 1, len(sc.ops))):
        o = sc.ops[pc]
        if u.obj_class(o) != 'OpSetValue': continue
        if mem in e.reach(u.ptr(o + 0x24)):
            if LK in [u.ext_keys[i] for i in ext_words(e, o)]: rem = pc
            elif mathv in e.reach(o) and pop is None: pop = pc
        if gained in e.reach(u.ptr(o + 0x24)) and LK in [u.ext_keys[i] for i in ext_words(e, o)]: gain = pc
    for pc in range((rem or c) + 1, min(target + 1, len(sc.ops))):
        o = sc.ops[pc]
        if u.obj_class(o) == 'OpCheckValue' and gained in e.reach(o) and sc.br(pc) != 0xFFFFFFFF:
            if_gained = pc; break
    assert pop is not None and gain is not None and rem is not None and if_gained is not None, (pop, gain, rem, if_gained)
    L = Lines(e, sc); flow = next(o for o in sc.ops if u.obj_class(o) == 'OpFlow')
    def skip(pc): return e.op(flow, br=('pc', pc))
    def mk(text): return L.make(text)[0]
    e.insert(sc, init, [mk('[$money remembered] = ([G:Level_CoinCount] + [G:RH_Level_Extra_CoinValue])'), skip(init + 1)])
    e.insert(sc, c, [mk('[$math scratch] = ([G:Level_CoinCount] + [G:RH_Level_Extra_CoinValue])'),
                     mk(f'IF [$money remembered] != [$math scratch] else @{target}'), skip(c + 1)])
    e.insert(sc, gain, [mk('[$math scratch] = ([G:Level_CoinCount] + [G:RH_Level_Extra_CoinValue])'),
                        mk('[$money gained] = ([$math scratch] - [$money remembered])'),
                        mk('[$money remembered] = [$math scratch]'), skip(gain + 2)])
    e.insert(sc, pop, [mk('[$math scratch] = ([$math scratch] + [G:RH_Level_Extra_CoinValue])')])
    e.insert(sc, if_gained, [mk('[$math scratch] = ([$math scratch] + [G:RH_Level_Extra_CoinValue])')])


def patch_monkey_hud(e, sc, direct):
    """Keep the collected-monkey number at the total including extra collected monkeys."""
    u = e.u
    here = u.find('SpriteInfo', 'Monkeys Collected (Number)')
    if not here: return 0
    sprite = here[0]
    pietro = e.one('ValueInfo', 'Monkey_Pietro') if direct else GR['Pietro']
    use = []
    for pc, o in enumerate(sc.ops):
        if u.obj_class(o) != 'OpSetValue': continue
        if sprite not in e.reach(u.ptr(o + 0x24)): continue
        if direct:
            if pietro in e.reach(o) or any(u.obj_class(x) == 'OpFindSubSet' for x in e.reach(o)):
                use.append(pc)
        else:
            ws = [u.ext_keys[i] for i in ext_words(e, o)]
            if pietro in ws or any(u.obj_class(x) == 'OpFindSubSet' for x in e.reach(o)): use.append(pc)
    # insert only after the last assignment of each consecutive run (the +Pietro line where present)
    last = [pc for pc in use if pc + 1 not in use]
    if not last: return 0
    gl = 'Value:RH_Extra_Monkeys_Collected' if direct else 'G:RH_Extra_Monkeys_Collected'
    L = Lines(e, sc)
    for pc in sorted(last, reverse=True):
        e.insert(sc, pc + 1, [L.make(f'[Sprite:Monkeys Collected (Number) SpriteInfo.numeric value] = ([Sprite:Monkeys Collected (Number) SpriteInfo.numeric value] + [{gl}])')[0]])
    return len(last)


def patch_hud_files():
    changed = []
    for p in sorted(glob.glob(f'{O}/*.level.bld')):
        name = os.path.basename(p)
        if name in ('global.level.bld', 'title.level.bld', 'DutyFree.level.bld', 'map.level.bld'): continue
        e = Edit(p); u = e.u
        changed_file = False
        if has_script(e, 'PlayerUIController.ai'):
            sc = script_by_end(e, 'PlayerUIController.ai')
            if not already_has(e, sc, GR['RH_Level_Extra_CoinValue']):
                patch_playerui(e, sc); changed_file = True
        for a in list(u.find('ScriptInfo')):
            nm = u.name(a) or ''
            if not (nm.endswith('/MonkeyPickup.ai') or nm.endswith('/Monkey_Reward.ai')): continue
            sc = e.script(nm)
            if already_has(e, sc, GR['RH_Extra_Monkeys_Collected']): continue
            if patch_monkey_hud(e, sc, False): changed_file = True
        if changed_file:
            e.save(p); changed.append(name)
    return changed


def patch_global_monkey_hud():
    p = f'{O}/global.level.bld'
    e = Edit(p); u = e.u
    marker = e.one('ValueInfo', 'RH_Extra_Monkeys_Collected')
    changed = False
    for a in list(u.find('ScriptInfo')):
        sc = e.script(u.name(a))
        if already_has_obj(e, sc, marker): continue
        n = patch_monkey_hud(e, sc, True)
        if n:
            changed = True
            print('romhack-policy: global Monkey HUD patched in', u.name(a), n)
    if changed: e.save(p)


def ui_coin_template(e):
    ui = script_by_end(e, 'PlayerUIController.ai')
    u = e.u
    mr = var(e, ui, 'money remembered')
    for o in ui.ops:
        if u.obj_class(o) == 'OpCheckValue' and mr in e.reach(o) and ext_words(e, o):
            return o, u.ptr(o + 0x28), ext_key_of(e, o)
    raise SystemExit('PlayerUI coin check template not found')


def patch_gate_script(e, sc, gate_map, cached_vars, ct_info, label):
    u = e.u
    var_objs = []
    for n in cached_vars:
        try: var_objs.append(var(e, sc, n))
        except SystemExit: pass
    hits = []
    for pc, o in enumerate(sc.ops):
        if u.obj_class(o) != 'OpCheckValue': continue
        r = u.ptr(o + 0x30)
        val = next((v for v in sorted(gate_map) if is_const(e, r, v)), None)
        if val is None: continue
        left = u.ptr(o + 0x28)
        if left not in u.objects: continue
        reach = e.reach(left)
        direct = any(u.obj_class(x) == 'OpFindSubSet' for x in reach)
        cached = any(x in var_objs for x in reach)
        if not (direct or cached): continue
        hits.append((pc, val, gate_map[val], u.word(o + 0x2c)))
    if not hits: return 0, 0
    marked = {name for _, _, name, _ in hits if already_has(e, sc, GR[name])}
    todo = [(pc, val, name, rel) for pc, val, name, rel in hits if name not in marked]
    ct, ct_left, ct_old = ct_info
    flow = next(o for o in sc.ops if u.obj_class(o) == 'OpFlow')
    for pc, val, name, rel in sorted(todo, reverse=True):
        o = sc.ops[pc]; left = u.ptr(o + 0x28); target = sc.br(pc)
        if target == 0xFFFFFFFF: raise SystemExit(f'{label}: gate check has no false branch at {pc}')
        new_op = e.op(ct, {ct_left: left}, ext={ct_old: GR[name]}, br=('pc', target))
        e.words.append(((new_op.ref, 0x2c), rel))
        skip = e.op(flow, br=('pc', pc + 1))
        e.insert(sc, pc, [new_op, skip])
    return len(hits), len(todo)


def patch_waterhole_checks(e):
    u = e.u
    sc = script_by_end(e, 'Airplane_Repair_Gate_Keeper.ai')
    ct_info = ui_coin_template(e)
    seen, done = patch_gate_script(e, sc, {10: 'RH_Gate_Waterhole_10'}, ['How mana Monkeys collected'], ct_info, 'Airplane_Repair_Gate_Keeper.ai')
    if seen != 2: raise SystemExit(f'Waterhole repair gate checks: expected 2, saw {seen}')
    print('romhack-policy: Waterhole repair checks ->', seen, '(patched', done, ')')


def patch_fixtheplane_checks(e):
    u = e.u
    ct_info = ui_coin_template(e)
    jobs = [
        ('A_Start_Level.ai', {}, 6),
        ('Activator_Crushing_Ball.ai', {}, 3),
        ('Gate.ai', {}, 2),
        ('Monkey_Barrier.ai', ['MonkeyCount'], 3),
    ]
    gates = {20: 'RH_Gate_FixThePlane_20', 30: 'RH_Gate_FixThePlane_30', 40: 'RH_Gate_FixThePlane_40',
             60: 'RH_Gate_FixThePlane_60', 100: 'RH_Gate_FixThePlane_100'}
    total_seen = total_done = 0
    for suffix, cached, expected in jobs:
        sc = script_by_end(e, suffix)
        seen, done = patch_gate_script(e, sc, gates, cached, ct_info, suffix)
        if seen != expected: raise SystemExit(f'{suffix}: expected {expected} monkey-count checks, saw {seen}')
        total_seen += seen; total_done += done
    print('romhack-policy: FixThePlane monkey checks ->', total_seen, '(patched', total_done, ')')


NUMERIC_GLOBAL_STRINGS = [
    'GL_FtP_Goal(4)_Collect 10 Monkeys', 'GL_FtP_Goal(5)_Collect 20 Monkeys', 'GL_FtP_Goal(6)_Collect 40 Monkeys',
    'GL_FtP_Goal(7)_Collect 60 Monkeys', 'GL_FtP_Goal(8)_Collect 100 Monkeys']
NUMERIC_LOCAL_STRINGS = ['Collect20Monkeys', 'Collect40Monkeys', 'Collect60Monkeys', 'Goal_Monkeys']


def patch_scaled_texts(e, gate_var, base_val):
    """When gate thresholds are scaled, replace numeric monkey-goal strings by the localized generic
    'Collect Monkeys' text so a shown number never contradicts the effective requirement."""
    u = e.u
    generic = Lines.known.get('DEBUG_SGEd_CollectMonkeys')
    if generic is None: raise SystemExit('generic Collect Monkeys string missing from global')
    global_hashes = {Lines.known[n] for n in NUMERIC_GLOBAL_STRINGS if n in Lines.known}
    local_objs = set()
    for n in NUMERIC_LOCAL_STRINGS: local_objs.update(u.find('StringInfo', n))
    total = 0
    seen_names = set()
    for a in list(u.find('ScriptInfo')):
        nm = u.name(a)
        if nm in seen_names: continue
        seen_names.add(nm)
        try: sc = e.script(nm)
        except ValueError: continue          # two ScriptInfos with the same name: not one of ours
        if already_has(e, sc, generic): continue
        hits = []
        for pc, o in enumerate(sc.ops):
            if u.obj_class(o) != 'OpSetReference': continue
            if local_objs and any(x in local_objs for x in e.reach(o)): hits.append(pc); continue
            ws = [u.ext_keys[i] for i in ext_words(e, o)]
            if any(k in global_hashes for k in ws): hits.append(pc)
        if not hits: continue
        L = Lines(e, sc)
        flow = next(o for o in sc.ops if u.obj_class(o) == 'OpFlow')
        for pc in sorted(hits, reverse=True):
            orig = sc.ops[pc]; rptr = u.ptr(orig + 0x28)
            gs = L.stack('[G:DEBUG_SGEd_CollectMonkeys]', 'ScriptGroupStack')
            setref = e.op(orig, {rptr: gs})
            cond, _ = L.line(f'IF [G:{gate_var}] != {base_val} else @0')
            cond.br = ('rel', 3)
            skip = e.op(flow, br=('rel', 2))
            e.insert(sc, pc, [cond, setref, skip])
            total += 1
    if total:
        print('romhack-policy: scaled-text guards ->', total, 'in', os.path.basename(e.app.u.path) if hasattr(e.app.u, 'path') else '')
    return total


def patch_scaled_ref_checks(e, sc, gate_var, base_val, param_name):
    """Make equality checks against a monkey-goal local string accept the generic display string
    when gate scaling is active.  The original local check stays the inactive path."""
    u = e.u
    generic = Lines.known['DEBUG_SGEd_CollectMonkeys']
    targets = set(u.find('StringInfo', param_name))
    if not targets: return 0
    L = Lines(e, sc)
    flow = next(o for o in sc.ops if u.obj_class(o) == 'OpFlow')
    hits = []
    for pc, o in enumerate(sc.ops):
        if u.obj_class(o) != 'OpCheckReference': continue
        if not (targets & e.reach(o)): continue
        hits.append(pc)
    done = 0
    for pc in sorted(hits, reverse=True):
        orig = sc.ops[pc]
        # if already patched, this site contains an OpCheckReference on the generic global string
        if any(any(u.ext_keys[i] == generic for i in ext_words(e, x)) for x in sc.ops if u.obj_class(x) == 'OpCheckReference'):
            break
        target = sc.br(pc)
        if target == 0xFFFFFFFF: raise SystemExit(f'scaled-ref: check at {pc} has no false branch')
        gs = L.stack('[G:DEBUG_SGEd_CollectMonkeys]', 'ScriptGroupStack')
        cond, _ = L.line(f'IF [G:{gate_var}] != {base_val} else @0')
        cond.br = ('rel', 3)
        gen = e.op(orig, {u.ptr(orig + 0x30): gs}, br=('pc', target))
        skip = e.op(flow, br=('rel', 2))
        e.insert(sc, pc, [cond, gen, skip])
        done += 1
    if done:
        print('romhack-policy: scaled-text comparison guards ->', done)
    return done


if __name__ == '__main__':
    patch_dutyfree()
    patch_global()
    patch_global_monkey_hud()
    patch_map()
    p = f'{O}/FixThePlane.level.bld'
    if os.path.exists(p):
        e = Edit(p); u = e.u
        before = len(e.ins) + len(e.words)
        patch_fixtheplane_checks(e)
        nt = patch_scaled_texts(e, 'RH_Gate_FixThePlane_60', 60)
        # save whenever gate or text changes were queued
        if e.ins or e.words: e.save(p)
    p = f'{O}/Waterhole.level.bld'
    if os.path.exists(p):
        e = Edit(p); u = e.u
        patch_waterhole_checks(e)
        nt = patch_scaled_texts(e, 'RH_Gate_Waterhole_10', 10)
        sc = script_by_end(e, 'Airplane_Repair_Gate_Keeper.ai')
        patch_scaled_ref_checks(e, sc, 'RH_Gate_Waterhole_10', 10, 'Goal_Monkeys')
        if e.ins or e.words: e.save(p)
    changed = patch_hud_files()
    if changed:
        print('romhack-policy: HUD scripts patched in', len(changed), 'level file(s)')
