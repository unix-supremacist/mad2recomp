"""build_shop.py BASE_DIR RETAIL_DIR OUT_DIR: DutyFree level + paks.

- the 15 cheat items get StringInfos and texts of their own (they borrowed the Monkey Gallery's Fact(00)-(14); Fact(07) lies elsewhere in the file, so
  items 8-15 showed the neighbour's text, and the gallery lost its facts), and an icon (the unused card icon) instead of the previous item's;
- new items: Mirror Mode, Character Switch, Coin Magnet (after the cheats), Volcano Rave Bonus Song 4 (after song 3), the cut Monkey Match bonus card;
- new costumes: a hat for each of the four penguins (build_hats.py) after the Julien Crown, with the hats of penguins.bld as their icons;
- texts: facts from retail, 'Julien Crown' without the padding that pushed it off centre.
New global variables are found by their place in global.bld's list (build_global.py prints it): GLOB below."""
import json, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key, ext_words, is_const      # noqa: E402
from pak import Pak                 # noqa: E402
from shop_catalog import PRICE, NEW_KEY_VARS, COSTUME_KEY_VARS # noqa: E402
from texts import BALL_SLOW, CHEATS, HATS, LANGS, NEW, NEW_COSTUMES, pick # noqa: E402
from igzappend import Level, Job # noqa: E402
B, R, O = sys.argv[1:4]
GLOB = json.load(open(os.path.join(O, 'global_index.json')))
UPWARP, SONG3 = glob_key(1550), glob_key(1360)
e = Edit(f'{B}/DutyFree.level.bld'); u = e.u
sc = e.script('C:/TFB/Content/Levels/DutyFree/scripts/DutyFree_master.ai')
S = lambda n: e.one('StringInfo', n)
icon_rave, icon_card = e.one('SpriteInfo', 'Item_Icon_Volcano_Rave'), e.one('SpriteInfo', 'Item_Icon_Card_Match')
icon_chess = e.one('SpriteInfo', 'Item_Icon_Animal_Chess')
song3 = S('lemurLoot_item_VRave_Song3'); facts = [S('Fact(%02d)' % i) for i in range(15)]
SLOW = [n for n in map(u.name, u.find('StringInfo')) if not (n or '').startswith('^')].index('lemurLoot_item_Minigolf_Stop')
n0 = len([a for a in u.find('StringInfo') if not (u.name(a) or '').startswith('^')])
s3 = e.pc1(sc, 'OpCheckReference', song3); s3e = sc.br(s3); a3 = e.pc1(sc, 'OpChangeMembership', song3)
icon_ops = lambda icon=icon_card: e.ops(sc, s3 + 1, s3 + 8, repl={icon_rave: icon})   # hide, set icon, show, FIND-VAR { x, y, FLOW }
SLOW_COST = e.one('ValueInfo', 'cost_Minigolf_stop'); COST100 = e.value('cost_Give_Coins', 100, src=SLOW_COST)
cost_values = {}
def cost_for(var, name=None):
    """The ValueInfo a shop branch charges/show for buyable variable `var` (shared catalogue price)."""
    p = PRICE[var]
    if p == 25: return SLOW_COST
    if p == 100: return COST100
    if var not in cost_values:
        cost_values[var] = e.value('cost_' + (name or var.replace('DF_', '').replace('Cheat_', '')), p, src=SLOW_COST)
    return cost_values[var]
labels = [e.string('Shop_' + c, src=song3) for c in CHEATS]
last = None
for i, (f, lab) in enumerate(zip(facts, labels)):
    add, chk = e.pc1(sc, 'OpChangeMembership', f), e.pc1(sc, 'OpCheckReference', f)
    e.retarget(sc.ops[add], f, lab)
    end_ = sc.br(chk)
    if CHEATS[i] == 'Melmans_Trash':
        # The Branch reuses a shared cost ReferenceStack, so retargeting it in place would change every fact branch.
        # Clone the branch with its own stack/new price and let the clone's false branch skip the old copy.
        repl = {f: lab, SLOW_COST: cost_for('Cheat_Debug_FixThePlane', 'Melmans_Trash')}
        clone_ops = e.ops(sc, chk, end_, repl=repl); clone_ops[1:1] = icon_ops()
        clone_ops[0].br = ('pc', end_)      # skip the unreachable old copy after the inserted icon ops
        e.insert(sc, chk, clone_ops)
    else:
        e.retarget(sc.ops[chk], f, lab)
        e.insert(sc, chk + 1, icon_ops())
    last = (add, chk, end_, f)
add, chk, end, f = last
new = {k: e.string('Shop_' + k, src=song3) for k in NEW if NEW_KEY_VARS.get(k) in PRICE}
# Give Coins: the price on show is 100, and behind the line that takes it 1 comes back
CI = next(v for v in sc.vars.values() if u.tstr[u.word(v + 0x2c)] == 'Current Item Cost'); SPENT = u.ext_keys.index(glob_key(GLOB['places']['Coins Spent']))
pay = [pc for pc in e.pcs(sc, 'OpSetValue', CI) if SPENT in ext_words(e, sc.ops[pc])]; assert len(pay) == 1, pay
minus1 = next(x for x in sorted(u.objects) if u.obj_class(x) == 'ValueRHSVariant' and u.word(x + 0xc) == 1 and u.ptr(x + 0x10) in u.objects and u.word(u.ptr(x + 0x10) + 8) == 0 and u.word(u.ptr(x + 0x10) + 0x20) == 1)
back = e.op(sc.ops[pay[0]]); less = e.clone(minus1); e.poke((less, 8), e.clone(u.ptr(u.ptr(sc.ops[pay[0]] + 0x28) + 8))); e.poke((back.ref, 0x28), less)
e.insert(sc, pay[0] + 1, [e.op(sc.ops[chk], {f: new['Give_Coins']}, br=('rel', 2)), back])
TECH = 'AnimalChess_Technoblade'
sun_item = S('lemurLoot_item_AnimalChess_SunTzu'); a_sun = e.pc1(sc, 'OpChangeMembership', sun_item)
if TECH in new: e.insert(sc, a_sun + 1, [e.op(sc.ops[a_sun], {sun_item: new[TECH]})])      # beside Sun-Tzu in the shop list
e.insert(sc, add + 1, [e.op(sc.ops[add], {f: r}) for k, r in new.items() if k != TECH])
for k, r in new.items():
    var = NEW_KEY_VARS[k]; cost = cost_for(var)
    o = e.ops(sc, chk, end, repl={f: r, **({SLOW_COST: cost} if cost is not SLOW_COST else {})}, ext={UPWARP: glob_key(GLOB[k])})
    o[0].br = ('rel', len(o) + 7); o[1:1] = icon_ops(icon_chess if k == TECH else icon_card)
    e.insert(sc, end, o)
song4 = e.string('Shop_VRave_Song4', src=song3)
e.insert(sc, a3 + 1, [e.op(sc.ops[a3], {song3: song4})])
e.insert(sc, s3e, e.ops(sc, s3, s3e, repl={song3: song4}, ext={SONG3: glob_key(GLOB['Song4'])}))
bonus = S('lemurLoot_item_CardMatch_1')       # the cut Monkey Match bonus card (build_card.py): its text, icon and price are the game's own
e.insert(sc, a3 + 1, [e.op(sc.ops[a3], {song3: bonus})])
e.insert(sc, s3e, e.ops(sc, s3, s3e, repl={song3: bonus, icon_rave: icon_card, e.one('ValueInfo', 'cost_VRaveSong_3'): cost_for('DF_Minigames_CardMatch_Extra_1', 'CardMatch_Extra_1')}, ext={SONG3: glob_key(1338)}))
crown, crown_icon, crown_mdl = S('lemurLoot_item_CardMatch_2'), e.one('SpriteInfo', 'Item_Icon_c_Julien_Crown'), e.one('ModelInfo', 'C:/TFB/Content/Models/DutyFree_MDLs/Julien_Crown.mdl')
CROWN = glob_key(1313)
pen = Level(f'{R}/penguins.level.bld'); e.app.new_section_ok = True
ca, cc = e.pc1(sc, 'OpChangeMembership', crown), e.pc1(sc, 'OpCheckReference', crown); ce = sc.br(cc)
rows_ = []
for who, m in zip(HATS, ('Straw', 'Leaf', 'Branch', 'Rock')):
    mdl = pen.find('ModelInfo', f'C:/TFB/Content/Models/Penguin_Hat_{m}.mdl')[0]; hat = Ref(e.app.add(Job(pen, [mdl], label=m + ' hat')), mdl)
    item = e.string('Shop_Hat_' + who, src=song3); icon = e.clone(crown_icon, {crown_mdl: hat}, name='Item_Icon_c_Hat_' + who, top=True); e.add_member(e.one('ScriptSet', 'Item_Icons'), icon)
    rows_.append(e.op(sc.ops[ca], {crown: item})); show = e.ops(sc, cc, ce, repl={crown: item, crown_icon: icon}, ext={CROWN: glob_key(GLOB['Hat_' + who])}); e.const(show[6], 15); e.insert(sc, ce, show)      # (6: height of the icon)
e.insert(sc, ca + 1, rows_)
# ---- Monkey Gallery: a 101st cube for Pietro, under the first one of the last row. The game's lists have room for him (build_global.py); his place in them
# is filled here on every visit from Monkey_Pietro. His cube has a fixed look and no shop, because nothing of it is saved.
P = GLOB['places']; K = lambda n: glob_key(P[n]); PIETRO = glob_key(GLOB['Pietro'])
g = e.script('C:/TFB/Content/Levels/Includes/GameElement_MonkeyPickup/scripts/MonkeyGallery_Master.ai'); V = g.vars; gc = [u.obj_class(o) for o in g.ops]
last, prev = e.one('ActorInfo', 'cube_position(90)'), e.one('ActorInfo', 'cube_position(80)'); cube = e.clone(last, name='cube_position(100)', top=True)
fl = lambda w: struct.unpack('<f', struct.pack('<I', w))[0]
e.words += [((cube, 0xe4), 100), ((cube, 0x54), 2 * fl(u.word(last + 0x54)) - fl(u.word(prev + 0x54)))]
item = [pc for pc in e.pcs(g, 'OpSetValue', V['item type']) if V['item type'] in e.reach(u.ptr(g.ops[pc] + 0x24))][0]
pick_ = [pc for pc, c in enumerate(gc) if c == 'OpSetReference' and {V['value scratch'], V['config pos scratch']} <= e.reach(g.ops[pc])][0]
setv = lambda name, n: e.const(e.op(g.ops[item], {V['item type']: V[name]}), n)
store = lambda key, i, n: [setv('config pos scratch', i), e.op(g.ops[pick_], ext={K('Monkey_CubeConfigs'): key}), setv('value scratch', n)]
CUBE, WEAR, IDS = K('Monkey_CubeConfigs'), K('Monkey_ClothingConfigs'), K('MonkeyIDs')
init = [pc for pc, c in enumerate(gc) if c == 'OpCheckValue' and u.ext_keys.index(K('MonkeyGallery_Initialized')) in ext_words(e, g.ops[pc])][0]
look = []    # cube colour 4; 1 lights, 2 disco ball, 3 mask, 4 hammock, 5 bongos, 6 flower box, 7 sign of an empty cube; party hat
for i, n in enumerate((4, 3, 2, 2, 2, 1, 2, 0)): look += store(CUBE, 800 + i, n)
look += store(WEAR, 300, 0) + store(WEAR, 301, 5) + store(WEAR, 302, 0) + store(IDS, 100, 100)
look += [e.op(g.ops[init], ext={K('MonkeyGallery_Initialized'): PIETRO}, br=('rel', 2)), setv('value scratch', -1)]    # not found yet
depth = e.one('ValueInfo', 'viewport depth'); focus = e.one('ValueInfo', 'viewport focus ID')
start = [pc for pc in e.pcs(g, 'OpSetValue', depth) if is_const(e, u.ptr(g.ops[pc] + 0x28), 0)][0]; e.insert(g, start, look)
# moving about: row 10 exists in column 0 only
rows, cols, row, col = (V[n] for n in ('# of rows', '# of columns', 'viewport row', 'viewport column'))
f0 = [pc for pc in e.pcs(g, 'OpSetValue', focus, row) if cols in e.reach(g.ops[pc])][0]; e.insert(g, f0, [setv('# of columns', 10)])
right = [pc for pc in e.pcs(g, 'OpCheckValue', col, cols)][0]; big = [pc for pc in e.pcs(g, 'OpCheckValue', V['total number of monkeys']) if u.word(g.ops[pc] + 0x2c) == 4][0]
more = lambda var, n, br: e.const(e.op(g.ops[big], {V['total number of monkeys']: var}, br=br), n)             # IF var > n
e.insert(g, right - 1, [setv('# of rows', 11), more(col, 0, ('rel', 2)), setv('# of rows', 10), more(row, 9, ('rel', 2)), setv('# of columns', 1)])
shop = [pc for pc, c in enumerate(gc) if c == 'OpSetValue' and V['in store mode'] in e.reach(u.ptr(g.ops[pc] + 0x24)) and is_const(e, u.ptr(g.ops[pc] + 0x28), 1)][0]
sub_ = max(pc for pc in range(shop) if gc[pc] == 'OpFindSubSet'); out = g.br(sub_ - 1); flow = next(pc for pc, c in enumerate(gc) if c == 'OpFlow')
e.insert(g, sub_, [more(focus, 99, ('rel', 2)), e.op(g.ops[flow], br=('pc', out))])
print('gallery: look at', start, 'focus', f0, 'move', right - 1, 'shop', sub_, '->', out)
e.save(f'{O}/DutyFree.level.bld')
order = e.strings
for l in [x for x in LANGS if os.path.exists(f'{B}/DutyFree.{x}.pak')]:
    p = Pak(f'{B}/DutyFree.{l}.pak'); r = Pak(f'{R}/DutyFree.{l}.pak').texts; t = p.texts[:n0]
    cheat = t[125:140]; t[125:140] = r[125:140]; t[54] = t[54].strip(); t[SLOW] = pick(BALL_SLOW, l)
    val = {'Shop_' + c: x for c, x in zip(CHEATS, cheat)}
    val.update({'Shop_' + k: pick(d, l) for k, d in NEW.items()})
    val.update({'Shop_' + k: pick(d, l) for k, d in NEW_COSTUMES.items()})
    m = re.sub('3', '4', t[63]); assert m != t[63], (l, t[63]); val['Shop_VRave_Song4'] = m
    p.texts = t + [val[n] for n in order]; p.save(f'{O}/DutyFree.{l}.pak')
print('shop: texts', n0, '->', n0 + len(order), order)
