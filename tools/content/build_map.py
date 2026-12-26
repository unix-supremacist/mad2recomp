"""build_map.py RETAIL_DIR OUT_DIR: the map.
- Madagascar and Up to the Plane open in Free Roam once they are finished (start_point 20, build_checkpoints.py). Pause > Restart plays the story from its start.
- Volcano Rave counts Pietro, monkey number 101 (build_global.py): 6 monkeys instead of 5.
- A place that was entered once is open, whatever the story says (Map_Open_1 to 14; native_cheatvars.h sets and saves them)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, ext_words, glob_key      # noqa: E402
from igzappend import Level, top_list          # noqa: E402
R, O = sys.argv[1:3]; FREE = 20; LAST = 'GL_P2L_Goal(7)_GloriaPull'
g = Level(f'{O}/global.level.bld'); at = {g.name(a): i for i, a in enumerate(top_list(g)) if a in g.objects}; K = lambda n: glob_key(at[n])
e = Edit(f'{R}/map.level.bld'); u = e.u; script = lambda end: e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/' + end)))
has = lambda op, n: K(n) in [u.ext_keys[w] for w in ext_words(e, op)]; cls = lambda sc, pc: u.obj_class(sc.ops[pc])
one = lambda l: l[0] if len(l) == 1 else sys.exit(f'map: {l}')

node = script('map_level_node.ai'); ops = node.ops; n = range(len(ops))      # one per level; it is open when the last goal of the level before is among CompletedGoals: SET name = goal ... FIND name { open = 1 }
sub = one([pc for pc in n if cls(node, pc) == 'OpFindSubSet' and has(ops[pc], 'CompletedGoals')]); assert [cls(node, sub + i) for i in (1, 2)] == ['OpSetValue', 'OpFlow'] and node.br(sub) == node.br(sub + 2) == sub + 3
zero = one([pc for pc in n if cls(node, pc) == 'OpSetValue' and has(ops[pc], 'Stored Player Index') and pc > 150])
goal = [pc for pc in range(sub) if cls(node, pc) == 'OpSetReference' and ext_words(e, ops[pc])]
for f, last in (('filename_IslandFever', 'GL_IF_Goal(11)_Soccer'), ('filename_PrepareToLaunch', LAST), ('filename_PrepareToLaunch_Plane', LAST)):
    go = one([pc for pc in n if cls(node, pc) == 'OpSetReference' and has(ops[pc], f)]); name = one([pc for pc in goal if has(ops[pc], last)])
    find = e.ops(node, sub, sub + 3); find[1] = e.const(e.op(ops[zero], ext={K('Stored Player Index'): K('start_point')}), FREE)
    e.insert(node, go, [e.op(ops[name])] + find)

# behind "is its goal reached": IF this is place k { IF Map_Open_k > 0 { open } }
place = next(pc for pc in n if cls(node, pc) == 'OpCheckValue' and pc < 6); state = one([pc for pc in n if cls(node, pc) == 'OpCheckValue' and pc < sub and has(ops[pc], 'FixThePlane_State')]); ends = []
for k in range(1, 15):
    was = e.op(ops[state], ext={K('FixThePlane_State'): K('Map_Open_%d' % k)}, br=('rel', 2)); e.const(was, 0); e.words.append(((was.ref, 0x2c), 4)); ends += [e.const(e.op(ops[place], br=('rel', 3)), k), was, e.op(ops[sub + 1])]
e.insert(node, sub + 3, ends)

m = script('map_master.ai'); ops = m.ops; n = range(len(ops)); sets = lambda pc, name: cls(m, pc) == 'OpSetValue' and has(ops[pc], name)
rave = one([pc for pc in n if sets(pc, '10_VolcanoRave_MonkeyCount')]); more = one([pc for pc in n if sets(pc, '15_DrMelman_MonkeyCount')])      # total = ...; total = total + ...
var = lambda op: one([v for v in m.vars.values() if v in e.reach(op)]); total = var(ops[rave]); assert var(ops[more]) == total
found = next(pc for pc in range(rave, 0, -1) if cls(m, pc) == 'OpSetValue' and pc != rave); mine = one([v for v in m.vars.values() if v in e.reach(u.ptr(ops[found] + 0x24))])
e.insert(m, rave + 1, [e.op(ops[more], ext={K('15_DrMelman_MonkeyCount'): K('Monkey_Pietro_Counts')}), e.op(ops[more], {total: mine}, ext={K('15_DrMelman_MonkeyCount'): K('Monkey_Pietro')})])
e.save(f'{O}/map.level.bld'); print('map: free roam at', go, ', Volcano Rave counts Pietro')
