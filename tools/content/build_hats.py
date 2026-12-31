"""build_hats.py BASE_DIR RETAIL_DIR OUT_DIR [LEVEL...]: levels whose penguins wear the hats of Penguin Safari (ConvoyChase, FixThePlane, Waterhole).

Every penguin's hat is a costume item of its own (build_shop.py, pausepage.py), not a cheat/code (issue #1): the legacy Cheat_Hat_* global variables in build_global.py remain internal costume flags for their shop/pause pages and old saves.
Worn by every penguin whose model has the attachment point "Hat". Per penguin: a copy of Waterhole's Clothing_Alex actor and script (the shipped way to dress
somebody: put the item on when the variable is 2, follow the wearer's opacity, leave with the wearer), with the hat model from penguins.bld as its item.
Convoy's Private, Kowalski and Rico share Penguin_Script.ai and are told apart by the number the script itself tests."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Op, Ref, glob_key, ihash, rc      # noqa: E402
from igzappend import Level, Job                        # noqa: E402
B, R, O = sys.argv[1:4]
L = 'C:/TFB/Content/Levels/'; MDL = 'C:/TFB/Content/Models/Penguin_Hat_%s.mdl'
GLOB = json.load(open(f'{O}/global_index.json')); FINGER = 811482431; signed = lambda v: v - (1 << 32) if v >> 31 else v
HAT = {'Skipper': 'Straw', 'Private': 'Leaf', 'Kowalski': 'Branch', 'Rico': 'Rock'}
# level: (script, op of its start-up to put it before: behind the tests that remove the penguin at once, class of the op before that, who, numbers in Penguin_Script.ai (7 = Private in the cutscene))
LEVELS = {
    'ConvoyChase': [('Jeep/scripts/Jeep_Skipper.ai', 5, 'OpFlowBehavior', 'Skipper', (None,))] +
                   [('Jeep/scripts/Penguin_Script.ai', 5, 'OpFlowBehavior', w, n) for w, n in (('Private', (3, 7)), ('Kowalski', (5,)), ('Rico', (6,)))],
    'FixThePlane': [('FixThePlane/scripts/KioskCutscene_Penguin.ai', 2, 'OpStartUp', 'Skipper', (None,)), ('FixThePlane/scripts/Skipper_Follower.ai', 4, 'OpRemove', 'Skipper', (None,)),
                    ('FixThePlane/scripts/Monkey_Barrier.ai', 2, 'OpStartUp', 'Private', (None,))],
    'Waterhole': [('Waterhole/Scripts/Airplane_Repair_Gate_Keeper.ai', 8, 'OpRemove', 'Private', (None,))]}

w = Level(f'{R}/Waterhole.level.bld'); p = Level(f'{R}/penguins.level.bld')


def one(L, cls, name):
    h = L.find(cls, name)
    if len(h) != 1: raise SystemExit(f'{cls} {name}: {len(h)}')
    return h[0]


def wscript(name):
    old = rc.CL; rc.CL = ''
    try: return rc.Script(w, name)
    finally: rc.CL = old


cloth, item = one(w, 'ActorInfo', 'Clothing_Alex'), one(w, 'ActorInfo', 'Clothing_Alex_Foam_Hand'); model = w.ptr(item + 0x144)
csc = one(w, 'ScriptInfo', rc.CL + 'Clothing_Alex.ai')
# spawning without a variable of its own for the clothes: { spawn, spawned.x = 0, FLOW }
meet = wscript(L + 'Waterhole/Scripts/Meeting_Motto.ai'); moto = one(w, 'ActorInfo', 'Clothing_MotoMoto')
at = [pc for pc, o in enumerate(meet.ops) if w.obj_class(o) == 'OpSpawn' and meet.template_of(pc) == moto and meet.br(pc) == pc + 3]
if len(at) != 1: raise SystemExit(f'spawn block: {at}')
block = meet.ops[at[0]:at[0] + 3]


def build(level):
    src = f'{O}/{level}.level.bld'; e = Edit(src if os.path.exists(src) else f'{R}/{level}.level.bld'); u = e.u; e.app.new_section_ok = True; made = {}

    def dress(who):
        """the clothing actor of one penguin"""
        if who in made: return made[who]
        hat = HAT[who]; mh = one(p, 'ModelInfo', MDL % hat); mj = e.app.add(Job(p, [mh], label=hat + ' hat'))
        ij = e.app.add(Job(w, [item], boundary=lambda a: ('job', mj, mh) if a == model else None, renames={item: 'Clothing_Penguin_' + hat}, label=hat + ' item'))
        made[who] = e.app.add(Job(w, [cloth], boundary=lambda a: ('job', ij, item) if a == item else None, renames={cloth: 'Clothing_' + who, csc: rc.CL + f'Clothing_{who}.ai'},
                                  ext_remap={rc.KEYS['DF_Alex_Foam_Finger']: glob_key(GLOB['Hat_' + who])}, lit_remap={FINGER: signed(ihash('Hat'))}, label='Clothing_' + who))
        return made[who]
    for name, pc, before, who, numbers in LEVELS[level]:
        sc = e.script(L + name); cl = [u.obj_class(o) for o in sc.ops]
        if cl[1] != 'OpStartUp' or cl[pc - 1] != before or not pc < sc.br(1): raise SystemExit(f'{level} {name}: start-up looks different: {cl[:pc + 1]}')
        cj = dress(who)
        for n in numbers:
            sj = e.app.add(Job(w, block, boundary=lambda a, c=cj: ('job', c, cloth) if a == moto else None, top=False, label=f'{who} puts it on'))
            ops = [Op(Ref(sj, block[0]), ('rel', 3)), Op(Ref(sj, block[1]), None), Op(Ref(sj, block[2]), ('rel', 1))]
            if n is not None:
                which = [q for q in range(len(cl) - 2) if cl[q] == 'OpCheckValue' and cl[q + 1] == 'OpSetValue' and any(u.obj_class(x) == 'RHSValueStack' and u.word(x + 0x20) == 3 for x in e.reach(sc.ops[q]))
                         and any(u.name(x) == 'Penguin_Scream_Private' for x in e.reach(sc.ops[q + 2]))]
                if len(which) != 1: raise SystemExit(f'IF number == 3: {which}')
                t = e.const(e.op(sc.ops[which[0]]), n); t.br = ('rel', 4); ops.insert(0, t)
            e.insert(sc, pc, ops)
    print(level, list(made)); e.save(f'{O}/{level}.level.bld')


for l in sys.argv[4:] or LEVELS: build(l)
