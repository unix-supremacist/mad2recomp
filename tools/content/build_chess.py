"""build_chess.py BASE_DIR OUT_DIR: Animal Chess level + paks (Technoblade difficulty).

- animal_chess.level.bld: a new difficulty row in AC_StartGameMaster's difficulty menu, shown only when the
  buyable good DF_Minigames_Animal_Chess_Technoblade is owned (= 1); choosing it sets ai_difficulty = 5 (who_controls = 14,
  AI depth 6 = the native randomized search in source/runtime/native_chess.h).
- Technoblade moves first: AC_cursor starts with whose_turn = TEAM_BLUE; when the game starts (start_game? == 1) and
  Technoblade controls RED, the first turn is flipped to TEAM_RED (only for who_controls_RED == 14; against a player in
  Africa the human is BLUE).  The runtime hook mad2_chess_getbest_hook (source/runtime/native_chess.h, patched into
  getBestMove by source/patches/animalChessRTLib.technoblade-getbest.edit) seeds the board's ply-0 history node when the
  script says RED's turn, so the board's active side is RED too; the first real RED move is ply 1.  Sun-Tzu and other
  difficulties keep their existing BLUE-first order.
- A genuine human win against Technoblade awards achievement 50: RED wins with RED < 10 and BLUE == 14, or BLUE wins with
  BLUE < 10 and RED == 14. AI-vs-AI/self-play and other difficulties are excluded; Sun-Tzu (award 46) and
  BestDifficulty_AnimalChess (who_controls >= 12) keep their existing checks.
- All 10 language paks get the new difficulty label text appended (the new StringInfo is last)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, ext_words
from pak import Pak
from texts import LANGS, CHESS_AI, pick

B, O = sys.argv[1:3]
G = json.load(open(f'{O}/global_index.json'))
e = Edit(f'{B}/animal_chess.level.bld'); u = e.u
sun = e.one('StringInfo', 'animalChess_menu_ai_sunTzu')
tech = e.string('animalChess_menu_ai_technoblade', src=sun)
n0 = len([a for a in u.find('StringInfo') if not (u.name(a) or '').startswith('^')])

# ---- AC_StartGameMaster: difficulty list row and its selection handler
sg = e.script('C:/TFB/Content/Levels/Animal_Chess/scripts/AC_StartGameMaster.ai')
add_sun = e.pc1(sg, 'OpChangeMembership', sun); chk_sun = add_sun - 1
assert u.obj_class(sg.ops[chk_sun]) == 'OpCheckValue' and sg.br(chk_sun) == add_sun + 1, (chk_sun, add_sun)
ext = ext_words(e, sg.ops[chk_sun]); assert len(ext) == 1, ext
sunkey = u.ext_keys[ext[0]]; techkey = glob_key(G['AnimalChess_Technoblade'])
assert sunkey == glob_key(1337) and techkey not in u.ext_keys, (hex(sunkey), hex(techkey))
# hide/show row: after the Sun-Tzu row, so both can be listed; the old false branch (Sun-Tzu absent) now runs this check too
menu_add = [e.op(sg.ops[chk_sun], ext={sunkey: techkey}, br=('rel', 2)), e.op(sg.ops[add_sun], {sun: tech})]
e.insert(sg, add_sun + 1, menu_add)
# selecting Technoblade sets ai_difficulty = 5 (who_controls = 9 + 5 = 14, AI depth 6)
sel_sun = e.pc1(sg, 'OpCheckReference', sun); sel_end = sg.br(sel_sun)
blk = e.ops(sg, sel_sun, sel_end, repl={sun: tech})
assert [u.obj_class(o.ref.src) for o in blk] == ['OpCheckReference', 'OpSetBehavior', 'OpSetValue', 'OpFlow'], [u.obj_class(o.ref.src) for o in blk]
blk[0].br = ('rel', len(blk))      # false: skip this block, go on to the team menu check
e.const(blk[2], 5)                 # $ai_difficulty = 5 -> who_controls = 9 + 5 = 14
e.insert(sg, sel_end, blk)
# ---- AC_cursor: Technoblade goes first against the player, and his defeat awards achievement 50
cur = e.script('C:/TFB/Content/Levels/Animal_Chess/scripts/AC_cursor.ai')
assert u.obj_class(cur.ops[19]) == 'OpSetValue' and u.obj_class(cur.ops[87]) == 'OpCheckValue' and u.obj_class(cur.ops[88]) == 'OpCheckValue'
assert u.obj_class(cur.ops[107]) == 'OpCheckValue' and u.obj_class(cur.ops[1021]) == 'OpSetValue'
assert u.word(cur.ops[87] + 0x2c) == 3 and u.word(cur.ops[88] + 0x2c) == 3 and u.word(cur.ops[107] + 0x2c) == 2
assert u.obj_class(cur.ops[1147]) == 'OpCheckValue' and u.obj_class(cur.ops[1148]) == 'OpSetValue'
assert u.obj_class(cur.ops[1166]) == 'OpCheckValue' and u.obj_class(cur.ops[1167]) == 'OpSetValue'
assert u.obj_class(cur.ops[19]) == 'OpSetValue'
# The level's StartUp sets whose_turn? = TEAM_BLUE when the menu opens, before the team is chosen. When the game actually
# starts (start_game? == 1), if RED is Technoblade (14) flip the first turn to TEAM_RED.
red14 = e.op(cur.ops[107]); e.words.append(((red14.ref, 0x2c), 1)); e.const(red14, 14); red14.br = ('rel', 2)
red_turn = e.op(cur.ops[1021])
e.insert(cur, 87, [red14, red_turn])
# Winning RED: who_controls_BLUE == 14 (Technoblade) and who_controls_RED < 10 (player)
b1 = e.op(cur.ops[1147]); e.const(b1, 14); b1.br = ('rel', 3)
b2 = e.op(cur.ops[88]); b2.br = ('rel', 2)
w1 = e.op(cur.ops[1148]); e.const(w1, 50)
e.insert(cur, 1149, [b1, b2, w1])
# Winning BLUE: who_controls_RED == 14 (Technoblade) and who_controls_BLUE < 10 (player)
b3 = e.op(cur.ops[1166]); e.const(b3, 14); b3.br = ('rel', 3)
b4 = e.op(cur.ops[87]); b4.br = ('rel', 2)
w2 = e.op(cur.ops[1167]); e.const(w2, 50)
e.insert(cur, 1168, [b3, b4, w2])

e.save(f'{O}/animal_chess.level.bld')
assert e.strings == ['animalChess_menu_ai_technoblade'], e.strings
done = []
for l in LANGS:
    f = f'{B}/animal_chess.{l}.pak'
    if not os.path.exists(f): continue
    p = Pak(f); assert len(p.texts) == n0, (l, len(p.texts), n0)
    p.texts = p.texts + [pick(CHESS_AI, l)]; p.save(f'{O}/animal_chess.{l}.pak'); done.append(l)
print('animal chess: strings', n0, '->', n0 + len(e.strings), 'paks', done)
