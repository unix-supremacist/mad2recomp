"""build_card.py BASE_DIR OUT_DIR: Monkey Match's cut bonus card (in FixThePlane, which holds the card game; reads and writes OUT_DIR/FixThePlane.level.bld).

Left of it in the game: the shop texts "Card Match - bonus card 1", their price and icon, the save variable DF_Minigames_CardMatch_Extra_1, and the card itself, Match_Card_20.mdl with
a white arrow, only in DutyFree as that icon. build_shop.py lists the item again. Here the pair Match_Card_Turn90_SWAP_1A/B (number 9; in the level, never dealt, with a second copy of the
Turn90 picture) gets the arrow's model, and while the item is owned every deck deals it instead of a blank pair, or of its first pair in the rounds without blanks (the field has a fixed size)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Ref, glob_key, ext_words      # noqa: E402
from igzappend import Level, Job # noqa: E402
B, O = sys.argv[1:3]
BONUS, MODE = glob_key(1338), glob_key(1049)      # DF_Minigames_CardMatch_Extra_1, Minigame Launch Mode
f = f'{O}/FixThePlane.level.bld'; e = Edit(f if os.path.exists(f) else f'{B}/FixThePlane.level.bld'); u = e.u; e.app.new_section_ok = True
G = 'C:/TFB/Content/Levels/Card_Match_Game/Scripts/'
# the model, sharing the pictures the level already has
d = Level(f'{B}/DutyFree.level.bld'); mdl = d.find('ModelInfo', 'C:/TFB/Content/Models/Match_Card_20.mdl')[0]
have = {(u.name(x) or '').lower(): x for x in u.find('igImage2')}
card = Ref(e.app.add(Job(d, [mdl], label='bonus card', boundary=lambda a: ('u', have[d.name(a).lower()]) if d.obj_class(a) == 'igImage2' and (d.name(a) or '').lower() in have else None)), mdl)
A = lambda n: e.one('ActorInfo', 'Match_Card_' + n); new = [A('Turn90_SWAP_1' + x) for x in 'AB']
for a in new:
    assert u.obj_class(u.ptr(a + 0x144)) == 'ModelInfo'; e.words.append((a + 0x144, card))
# IF owned > 0 { deck -= pair; deck += arrows }, at the end of every deck
sc = e.script(G + 'Match_Card_Game.ai'); deck = e.one('ScriptSet', 'All Match Cards')
menu = e.script(G + 'card_match_start_game_menus.ai')
gate = [pc for pc in e.pcs(menu, 'OpCheckValue') if u.word(menu.ops[pc] + 0x2c) == 1 and [u.ext_keys[k] for k in ext_words(e, menu.ops[pc])] == [MODE]][0]      # IF Minigame Launch Mode == 0
ends = [pc for pc in e.pcs(sc, 'OpChangeMembership', sc.vars['Reset Match Cards'], deck) if u.word(sc.ops[pc] + 0x28) == 0]                                       # "reset these later" += deck
start = 0
for end in ends:
    dealt = [pc for pc in e.pcs(sc, 'OpChangeMembership', deck) if start <= pc < end and any(u.obj_class(x) == 'ActorInfo' for x in e.reach(sc.ops[pc]))]; blank = [pc for pc in dealt if A('Dead_Card_A') in e.reach(sc.ops[pc])]
    a = (blank or dealt)[0]; old = [next(x for x in e.reach(sc.ops[a + k]) if u.obj_class(x) == 'ActorInfo') for k in (0, 1)]
    assert u.name(old[0])[:-1] == u.name(old[1])[:-1], [u.name(x) for x in old]; print('  deck', start, end, 'instead of', u.name(old[0]))
    chk = e.op(menu.ops[gate], ext={MODE: BONUS}, br=('rel', 5)); e.words.append(((chk.ref, 0x2c), 4)); o = [chk]          # 4: >
    for k in (0, 1): q = e.op(sc.ops[a + k]); e.words.append(((q.ref, 0x28), 1)); o.append(q)                                # 1: take out
    o += [e.op(sc.ops[a + k], {old[k]: new[k]}) for k in (0, 1)]
    e.insert(sc, end, o); start = end
assert len(ends) == 11, ends
e.save(f); print('bonus card: decks', len(ends))
