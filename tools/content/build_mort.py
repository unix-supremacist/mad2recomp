"""build_mort.py BASE_DIR OUT_DIR LEVEL...: the cheat Mort Projectiles (Cheat_MortMangoes): Alex's mangoes are Mort, as they are penguins with Penguin Projectiles.

The game hides the mango (opacity 0) and hangs an actor Mango_Thrown_Peng on it, in Player_Alex.ai when he takes one in his hand and in Mango_Pickup.ai for those that lie about; Mango_Thrown.ai turns, sizes and
removes whatever is in the variable "penguin". So both places get the same lines once more in front, with a copy of that actor that has Mort's model (from the map level, the Mort of the prologue):
    IF Cheat_MortMangoes > 1 { ... Mango_Thrown_Mort ... } else { IF Cheat_Penguin_Mangoes > 1 { ... } }"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key, rc      # noqa: E402
from igzappend import Level, Job              # noqa: E402
B, O = sys.argv[1:3]; IX = json.load(open(f'{O}/global_index.json')); MORT = glob_key(IX['Mort_Mangoes'])
MODEL, KEEP = 'C:/TFB/Content/Models/Mort.mdl', 0x144      # (+0x144 of an actor: its model)
m = Level(f'{B}/map.level.bld'); model = m.find('ModelInfo', MODEL); assert len(model) == 1; model = model[0]
for lv in sys.argv[3:]:
    p = f'{O}/{lv}.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/{lv}.level.bld'); u = e.u; e.app.new_section_ok = True
    if MORT in u.ext_keys: print(lv, 'Mort done already'); continue
    peng = e.one('ActorInfo', 'Mango_Thrown_Peng'); here = u.find('ModelInfo', MODEL)
    new = Ref(e.app.add(Job(m, [model], label='Mort')), model) if not here else here[0]
    actor = Ref(e.app.add(Job(u, [peng], boundary=lambda a: None if a == peng else ('u', a), renames={peng: 'Mango_Thrown_Mort'}, label='Mango_Thrown_Mort')), peng); e.poke((actor, KEEP), new)
    def local(app, r=actor): o = e._off(r) + KEEP; app.drop_rext.add(o); app.extra_rofs.append(o)      # (the penguin's model is in another file, Mort's in this one)
    e.app.post(local)
    done = []
    for name in ('/Player_Alex.ai', '/Mango_Pickup.ai'):
        for a in [a for a in u.find('ScriptInfo') if (u.name(a) or '').endswith(name)]:
            sc = e.script(u.name(a)); cls = [u.obj_class(o) for o in sc.ops]
            for s in [n for n in range(len(cls) - 2) if cls[n] == 'OpCheckValue' and cls[n + 2] == 'OpSpawn' and sc.template_of(n + 2) == peng]:
                key = [u.ext_keys[u.word(u.list_info(x)[0]) & 0xffffff] for x in [u.ptr(sc.ops[s] + 0x28)]]; end = sc.br(s)
                assert cls[end - 1] == 'OpFlow' and sc.br(end - 1) == end, (name, s, end)
                block = e.ops(sc, s, end, repl={peng: actor}, ext={key[0]: MORT}); block[0].br = ('rel', len(block) + 1)
                e.insert(sc, s, block + [e.op(sc.ops[end - 1], br=('pc', end))]); done.append((name[1:], s, end))
    assert {d[0] for d in done} == {'Player_Alex.ai', 'Mango_Pickup.ai'}, done
    e.save(p); print('Mort:', lv, done)
