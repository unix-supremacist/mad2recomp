"""build_magnet.py BASE_DIR OUT_DIR LEVEL...: the counter of the 101st monkey (count_pietro) and the cheat Monkey Magnet (Cheat_MonkeyMagnet) in the script of the collectible monkeys, MonkeyPickup.ai.

A monkey is collected once the player is within 5 (feet) of it. With the cheat on, it comes from 50 away, like the coins with Coin Magnet. In every frame, in front of the check that collects it:
    IF Cheat_MonkeyMagnet >= 2 { IF not collected { IF distance to player <= 50 { IF distance > 5 {
        body off (the lines the script itself uses when a monkey is collected); move 1 * frame time towards the player, and (its height above the player) / -12 * frame time up } } } }
Several at once is fine: their scenes overlap (as wanted 2026-12-26). "Own distance = less", as in the coin magnet, does nothing here: a monkey's own distance is the one to its starting place."""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key
import frametime
B, O = sys.argv[1:3]
IX = json.load(open(f'{O}/global_index.json')); CHEAT, PIETRO = glob_key(IX['Monkey_Magnet']), glob_key(IX['Pietro'])
NUMBER, SHADOW = 0xd184d522, 0xfe5d3390      # what a counter shows, and another value of a sprite (only to copy a line from)
SELF, CAMERA, TARGET, NEAREST, ANGLES, FACING = 0xcfe3d984, 0x79021671, 0x69792ac0, 0x3702bcba, 0x14c6a591, 0x3d6e3e47      # camera.angles.facing
TO_PLAYER, HEIGHT, ALPHA = 0xaa1f8a9e, 0xd848bc6, 0x3f5177fd      # of the nearest player, as seen from the actor


SPRITE = 0x7f087a3      # 'Monkeys Collected (Number)' from outside its file
def count_pietro(e, sc):
    """The number on the screen counts the list MonkeyIDs, 100 monkeys. The 101st, Pietro, is not in it (build_global.py), so it stopped at 100: number = number + Monkey_Pietro behind both lines that set it."""
    u = e.u
    def keys(p):
        li = u.list_info(p) if p in u.objects else None
        return [u.ext_keys[u.word(li[0] + 4 * i) & 0xffffff] if u.word(li[0] + 4 * i) >> 31 else 0 for i in range(li[1])] if li and li[2] == 4 else []
    here = u.find('SpriteInfo', 'Monkeys Collected (Number)')      # the diving level in Rites of Passage has only the script, neither monkeys nor counter; the sprite is named by its key
    ours = lambda p: here[0] in e.reach(p) if here else keys(p)[0] == SPRITE
    sets = [n for n, o in enumerate(sc.ops) if u.obj_class(o) == 'OpSetValue' and keys(u.ptr(o + 0x24))[1:] == [NUMBER] and ours(u.ptr(o + 0x24))]
    assert len(sets) == 2, sets
    own = next(u.ptr(u.ptr(o + 0x28) + 8) for o in sc.ops if u.obj_class(o) == 'OpSetValue' and u.ptr(o + 0x28) in u.objects and keys(u.ptr(u.ptr(o + 0x28) + 8))[1:] == [SHADOW] and ours(u.ptr(u.ptr(o + 0x28) + 8)))
    plus = next(x for x in sorted(u.objects) if u.obj_class(x) == 'ValueRHSVariant' and u.word(x + 0xc) == 0 and u.ptr(x + 0x10) in u.objects)
    for n in sets:
        r = e.clone(plus); e.poke((r, 8), e.clone(own, ext={SHADOW: NUMBER})); e.poke((r, 0x10), frametime.scale(e, PIETRO)); o = e.op(sc.ops[n]); e.poke((o.ref, 0x28), r); e.insert(sc, n + 1, [o])
    return sets


for lv in sys.argv[3:]:
    src = f'{O}/{lv}.level.bld'; src = src if os.path.exists(src) else f'{B}/{lv}.level.bld'
    e = Edit(src); u = e.u
    if CHEAT in u.ext_keys: print(lv, 'monkey magnet done already'); continue
    sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/MonkeyPickup.ai')))
    counters = count_pietro(e, sc)
    if lv == 'VolcanoRave': e.save(f'{O}/{lv}.level.bld'); print('monkey counter:', lv, counters); continue      # (no magnet: the scenes would interrupt the song)
    V = frametime.variables(e, sc); cls = lambda n: u.obj_class(sc.ops[n])
    stack = lambda p: [u.word(u.list_info(p)[0] + 4 * i) for i in range(u.list_info(p)[1])]
    keys = lambda p: [u.ext_keys[w & 0xffffff] if w >> 31 else 0 for w in stack(p)]
    near = next(n for n in range(len(sc.ops) - 1) if cls(n) == 'OpCheckValue' and V['player near range'] in e.reach(sc.ops[n]) and V['player collision range'] in e.reach(sc.ops[n + 1]))
    free = near - 1; assert cls(free) == 'OpCheckValue' and V['monkey collected?'] in e.reach(sc.ops[free]) and u.word(sc.ops[free] + 0x2c) == 1      # == 0
    left = lambda n: u.ptr(sc.ops[n] + 0x28)
    one = lambda n: cls(n) == 'OpCheckValue' and len(stack(left(n))) == 1 and stack(left(n))[0] >> 31      # a check of a global variable
    act = next(n for n in range(near) if one(n) and u.word(sc.ops[n] + 0x2c) == 0 and cls(n + 1) == 'OpRemove'); ACTIVATED = keys(left(act))[0]
    N = range(len(sc.ops)); right = lambda n, o: u.ptr(sc.ops[n] + o)
    last = next(n for n in N if n > near and cls(n) == 'OpSetValue' and keys(u.ptr(sc.ops[n] + 0x24))[::2] == [SELF, ALPHA]); body = sc.ops[last - 4:last + 1]
    assert all(u.obj_class(o) == 'OpSetValue' and keys(u.ptr(o + 0x24))[0] == SELF for o in body)
    move = next(n for n in N if cls(n) == 'OpDisplace' and keys(u.ptr(sc.ops[n] + 0x24)) == [SELF] and keys(u.ptr(right(n, 0x30) + 8)) == [CAMERA, ANGLES, FACING] and u.word(right(n, 0x34) + 0xc) == 0xffffffff and u.word(u.ptr(right(n, 0x34) + 8) + 0x20) == 0)
    up = next(n for n in N if cls(n) == 'OpDisplace' and V['My Bubbles'] in e.reach(sc.ops[n]))      # (its direction is 90: straight up)
    step = next(n for n in N if cls(n) == 'OpSetValue' and e.reach(u.ptr(sc.ops[n] + 0x24)) >= {V['time to slide monkey up']})      # a variable that is set again before the script uses it
    half = next(n for n in N if cls(n) == 'OpSetValue' and e.reach(u.ptr(sc.ops[n] + 0x24)) >= {V['screen x midpoint']})      # = ... / 2
    slide = next(n for n in N if cls(n) == 'OpCheckValue' and V['max distance from origin'] in e.reach(u.ptr(sc.ops[n] + 0x30)))
    def dist(rel, v, br):      # IF distance to player <rel> v
        o = e.const(e.op(sc.ops[free], br=br), v); e.words.append(((o.ref, 0x2c), rel)); e.poke((o.ref, 0x28), e.clone(left(near))); return o
    on = e.const(e.op(sc.ops[act], ext={ACTIVATED: CHEAT}), 2); e.words.append(((on.ref, 0x2c), 2))
    seen = lambda what: {CAMERA: TARGET, ANGLES: NEAREST, FACING: what}; plain = u.ptr(sc.ops[move] + 0x2c)
    fwd = e.op(sc.ops[move], ext=seen(TO_PLAYER)); r = e.clone(plain); e.poke((r, 8), frametime.scale(e)); e.poke((fwd.ref, 0x2c), r)
    rise = e.op(sc.ops[step]); r = frametime.times(e, u.ptr(right(move, 0x30) + 8)); e.poke((r, 8), e.clone(u.ptr(right(move, 0x30) + 8), ext=seen(HEIGHT))); e.poke((rise.ref, 0x28), r)
    lift = e.op(sc.ops[move]); r = e.clone(right(half, 0x28)); two = u.ptr(right(half, 0x28) + 0x10); assert u.word(two + 0x20) == 0x40000000, hex(u.word(two + 0x20))
    e.poke((r, 8), e.clone(u.ptr(right(slide, 0x30) + 8), {V['max distance from origin']: V['time to slide monkey up']})); e.words.append(((Ref(r.job, two), 0x20), struct.unpack('<I', struct.pack('<f', -12))[0]))
    e.poke((lift.ref, 0x2c), r); e.poke((lift.ref, 0x34), e.clone(right(up, 0x34)))
    pull = [e.op(o) for o in body] + [fwd, rise, lift]
    tests = [on, e.op(sc.ops[free]), dist(0, 50, None), dist(4, 5, None)]
    for k, t in enumerate(tests): t.br = ('rel', len(tests) - k + len(pull))
    e.insert(sc, free, tests + pull)
    e.save(f'{O}/{lv}.level.bld'); print('monkey magnet:', lv, 'at', free, 'like', act, last, move, up, step, half, slide, 'counter', counters)
