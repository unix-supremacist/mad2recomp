"""build_romhack.py OUT_DIR LEVEL...: one-time script patch for the romhack extra collectibles.

Extra monkeys and coins are cloned from the level's own collectible actors by the native
runtime and carry AbstractPlacement.ID >= 1000000.  The patched scripts keep their normal
presentation, magnet and removal but do not touch the vanilla save arrays/counters for
those IDs.  The host owns their stable IDs, counters and save sidecar (native_romhack.h).

Patches are installed once per rebuild; the marker is the 1000000 literal in the script.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, is_const

RH_BASE = 1000000
SELF_KEY = 0xcfe3d984
ID_KEY = 0x4f9fbcc6
REL_GE = 2


def script_has_marker(e, sc):
    for op in sc.ops:
        for x in e.reach(op):
            if e.u.obj_class(x) == 'RHSValueStack' and e.u.word(x + 8) == 0 and e.u.word(x + 0x20) == RH_BASE:
                return True
    return False


def stack_has_var(u, stack, var):
    if stack not in u.objects:
        return False
    seen = set()
    def walk(a, d=0):
        if a == var:
            return True
        if d > 6 or a in seen or a not in u.objects:
            return False
        seen.add(a)
        for off in range(4, u.osize(a), 4):
            p = u.ptr(a + off)
            if p in u.objects and walk(p, d + 1):
                return True
        li = u.list_info(a)
        if li and li[2] == 4:
            for i in range(li[1]):
                w = u.word(li[0] + 4 * i)
                if not (w >> 31):
                    p = u.ptr(li[0] + 4 * i)
                    if p in u.objects and walk(p, d + 1):
                        return True
        return False
    return walk(stack)


def const_stack_kind(u, rv):
    """literal RHSValueStack behind a constant ValueRHSVariant, or None"""
    if rv not in u.objects or u.obj_class(rv) != 'ValueRHSVariant':
        return None
    lit = u.ptr(rv + 8)
    if lit in u.objects and u.obj_class(lit) == 'RHSValueStack' and u.word(lit + 8) == 0 and not u.ptr(rv + 0x10) and u.word(rv + 0xc) == 0xffffffff:
        return lit
    return None


def make_check(e, sc, src_pc, left_stack, value, rel, br):
    u = e.u
    o_src = sc.ops[src_pc]
    assert u.obj_class(o_src) == 'OpCheckValue'
    l = u.ptr(o_src + 0x28); r = u.ptr(o_src + 0x30)
    cst = const_stack_kind(u, r)
    assert cst is not None and cst != l, (src_pc, u.describe(o_src))
    lit = e.clone(cst); e.poke((lit, 0x20), value & 0xffffffff)
    rv = e.clone(r, repl={cst: lit})
    o = e.op(o_src, repl={l: left_stack, r: rv}, br=br)
    e.words.append(((o.ref, 0x2c), rel))
    return o


def find_self_id_stack(e):
    u = e.u
    for a in u.find('ValueStack'):
        li = u.list_info(a)
        if not li or li[2] != 4 or li[1] != 2:
            continue
        ks = []
        ok = True
        for i in range(2):
            w = u.word(li[0] + 4 * i)
            if not (w >> 31):
                ok = False; break
            ks.append(u.ext_keys[w & 0xffffff])
        if ok and set(ks) == {SELF_KEY, ID_KEY}:
            return a
    raise SystemExit('romhack: no [SELF AbstractPlacement.ID] stack')


def find_sub_template(e, id_rhs_stack):
    u = e.u
    for a in u.find('ValueRHSVariant'):
        if u.word(a + 0xc) != 1:      # subtraction
            continue
        l, r = u.ptr(a + 8), u.ptr(a + 0x10)
        if l in u.objects and u.obj_class(l) == 'RHSValueStack' and r == id_rhs_stack:
            return a, l, r
    raise SystemExit('romhack: no subtraction expression using the ID stack')


def find_int_literal(u):
    for x in u.find('RHSValueStack'):
        if u.word(x + 8) == 0 and u.word(x + 0x20) in (1, 2, 5, 10, 99, 100):
            return x
    raise SystemExit('romhack: no integer literal stack')


def make_sub_expr(e, id_rhs_stack, value):
    u = e.u
    sub, l, r = find_sub_template(e, id_rhs_stack)
    lit_src = find_int_literal(u)
    lit = e.clone(lit_src); e.poke((lit, 0x20), value & 0xffffffff)
    return e.clone(sub, repl={l: id_rhs_stack, r: lit})


def flow_op(sc, target):
    for o in sc.ops:
        if sc.ed.u.obj_class(o) == 'OpFlow':
            return sc.ed.op(o, br=('pc', target))
    raise SystemExit('romhack: no OpFlow to copy')


def patch_coin(e, sc, lv):
    u = e.u
    sc.ed = e
    cls = [u.obj_class(o) for o in sc.ops]
    V = {u.tstr[u.word(v + 0x2c)]: v for v in sc.vars.values()}
    if script_has_marker(e, sc):
        return False
    id_stack = find_self_id_stack(e)
    cond_src = None
    for pc, o in enumerate(sc.ops):
        if cls[pc] == 'OpCheckValue' and u.ptr(o + 0x28) == id_stack and is_const(e, u.ptr(o + 0x30), 1000):
            cond_src = pc; break
    if cond_src is None:
        raise SystemExit(f'{lv}: coin startup ID==1000 test not found')
    # 1) startup: extra IDs skip CurrentLevel_Coins bookkeeping/removal
    start = next(pc for pc in range(cond_src + 1, len(sc.ops)) if cls[pc] == 'OpFindSubSet')
    after_start = sc.br(start)
    assert after_start > start and after_start <= len(sc.ops), (lv, start, after_start)
    e.insert(sc, start, [make_check(e, sc, cond_src, id_stack, RH_BASE, REL_GE, ('rel', 2)), flow_op(sc, after_start)])
    # 2) coin value = ID - RH_BASE for extra IDs
    val_sets = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and stack_has_var(u, u.ptr(o + 0x24), V['coin value'])]
    set_one = next(pc for pc in val_sets if is_const(e, u.ptr(sc.ops[pc] + 0x28), 1))
    if_src = None
    for pc, o in enumerate(sc.ops):
        if cls[pc] == 'OpCheckValue' and u.ptr(o + 0x28) == id_stack and is_const(e, u.ptr(o + 0x30), 0) and sc.br(pc) > set_one:
            if_src = pc; break
    assert if_src is not None and if_src < set_one, (lv, 'coin value IF not found', set_one)
    set_self = max(val_sets)
    goto_after = next(pc for pc in range(if_src, set_self) if cls[pc] == 'OpFlow')
    val_after = sc.br(goto_after)
    id_rhs_variant = u.ptr(sc.ops[set_self] + 0x28)
    assert id_rhs_variant in u.objects and u.obj_class(id_rhs_variant) == 'ValueRHSVariant', (lv, set_self)
    id_rhs_stack = u.ptr(id_rhs_variant + 8)
    sub_expr = make_sub_expr(e, id_rhs_stack, RH_BASE)
    set_extra = e.op(sc.ops[set_self], repl={id_rhs_variant: sub_expr})
    e.insert(sc, if_src, [make_check(e, sc, cond_src, id_stack, RH_BASE, REL_GE, ('rel', 3)), set_extra, flow_op(sc, val_after)])
    # 3) pickup: skip vanilla count/list bookkeeping and mark ID=1000 for host detection
    collect_sets = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and stack_has_var(u, u.ptr(o + 0x24), V['collect']) and is_const(e, u.ptr(o + 0x28), 0)]
    reset_pc = max(collect_sets)
    if_pc = reset_pc + 1
    assert cls[if_pc] == 'OpCheckValue' and u.ptr(sc.ops[if_pc] + 0x28) == id_stack and is_const(e, u.ptr(sc.ops[if_pc] + 0x30), 0), (lv, if_pc)
    set_collect0 = e.op(sc.ops[reset_pc])
    set_id1000 = next(e.op(sc.ops[pc]) for pc in range(reset_pc, len(sc.ops))
                      if cls[pc] == 'OpSetValue' and u.ptr(sc.ops[pc] + 0x28) in u.objects
                      and u.ptr(sc.ops[pc] + 0x24) == id_stack and is_const(e, u.ptr(sc.ops[pc] + 0x28), 1000))
    after_coll = next(pc for pc in range(if_pc, len(sc.ops)) if cls[pc] == 'OpSetBehavior')
    e.insert(sc, if_pc, [make_check(e, sc, cond_src, id_stack, RH_BASE, REL_GE, ('rel', 4)), set_collect0, set_id1000, flow_op(sc, after_coll)])
    # 4) shutdown: if it runs with collect==1, extra IDs skip count/list bookkeeping too
    shut_checks = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpCheckValue' and stack_has_var(u, u.ptr(o + 0x28), V['collect']) and is_const(e, u.ptr(o + 0x30), 1)]
    assert shut_checks, (lv, 'collect==1 check not found')
    shut = min(shut_checks)
    shut_after = sc.br(shut)
    assert shut_after > shut and shut_after <= len(sc.ops), (lv, shut, shut_after)
    e.insert(sc, shut, [make_check(e, sc, cond_src, id_stack, RH_BASE, REL_GE, ('rel', 2)), flow_op(sc, shut_after)])
    return True


def patch_monkey(e, sc, lv):
    u = e.u
    sc.ed = e
    cls = [u.obj_class(o) for o in sc.ops]
    V = {u.tstr[u.word(v + 0x2c)]: v for v in sc.vars.values()}
    if script_has_marker(e, sc):
        return False
    # comparison/assignment templates from the script itself
    cond_src = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpCheckValue' and
                    stack_has_var(u, u.ptr(o + 0x28), V['collected']) and is_const(e, u.ptr(o + 0x30), 0))
    col_stack = u.ptr(sc.ops[cond_src] + 0x28)
    id_src = next(o for o in sc.ops if u.obj_class(o) == 'OpSetValue' and stack_has_var(u, u.ptr(o + 0x24), V['value ref']))
    zero_src = next(o for o in sc.ops if u.obj_class(o) == 'OpSetValue' and is_const(e, u.ptr(o + 0x28), 0))
    def check(br):
        return make_check(e, sc, cond_src, col_stack, RH_BASE, REL_GE, br)
    def set_col_id():
        return e.op(id_src, repl={u.ptr(id_src + 0x24): col_stack})
    def set_col_zero():
        return e.op(zero_src, repl={u.ptr(zero_src + 0x24): col_stack})
    # 1) startup: remember [SELF ID] in $collected to identify extra clones, skip the
    #    FindSubSet/activation removals for them, and always clear $collected again so
    #    ordinary monkeys and clones both enter the normal behavior with 0.
    mem_find = next(pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpFindSubSet')
    after_mem = sc.br(mem_find)
    after_startup = sc.br(after_mem)
    e.insert(sc, mem_find, [set_col_id(), check(('rel', 3)), set_col_zero(), flow_op(sc, after_startup), set_col_zero()])
    # 2) collection bookkeeping: extra clones skip MonkeyIDs / CurrentLevel_Monkeys /
    #    MonkeySets / achievement writes, but keep $monkey collected? = 1 and the
    #    normal presentation sequence.
    sets = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and
            stack_has_var(u, u.ptr(o + 0x24), V['monkey collected?']) and is_const(e, u.ptr(o + 0x28), 1)]
    assert len(sets) >= 2, (lv, sets)
    setcol = max(sets)
    after = next(pc for pc in range(setcol + 1, len(sc.ops))
                 if cls[pc] == 'OpSetValue' and stack_has_var(u, u.ptr(sc.ops[pc] + 0x24), V['My Bubbles']))
    book = next(pc for pc in range(setcol + 1, after) if cls[pc] == 'OpFindSubSet')
    e.insert(sc, book, [set_col_id(), check(('rel', 3)), set_col_zero(), flow_op(sc, after), set_col_zero()])
    # 3) HUD name: extra clones use a valid fixed index (stable names come later)
    name_sets = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetReference' and
                 stack_has_var(u, u.ptr(o + 0x24), V['monkey name string'])]
    assert len(name_sets) == 1, (lv, name_sets)
    npc = name_sets[0]
    name_id_variant = u.ptr(sc.ops[npc] + 0x2c)
    assert name_id_variant in u.objects and u.obj_class(name_id_variant) == 'ValueRHSVariant', (lv, npc)
    zero_variant = u.ptr(sc.ops[cond_src] + 0x30)
    set_name_extra = e.op(sc.ops[npc], repl={name_id_variant: zero_variant})
    e.insert(sc, npc, [set_col_id(), check(('rel', 4)), set_name_extra, set_col_zero(), flow_op(sc, npc + 1), set_col_zero()])
    return True

def patch_level(path, lv):
    e = Edit(path); u = e.u
    changed = []
    for fn, fnpatch in (('Generic_Coin.ai', patch_coin), ('MonkeyPickup.ai', patch_monkey)):
        hits = [a for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/' + fn)]
        for a in hits:
            sc = e.script(u.name(a))
            if fnpatch(e, sc, lv):
                changed.append(fn)
    if changed:
        e.save(path)
    print('romhack:', lv, 'patched' if changed else 'no collectible script', ','.join(changed))


if __name__ == '__main__':
    out = sys.argv[1]
    for lv in sys.argv[2:]:
        p = f'{out}/{lv}.level.bld'
        if os.path.exists(p):
            patch_level(p, lv)
