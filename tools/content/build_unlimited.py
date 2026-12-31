"""build_unlimited.py BASE_DIR OUT_DIR LEVEL...: the cheat Unlimited Mangoes (Cheat_UnlimitedMangoes): Alex's mango throws cost none and work at 0.

Native logic cannot see a throw reliably: the script changes Alex_MangoCount and reads it in the same step, so a thread could neither allow a throw at 0 nor keep
the count (and a saved game or an achievement) exactly as it was. Instead the three lines of Player_Alex.ai that care are put behind the cheat variable:
    where the count is tested for 0 (normal and Fast Mangoes): off -> the game's own test; on -> straight to the throw
    where the count is decreased on release: off -> the game's own line; on -> skipped
Dodgeball's own writes to the count (take all, give them back) and the pickups (+5) are not touched.

Audit of every level with a playable Player_Alex.ai: only Waterhole, BraveNewWild and RitesOfPassage contain
the mango system at all (local ValueInfo Alex_MangoCount, Mango_Throw/Mango_Pickup assets and mango HUD).  The
other Alex levels (IslandFever, Prepare2Launch, Prepare2Launch_Plane, FixThePlane, Dam_Busters) have the shared
4083-op script but every mango reference is the unresolved key 0x7f087a3 (AbstractScriptGroup.undefined) and the
level has no mango count, throw, pickup or HUD objects; there is no throw to make free.  IslandFever is the
butterfly-net level and its script has no usable mango subsystem either, so the net exception is vacuous there."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, is_const
from igzappend import Level, top_list
B, O = sys.argv[1:3]
IX = json.load(open(f'{O}/global_index.json')); CHEAT = glob_key(IX['Unlimited_Mangoes'])
bg = Level(f'{B}/global.level.bld'); T = [bg.name(a) for a in top_list(bg)]
FAST = glob_key(T.index('DF_Alex_Fast_Mango'))


def keys(e, op):
    u = e.u; out = set()
    for x in e.reach(op):
        li = u.list_info(x)
        if li and li[2] == 4:
            for i in range(li[1]):
                w = u.word(li[0] + 4 * i)
                if w >> 31: out.add(u.ext_keys[w & 0x7fffffff])
    return out


for lv in sys.argv[3:]:
    p = f'{O}/{lv}.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/{lv}.level.bld'); u = e.u
    if CHEAT in u.ext_keys: print(lv, 'Unlimited Mangoes done already'); continue
    sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/Player_Alex.ai')))
    mc = e.one('ValueInfo', 'Alex_MangoCount'); cls = [u.obj_class(o) for o in sc.ops]
    checks = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpCheckValue' and mc in e.reach(o) and u.word(o + 0x2c) == 0
              and any(is_const(e, x, 0) for x in e.reach(o) if u.obj_class(x) == 'ValueRHSVariant')]
    decs = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpDecValue' and mc in e.reach(o)]
    assert len(checks) == 2 and len(decs) == 1 and checks[0] < checks[1] < decs[0], (lv, checks, decs)
    fast = [pc for pc, o in enumerate(sc.ops) if cls[pc] == 'OpCheckValue' and FAST in keys(e, o) and pc < checks[0]]
    assert len(fast) == 1 and 0 < checks[0] - fast[0] <= 4, (lv, fast, checks)      # the Fast Mangoes test in front of the first count test
    fc = sc.ops[fast[0]]; assert u.word(fc + 0x2c) == 4 and any(is_const(e, x, 1) for x in e.reach(fc) if u.obj_class(x) == 'ValueRHSVariant'), lv
    def off_test(br):      # IF Cheat_UnlimitedMangoes <= 1 else br
        o = e.op(fc, ext={FAST: CHEAT}, br=br); e.words.append(((o.ref, 0x2c), 0)); return o
    for pc in checks:      # on: straight to the game's own "else" target; off: its own count test again
        e.insert(sc, pc, [off_test(('pc', sc.br(pc)))])
    e.insert(sc, decs[0], [off_test(('pc', decs[0] + 1))])      # on: over the DecValue; off: the DecValue as before
    e.save(p); print('Unlimited Mangoes:', lv, 'checks', checks, 'dec', decs[0], 'fast', fast[0])
