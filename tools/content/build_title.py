"""build_title.py BASE_DIR OUT_DIR: Character Switch and Coin Magnet in Toggle Cheats, their codes, and all new cheats in the master code."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, ext_words
from igzappend import top_list
from pak import Pak
from shop_catalog import BUYABLE_CHEATS, GLOB_KEY
from texts import BALL_SLOW, LANGS, NEW, NEW_COSTUMES, PAUSE, pick
B, O = sys.argv[1:3]
GLOB = json.load(open(f'{O}/global_index.json')); GLOB['Bonus_Card'] = 1338      # (DF_Minigames_CardMatch_Extra_1, one of the game's own)
_gu = Edit(f'{B}/global.level.bld').u
_gn = [_gu.name(a) if a in _gu.objects else '' for a in top_list(_gu)]
KEY_NAME = {glob_key(i): _gn[i] for i in range(len(_gn)) if _gn[i]}
CODES = {'Character_Switch': (4, 8, 2, 1, 4, 8, 2, 1), 'Coin_Magnet': (9, 5, 9, 5, 0, 4, 0, 4), 'PAL_Mort': (2, 5, 2, 5, 2, 5, 2, 5), 'Photo_Album': (3, 5) * 4, 'Bonus_Card': (5, 5, 3, 3, 5, 5, 3, 3),
         'Moves_Alex': (4, 9) * 4, 'Moves_Marty': (8, 9) * 4, 'Moves_Gloria': (2, 9) * 4, 'Moves_Melman': (1, 9) * 4,
         'Stop_72': (7, 2) * 4, 'Stop_Now': (7, 2, 2, 7) * 2, 'First_Golf': (0, 9) * 4, 'Monkey_Magnet': (5, 9, 5, 9, 4, 0, 4, 0), 'Give_Coins': (10, 9) * 4,
         'Marty_Kick': (8, 5) * 4, 'Skip_Monkeys': (5,) * 8, 'Mort_Mangoes': (1, 5) * 4,
         'Fruit_Magnet': (3, 8, 3, 8, 0, 4, 0, 4),
         'Coin_Repulser': (4, 0, 4, 0, 5, 9, 5, 9), 'Monkey_Repulser': (0, 4, 0, 4, 9, 5, 9, 5), 'Fruit_Repulser': (4, 0, 4, 0, 8, 3, 8, 3), 'Free_Cam': (7, 1) * 4, 'Alex_Claws': (4, 3) * 4, 'Unlimited_Mangoes': (4, 4, 8, 8, 5, 5, 10, 10),
         'Invuln_Mort': (5, 1, 5, 1, 2, 7, 2, 7), 'Invuln_Melman': (1, 4, 1, 4, 7, 10, 7, 10)}      # symbols: CHEAT-CODES.md
e = Edit(f'{B}/title.level.bld'); u = e.u
P = 'title_master.ai', 'title_cheat_entry_menus.ai'
full = {u.name(a).split('/')[-1]: u.name(a) for a in u.find('ScriptInfo')}
rows, menu = e.script(full[P[0]]), e.script(full[P[1]])
n0 = len(u.find('StringInfo')); up = e.one('StringInfo', 'DEBUG: Low storage Situation'); allc = e.one('StringInfo', 'DEBUG: System Check Occurs')
UPW, MIR = glob_key(1550), glob_key(1559); K0 = 28
cheats = e.one('ScriptSet', 'Cheats'); s = {k: e.string('Cheat_Name_' + k, src=up) for k in CODES}
for r in s.values(): e.add_member(cheats, r)
# Toggle Cheats row (not for the bonus card and the first game's golf, shop items that are simply owned): check(variable) { items += name; FLOW }
r0 = e.pc1(rows, 'OpChangeMembership', up) - 1; r1 = rows.br(r0)
for k in [k for k in s if k not in ('Bonus_Card', 'First_Golf')]: e.insert(rows, r1, e.ops(rows, r0, r1, repl={up: s[k]}, ext={UPW: glob_key(GLOB[k])}))
# code: IF loop index == K { 8 x (slot, symbol); name; FLOW }, cloned from Upwarp's (index 21: 6 6 4 4 2 2 0 0)
name = [pc for pc in e.pcs(menu, 'OpSetReference', up)]; assert len(name) == 1
c0 = name[0] - 17; c1 = menu.br(c0); assert u.obj_class(menu.ops[c0]) == 'OpCheckValue' and c1 == c0 + 19, (c0, c1)
# Retired family codes still unlock the merged canonical cheat (issue #1 / plan 3.4).
ALIAS_CODES = {'Cub_Magnet': ('Monkey_Magnet', (4, 6, 4, 6, 0, 4, 0, 4)), 'Durian_Magnet': ('Fruit_Magnet', (2, 3, 2, 3, 0, 4, 0, 4)),
               'Cub_Repulser': ('Monkey_Repulser', (4, 0, 4, 0, 6, 4, 6, 4)), 'Durian_Repulser': ('Fruit_Repulser', (4, 0, 4, 0, 3, 2, 3, 2))}
code_rows = [(k, CODES[k], k) for k in CODES] + [(k, code, target) for k, (target, code) in ALIAS_CODES.items()]
for i, (k, code, target) in enumerate(code_rows):
    o = e.ops(menu, c0, c1, repl={up: s[target]})
    o[0] = e.op(menu.ops[c0], lit={21: K0 + i}, br=('rel', c1 - c0))
    for j, sym in enumerate(code): o[2 + 2 * j] = e.op(menu.ops[c0 + 2], lit={6: sym})      # always from a '6': replacing a 0 would hit other fields
    e.insert(menu, c1, o)
# name -> variable
b0 = e.pc1(menu, 'OpCheckReference', up); b1 = menu.br(b0)
for k in s: e.insert(menu, b1, e.ops(menu, b0, b1, repl={up: s[k]}, ext={UPW: glob_key(GLOB[k])}))
# Golf Hole 12: its row and its code get the variable that was made for them (Cheat_Golf_Hole12). They used the shop's own flag, so the hole could not be switched off again.
hole, H3, H12 = e.one('StringInfo', 'Cheat_GolfHole'), glob_key(1350), glob_key(1554)
h0 = e.pc1(rows, 'OpChangeMembership', hole) - 1; h1 = rows.br(h0); assert u.obj_class(rows.ops[h1 - 1]) == 'OpFlow' and h1 == h0 + 3
e.insert(rows, h0, e.ops(rows, h0, h1, ext={H3: H12}) + [e.op(rows.ops[h1 - 1], br=('pc', h1))])
h0 = e.pc1(menu, 'OpCheckReference', hole); e.insert(menu, h0, e.ops(menu, h0, menu.br(h0), ext={H3: H12}))
# master code: (cheat value -> variable; = 2) pairs; the last pair before its FLOW is the pattern.
# Issue #1: unlock exactly the shop-buyable cheat set (shared shop_catalog.py). Code-only cheats and goods/costumes
# are skipped if the retail block targets them; missing buyable cheats are appended.
a0 = e.pc1(menu, 'OpCheckReference', allc); a1 = menu.br(a0); pat = b0 + 1
assert a1 - a0 > 4 and (a1 - a0 - 2) % 2 == 0, (a0, a1)
seen_master = set()
for pc in range(a0 + 1, a1 - 1, 2):
    assert u.obj_class(menu.ops[pc]) == 'OpSetReference' and u.obj_class(menu.ops[pc + 1]) == 'OpSetValue', (pc, u.obj_class(menu.ops[pc]), u.obj_class(menu.ops[pc + 1]))
    names = [KEY_NAME.get(u.ext_keys[i]) for i in ext_words(e, menu.ops[pc])]
    names = [n for n in names if n]
    keep = len(names) == 1 and names[0] in BUYABLE_CHEATS and names[0] not in seen_master
    if keep:
        seen_master.add(names[0])
    else:
        e.insert(menu, pc, [e.op(menu.ops[a1 - 1], br=('rel', 3))])      # skip this pair (code-only, good, or duplicate)
for var in BUYABLE_CHEATS:
    if var in seen_master:
        continue
    key = GLOB_KEY.get(var)
    if key is None or key not in GLOB:
        raise SystemExit(f'master code: no global key for buyable cheat {var}')
    e.insert(menu, a1 - 1, [e.op(menu.ops[pat], ext={UPW: glob_key(GLOB[key])}), e.op(menu.ops[a1 - 2])])
# Minigames: the golf holes, the shuffleboard and Lemur Rave of the first game as entries of their own, when the launcher made them (Mad1_*_Here, native_cheatvars.h). They open the levels of the
# mini-golf and of Hot Durian with Mad1_Mode = 1 / 2 / 3 (4 = this game's course, then the first game's, see build_framerate.py), and the program puts the first game's files in their place (native_mad1golf.h, native_mad1level.h).
exts = lambda o: {u.ext_keys[w & 0xffffff] for x in e.reach(o) for li in [u.list_info(x)] if li and li[1] for w in [u.word(li[0])] if w >> 31}      # variables of other files
V, L = rows.vars, rows.ops; MODE, TM = glob_key(GLOB['places']['Minigame Launch Mode']), glob_key(GLOB['places']['Tournament Mode Active']); cls = lambda pc: u.obj_class(L[pc])
new = {'Mad1_Golf': e.string('Minigame_Mad1_Golf', src=up), 'Mad1_Both': e.string('Minigame_Mad1_Both', src=up), 'Mad1_Shuffle': e.string('Minigame_Mad1_Shuffle', src=up), 'Mad1_Rave': e.string('Minigame_Mad1_Rave', src=up)}
start = next(pc for pc in e.pcs(rows, 'OpChangeMembership', V['minigames - hotseat'])); mode0 = next(pc for pc in range(len(L)) if cls(pc) == 'OpSetValue' and MODE in exts(L[pc]) and cls(pc + 1) == 'OpFlowBehavior')
zero = e.op(L[mode0], ext={MODE: glob_key(GLOB['Mad1_Mode'])})
toggle = e.one('StringInfo', 'Tournament-3-2: Toggle Minigames'); add = e.pc1(rows, 'OpChangeMembership', toggle, V['toggle menu titles'])
put = lambda k, lst: e.op(L[add], {toggle: new[k], V['toggle menu titles']: V[lst]})
e.insert(rows, start, [zero])
# Quick Play: available = 1 player; += 2 players; += 3; += 4; IF here { += ours }. Not in a tournament, whose lists are made elsewhere.
there = next(pc for pc in range(len(L)) if cls(pc) == 'OpCheckValue' and TM in exts(L[pc]) and cls(pc + 1) == 'OpChangeMembership' and u.word(L[pc] + 0x2c) == 5)      # != 0
quick = e.pc1(rows, 'OpCheckReference', e.one('StringInfo', 'Minigame-1: Quick Play Minigame')); assert [cls(quick + i) for i in range(2, 7)] == ['OpChangeMembership'] * 4 + ['OpSetValue'], quick
e.insert(rows, quick + 6, [o for k in new for o in (e.op(L[there], ext={TM: glob_key(GLOB[k.replace('Both', 'Golf') + '_Here'])}, br=('rel', 2)), put(k, 'tournament minigames available'))])
# the choice: IF menu return == ours { Mad1_Mode = 1 / 2 / 3; level to load; FLOW }
p1 = e.one('StringInfo', 'Tournament-1: Players: 1'); isit = next(pc for pc in e.pcs(rows, 'OpCheckReference', p1) if cls(pc + 1) == 'OpSetValue')
load = [pc for pc in range(len(L)) if cls(pc) == 'OpSetReference' and V['level_to_load'] in e.reach(L[pc]) and cls(pc - 1) == 'OpCheckReference' and cls(pc + 1) == 'OpFlow']; first = load[0] - 6
assert [cls(first + i) for i in range(5)] == ['OpCheckMembership', 'OpFlow'] * 2 + ['OpFlow'], first
for k, (kind, pc) in zip(new, ((1, load[3]), (4, load[3]), (2, load[4]), (3, load[4]))):                                             # mini-golf, Hot Durian
    e.insert(rows, first, [e.op(L[isit], {p1: new[k]}, br=('rel', 4)), e.const(e.op(L[mode0], ext={MODE: glob_key(GLOB['Mad1_Mode'])}), kind), e.op(L[pc]), e.op(L[pc + 1], br=('pc', rows.br(pc + 1)))])
# DEBUG Menu > Other Levels > Credits did nothing in the original: a choice only counts as a level when it is in StoryMode_Levels or Minigame_Levels, and the credits are in neither. Now they count as well
def keys(op): return {u.ext_keys[u.word(li[0] + 4 * i) & 0xffffff] for x in e.reach(op) for li in [u.list_info(x)] if li and li[2] == 4 for i in range(li[1]) if u.word(li[0] + 4 * i) >> 24 == 0x80}
names = lambda x: glob_key(GLOB['places'][x])
is_credits = [pc for pc, op in enumerate(rows.ops) if u.obj_class(op) == 'OpCheckReference' and names('levelName_Credits') in keys(op)]
known = [pc for pc, op in enumerate(rows.ops) if u.obj_class(op) == 'OpCheckMembership' and names('Minigame_Levels') in keys(op) and pc < is_credits[0]][-1]; first = known + 3      # (check, "goes on", "no level", then the first name)
assert len(is_credits) == 1 and [u.obj_class(rows.ops[known + i]) for i in (1, 2, 3)] == ['OpFlow', 'OpFlow', 'OpCheckReference'] and rows.br(known + 1) == first, (is_credits, known)
e.insert(rows, known + 2, [e.op(rows.ops[first], ext={names('levelName_animal_chess_minigame'): names('levelName_Credits')}, br=('rel', 2)), e.op(rows.ops[known + 1], br=('pc', first))]); print('credits in the debug menu', known)
e.save(f'{O}/title.level.bld')
SLOW = [n for n in map(u.name, u.find('StringInfo')) if not (n or '').startswith('^')].index('Cheat_GolfBallStopper')
gu = Edit(f'{B}/global.level.bld').u; GOLF = [gu.name(a) for a in gu.find('StringInfo') if not (gu.name(a) or '').startswith('^')].index('levelName_golf_minigame')
for l in [x for x in LANGS if os.path.exists(f'{B}/title.{x}.pak')]:
    g = Pak(f'{B}/global.{l}.pak').texts; first = {'Minigame_Mad1_Golf': g[GOLF].strip() + ' (2005)', 'Minigame_Mad1_Both': g[GOLF].strip() + ' (2+1)', 'Minigame_Mad1_Shuffle': pick(PAUSE['Shuffleboard'], l), 'Minigame_Mad1_Rave': pick(PAUSE['Lemur_Rave'], l)}
    p = Pak(f'{B}/title.{l}.pak'); p.texts = p.texts[:n0] + [first[n] if n in first else Pak(f'{B}/DutyFree.{l}.pak').texts[53].strip() if n[11:] == 'Bonus_Card' else pick({**NEW, **NEW_COSTUMES}[n[11:]], l) for n in e.strings]; p.texts[29] = pick(NEW['Mirror_Mode'], l); p.texts[SLOW] = pick(BALL_SLOW, l); p.save(f'{O}/title.{l}.pak')
print('title: texts', n0, '+', e.strings)
