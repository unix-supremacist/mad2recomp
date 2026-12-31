"""build_mango_global.py BASE_DIR OUT_DIR: move the reusable Alex mango-throw resources into global.bld.

Appends, at the end of global's master list (append only):
  ActorInfo Mango_Thrown (+ Mango_Thrown.ai, Mango_Centered.mdl, its sounds/particles)
  ActorInfo Mango_Thrown_Peng (model pointed at the same cloned Mango_Centered.mdl)
  ActorInfo Alex_Anims_MangoToss (+ the slim animation model and its Alex body/animation data)
  SpriteInfo UI_MangoContainer, UI_MangoCounter, UI_MangoSprite
  SoundInfo Alex_Mango_Windup (the other mango sounds are reached through Mango_Thrown)
  ParticleInfo Generic_PowerupExplode (pickup effect, ready for global pickup use)
  ScriptSet Player_Alex_MangoToss.lvl (+ ValueInfo Alex_MangoCount; the throw scripts test/use it)
The pickup actor/scripts and their per-level actors/values stay local (Mango_Pickup.ai names the level's
Actor Alex and Player UI Controller and mutates the level's mango count), and Waterhole/BraveNewWild/
RitesOfPassage keep their tested local copies.  The five Alex levels without mango assets bind their
unresolved script slots to these global places by glob_key (build_mango.py).
"""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit
from igzappend import Level, Job, top_list
B, O = sys.argv[1:3]

W = Edit(f'{B}/Waterhole.level.bld'); w = W.u
specs = [('ActorInfo', 'Mango_Thrown'), ('ActorInfo', 'Mango_Thrown_Peng'), ('ActorInfo', 'Alex_Anims_MangoToss'),
         ('SpriteInfo', 'UI_MangoContainer'), ('SpriteInfo', 'UI_MangoCounter'), ('SpriteInfo', 'UI_MangoSprite'),
         ('SoundInfo', 'Alex_Mango_Windup'), ('SoundInfo', 'Alex_MangoPickup_Collected'), ('SoundInfo', 'Alex_MangoPickup_Squish'),
         ('ParticleInfo', 'Generic_PowerupExplode')]
roots = []
for cls, name in specs:
    h = w.find(cls, name)
    if len(h) != 1: raise SystemExit(f'Waterhole {cls} {name}: {len(h)} objects')
    roots.append(h[0])
throw, peng = roots[0], roots[1]
model = w.ptr(throw + 0x144)
assert model and model in w.objects and (w.name(model) or '').endswith('/Mango_Centered.mdl'), w.describe(model)
mc = w.find('ValueInfo', 'Alex_MangoCount')
if len(mc) != 1: raise SystemExit(f'Waterhole ValueInfo Alex_MangoCount: {len(mc)}')
mc = mc[0]
wsc = W.script(w.name(next(a for a in w.find('ScriptInfo') if (w.name(a) or '').endswith('/Player_Alex.ai'))))
# the exact ScriptSet object Player_Alex.ai references at its two mango-count checks (not any same-named set)
ref_ss = {x for o in wsc.ops for x in W.reach(o) | {o} if w.obj_class(x) == 'ScriptSet' and w.name(x) == 'Player_Alex_MangoToss.lvl'}
assert len(ref_ss) == 1, [hex(x) for x in ref_ss]
ss = ref_ss.pop()
assert any(w.obj_class(w.ptr(ss + off)) == 'ScriptGroupStack' for off in range(4, w.osize(ss), 4))
roots.append(ss)

e = Edit(f'{O}/global.level.bld'); u = e.u
if [a for a in u.objects if u.obj_class(a) == 'ActorInfo' and u.name(a) == 'Mango_Thrown']:
    raise SystemExit('global already has Mango_Thrown (build_mango_global.py run twice?)')
e.app.new_section_ok = True                  # handles (models, particle) go into a new data-pool section
old_top = top_list(u); old_n = len(old_top)
def shape(lv, a): return (lv.obj_class(a), lv.name(a)) if a in lv.objects else None
old_shape = [shape(u, a) for a in old_top]
job = e.app.add(Job(w, roots, label='mango'))


def local_peng_model(app):                   # Mango_Thrown_Peng._model was an external key; use the cloned Mango_Centered.mdl
    o = app.off(job, peng) + 0x144
    struct.pack_into('<I', app.sec, o, app.off(job, model))
    app.drop_rext.add(o); app.extra_rofs.append(o)


e.app.post(local_peng_model)
e.save(f'{O}/global.level.bld')

g = Level(f'{O}/global.level.bld'); nt = top_list(g)
assert len(nt) > old_n
for i, sh in enumerate(old_shape):
    if shape(g, nt[i]) != sh:
        raise SystemExit(f'global list moved at {i}: {sh} -> {shape(g, nt[i])}')


def place(cls, name):
    h = [i for i in range(old_n, len(nt)) if nt[i] in g.objects and g.obj_class(nt[i]) == cls and g.name(nt[i]) == name]
    if len(h) != 1: raise SystemExit(f'new global {cls} {name}: {h}')
    return h[0]


M = {'Alex_Anims_MangoToss': ('ActorInfo', 'Alex_Anims_MangoToss'),
     'Mango_Thrown': ('ActorInfo', 'Mango_Thrown'),
     'Mango_Thrown_Peng': ('ActorInfo', 'Mango_Thrown_Peng'),
     'UI_MangoContainer': ('SpriteInfo', 'UI_MangoContainer'),
     'UI_MangoCounter': ('SpriteInfo', 'UI_MangoCounter'),
     'UI_MangoSprite': ('SpriteInfo', 'UI_MangoSprite'),
     'Alex_Mango_Windup': ('SoundInfo', 'Alex_Mango_Windup'),
     'Alex_MangoCount': ('ValueInfo', 'Alex_MangoCount'),
     'Player_Alex_MangoToss.lvl': ('ScriptSet', 'Player_Alex_MangoToss.lvl')}
mango = {k: place(*v) for k, v in M.items()}
p = f'{O}/global_index.json'
ix = json.load(open(p))
if 'mango' in ix: raise SystemExit('global_index.json already has mango entries')
ix['mango'] = mango
json.dump(ix, open(p, 'w'))
print('global mango:', mango, 'top', old_n, '->', len(nt))
