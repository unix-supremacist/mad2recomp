"""build_durian.py BASE_DIR OUT_DIR: the cheat Fruit Magnet (Cheat_FruitMagnet, which also pulls durians) in Juicy Juicy, which is played in Wooing Gloria.

Veggie5.ai is one durian. Its number: 0 fallen from a tree, 6 and then 5 knocked off a cart, 10 on a cart, 99 burst. It is caught by the hippo it touches.
With the cheat on, in every frame: IF Cheat_FruitMagnet >= 2 { IF number is not 10, 99 { IF Gloria is 2 to 45 (feet) away { speed = 30 towards Gloria } } }
That is a speed, not a step, so it is the same at every frame rate. The line is the kind the game uses itself (Water_Sprayer.ai, the zip vines of Player_Alex.ai)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key      # noqa: E402
B, O = sys.argv[1:3]; CHEAT = glob_key(json.load(open(f'{O}/global_index.json'))['Fruit_Magnet'])
SELF, NUMBER, AWAY, BEARING, PITCH, MOTION = 0xcfe3d984, 0x4f9fbcc6, 0x6a4f377b, 0xaa1f8a9e, 0x523305f2, 0x1f5b6317
p = f'{O}/Wooing_Gloria.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/Wooing_Gloria.level.bld'); u = e.u
if CHEAT in u.ext_keys: raise SystemExit('Wooing Gloria: durian magnet done already')
script = lambda n: e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/' + n)))
def stack(p):
    li = u.list_info(p) if p in u.objects else None
    return [u.ext_keys[u.word(li[0] + 4 * i) & 0xffffff] if u.word(li[0] + 4 * i) >> 31 else 0 for i in range(li[1])] if li and li[2] == 4 else []
sc, cart, hippo, start = script('Veggie5.ai'), script('FruitManager.ai'), script('hungryHippo5.ai'), script('startup.ai')
N = range(len(sc.ops)); cls = lambda n: u.obj_class(sc.ops[n]); left = lambda o: stack(u.ptr(o + 0x28))
num = next(n for n in N if cls(n) == 'OpCheckValue' and left(sc.ops[n]) == [SELF, NUMBER] and u.word(sc.ops[n] + 0x2c) == 5); far = num + 1      # number != 0, and behind it how far it flew
assert left(sc.ops[far]) == [SELF, AWAY]
flag = next(o for o in start.ops if u.obj_class(o) == 'OpCheckValue' and len(left(o)) == 1 and left(o)[0] and u.word(o + 0x2c) == 4)      # [a global variable] > 0
fly = next(o for o in hippo.ops if u.obj_class(o) == 'OpDisplace' and stack(u.ptr(o + 0x24)) == [SELF, MOTION] and u.word(o + 0x28) == 1 and e.u.obj_class(u.ptr(o + 0x34)) == 'ValueRHSVariant')
gloria = e.one('ActorInfo', 'Gloria')
to = next(x for o in cart.ops if u.obj_class(o) == 'OpDisplace' for x in e.reach(o) if u.obj_class(x) == 'RHSValueStack' and stack(x)[1:] == [BEARING] and gloria in e.reach(x))      # [Gloria, bearing]
here = next(x for x in sorted(u.objects) if u.obj_class(x) == 'PositionStack' and stack(x) == [SELF]); start_at = u.ptr(to + 0x18); assert u.obj_class(start_at) == 'PositionStack'      # a direction is measured from somewhere (there: the cart, a variable a durian does not have: crash); here from the durian
near = next(o for s in ('Acitvator_Bowling.ai', 'Hippo_Agnes.ai') for o in script(s).ops if u.obj_class(o) == 'OpCheckValue' and left(o)[1:] == [AWAY] and gloria in e.reach(u.ptr(o + 0x28)))      # [Gloria, distance]
plain = u.ptr(sc.ops[far] + 0x30)
def rel(o, r, v): e.const(o, v); e.words.append(((o.ref, 0x2c), r)); return o      # 0 <=, 2 >=, 4 >, 5 !=
def value(v):
    r = e.clone(plain); x = u.ptr(plain + 8); assert u.word(x + 8) == 0
    if isinstance(v, int): e.words.append(((Ref(r.job, x), 0x20), v))
    else: e.poke((r, 8), v)
    return r
pull = e.op(fly)
for at, v in ((0x2c, 30), (0x30, e.clone(to, {start_at: here})), (0x34, e.clone(to, {start_at: here}, {BEARING: PITCH}))): e.poke((pull.ref, at), value(v))
tests = [rel(e.op(flag, ext={left(flag)[0]: CHEAT}), 2, 2), rel(e.op(sc.ops[num]), 5, 10), rel(e.op(sc.ops[num]), 5, 99), rel(e.op(near), 0, 45), rel(e.op(near), 4, 2)]
for k, t in enumerate(tests): t.br = ('rel', len(tests) - k + 1)
e.insert(sc, num, tests + [pull]); e.save(p); print('durian magnet: Wooing Gloria at', num)
