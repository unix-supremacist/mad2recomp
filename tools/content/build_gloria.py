"""build_gloria.py BASE_DIR OUT_DIR [check]: Wooing Gloria starts at the checkpoint that was chosen (Restart with Checkpoint Select, the title's level select).
startup.ai kept start_point as "Save Point" and set it to 0 in its StartUp, and its first behaviour then asked start_point > 0: never true, so the level always began where the story was.
check: stop if the finished level does not have it (a later step once copied the base file over it)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, ext_words, is_const      # noqa: E402
B, O = sys.argv[1:3]; p = f'{O}/Wooing_Gloria.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/Wooing_Gloria.level.bld'); u = e.u
sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/startup.ai'))); ops = sc.ops; save = e.one('ValueInfo', 'Save Point'); cls = lambda pc: u.obj_class(ops[pc])
keep = [pc for pc in e.pcs(sc, 'OpSetValue', save) if ext_words(e, ops[pc])]; assert len(keep) == 2 and all(cls(pc - 1) == 'OpCheckValue' and ext_words(e, ops[pc - 1]) == ext_words(e, ops[pc]) for pc in keep), keep
first, then = keep; clear = first + 1
if sys.argv[3:] == ['check']:
    if is_const(e, u.ptr(ops[clear] + 0x28), 0) or cls(then + 1) != 'OpSetValue': raise SystemExit('Wooing_Gloria: the finished level has lost the checkpoints (build_gloria.py)')
    print('Wooing Gloria: checkpoints are in the finished level'); sys.exit()
assert cls(clear) == 'OpSetValue' and is_const(e, u.ptr(ops[clear] + 0x28), 0) and ext_words(e, ops[clear]) == ext_words(e, ops[first]) and cls(then + 1) == 'OpSetBehavior'
e.poke(ops[clear] + 0x28, u.ptr(ops[first] + 0x28))      # start_point = start_point
e.insert(sc, then + 1, [e.op(ops[clear])])               # and here = 0
e.save(p); print('Wooing Gloria: checkpoints')
