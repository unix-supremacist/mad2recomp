"""build_match.py BASE_DIR OUT_DIR: Monkey Match completed-round achievement event (FixThePlane).

Every finished Monkey Match round (single-player win/loss/draw and multiplayer win/draw) reaches one of the
G:Goal Complete = 1 / G:Goal Failed = 1 assignments in Match_Card_Game.ai after the card pool is exhausted.  Insert
System.Game Achievement = 51 right after each of those five assignments; native mad2_ach_set(51)
(source/runtime/native_achievements.h) increments the persistent monkey_match_10 counter.  Starting a round or
quitting before the cards are exhausted sets neither flag and awards nothing."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, ext_words, glob_key, ihash
B, O = sys.argv[1:3]
f = f'{O}/FixThePlane.level.bld'
e = Edit(f if os.path.exists(f) else f'{B}/FixThePlane.level.bld'); u = e.u
full = {(u.name(a) or '').split('/')[-1]: (u.name(a) or '') for a in u.find('ScriptInfo')}
GOAL_COMPLETE, GOAL_FAILED, ACH = glob_key(968), glob_key(969), ihash('System.Game Achievement')   # global top list 968/969 (append-only)
assert GOAL_COMPLETE == 0xf6c6d030 and GOAL_FAILED == 0xd7ae8c0e and ACH == 0x395c53a1

def keys(op): return [u.ext_keys[k] for k in ext_words(e, op)]
def lits(op): return [u.word(x + 0x20) for x in e.reach(op) if u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0]

sc = e.script(full['Match_Card_Game.ai'])
if any(u.obj_class(op) == 'OpSetValue' and lits(op) == [51] and keys(op) == [ACH] for op in sc.ops):
    print('monkey match: round completion awards already present')
    sys.exit(0)
alex = e.script(full['Player_Alex.ai'])
award = [op for op in alex.ops if u.obj_class(op) == 'OpSetValue' and lits(op) == [43] and keys(op) == [ACH]]
assert len(award) == 1, len(award)
sites = [pc for pc, op in enumerate(sc.ops)
         if u.obj_class(op) == 'OpSetValue' and lits(op) == [1] and keys(op) in ([GOAL_COMPLETE], [GOAL_FAILED])]
assert len(sites) == 5, sites
assert sum(keys(sc.ops[pc]) == [GOAL_COMPLETE] for pc in sites) == 2, sites
assert sum(keys(sc.ops[pc]) == [GOAL_FAILED] for pc in sites) == 3, sites
for pc in sites:
    o = e.op(award[0]); e.const(o, 51)
    e.insert(sc, pc + 1, [o])
e.save(f); print('monkey match: round completion awards at', sites)
