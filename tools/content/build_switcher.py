"""build_switcher.py BASE_DIR OUT_DIR: the pause menu's "Character Switch" only where a character switcher is running (the totem is there and loaded).
Switcher.ai of each level with one sets the global Switcher_Here to 10 every frame; the pause script (build_global.py) counts it down and offers the item while it is
above 0. A totem far from the player sleeps, and there the item did nothing. Runs last: the launch levels get their switcher from build_checkpoints.py."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, ext_words, glob_key
from igzappend import Level, top_list
B, O = sys.argv[1:3]
_g = Level(f'{B}/global.level.bld')
VALUES = {glob_key(i): _g.name(a) for i, a in enumerate(top_list(_g)) if a in _g.objects and _g.obj_class(a) == 'ValueInfo'}


def scripts(e):
    for a in e.u.find('ScriptInfo'):
        try: yield e.script(e.u.name(a))
        except (Exception, SystemExit): pass


LEVELS = ('IslandFever', 'BraveNewWild', 'RitesOfPassage', 'Waterhole', 'Prepare2Launch', 'Prepare2Launch_Plane')
HERE = glob_key(json.load(open(f'{O}/global_index.json'))['Switcher_Here'])

for l in LEVELS:
    src = f'{O}/{l}.level.bld'
    if not os.path.exists(src): continue
    e = Edit(src); u = e.u; sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('Player_Switcher/scripts/Switcher.ai'))); cls = [u.obj_class(o)[2:] for o in sc.ops]
    if HERE in u.ext_keys: print(l, 'done already'); continue
    state = cls.index('UserBehavior'); assert cls[state + 1] == 'CheckValue'
    if not any(u.obj_class(x) == 'ValueInfo' for x in e.reach(sc.ops[state + 1])): raise SystemExit(f'{l}: Switcher.ai without the hook of the pause menu (stale base file?)')
    # an op of the level that does "a global = number" and nothing else (a whole number: a copied decimal one would write the wrong type)
    put = []
    for sc2 in scripts(e):
        for o in sc2.ops:
            if u.obj_class(o) != 'OpSetValue' or u.ptr(o + 0x2c): continue
            k = ext_words(e, o); r = e.reach(o)
            if len(k) == 1 and u.ext_keys[k[0]] in VALUES and not any(u.obj_class(x) in ('ScriptVariable', 'ValueInfo') for x in r) and [u.word(x + 0x20) < 100 for x in r if u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0] == [True]: put.append((o, u.ext_keys[k[0]]))
    if not put: raise SystemExit(f'{l}: no op to copy')
    op, key = put[0]; mark = lambda v: e.const(e.op(op, ext={key: HERE}), v)
    e.insert(sc, state + 1, [mark(10)]); e.save(src); print(l, 'switcher marks', state + 1, 'copied from global =', VALUES[key])
