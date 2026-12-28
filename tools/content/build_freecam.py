"""build_freecam.py OUT_DIR: the debug camera (Debug Mode or the cheat Free Camera, both triggers held and A) flies and turns as fast at every frame rate.
The one that flies is FlyaroundCamController.ai in global; the CameraController.ai of the levels has the same code but never gets to it. It moved a fixed way per frame:
45 feet a second at 60 fps, 182 at 240. Every amount goes through "math scratch" (up and down on the PlayStation: "math scratch 2"), so that is multiplied by the frame time
as the last step before it is used (frametime.py; System.Frame Rate Scale is 1 at 60 fps).
"Drop Player" did nothing when the camera was opened in a level's intro: opening it takes the player out of the level and remembers them, but A also skips the intro,
and the level puts its player in after that. Now a player who turns up while the camera is open is taken out and remembered too (under the same conditions as at the start),
and the view stays free when the level's own camera starts with that player."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import frametime as ft                        # noqa: E402
from igs import Edit                          # noqa: E402
p = f'{sys.argv[1]}/global.level.bld'; e = Edit(p); u = e.u
sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/FlyaroundCamController.ai'))); ops = sc.ops; var = ft.variables(e, sc); one, two = var['math scratch'], var['math scratch 2']
sets = lambda pc, v: u.obj_class(ops[pc]) == 'OpSetValue' and v in e.reach(u.ptr(ops[pc] + 0x24)); right = lambda pc: ft.plain(e, ops[pc], 0x10)
TURN, FLY, ORBIT = (287, 303, 308, 320), (328, 334, 341, 346, 362, 366), (205, 211, 238, 249, 260)      # the last line that works the amount out: looking round, flying, the camera round the player
assert len(ops) == 369 and all(sets(pc, one) for pc in TURN + FLY + ORBIT) and sets(349, two), len(ops)
a, b = right(288), right(352); assert one in e.reach(a) | {a} and two in e.reach(b) | {b}
for pc in TURN + FLY + ORBIT: e.insert(sc, pc + 1, [ft.again(e, ops[286], a)])
e.insert(sc, 350, [ft.again(e, ops[349], b)])
name = lambda pc: u.obj_class(ops[pc])
assert [name(pc) for pc in (30, 36, 38, 40, 42, 46, 57)] == ['OpSetReference', 'OpCheckReference', 'OpCheckValue', 'OpCheckValue', 'OpRemove', 'OpCheckReference', 'OpCheckValue'] and sc.br(10) == 57
def check(pc, rel, lhs=None):
    o = e.op(ops[pc]); e.words.append(((o.ref, 0x2c), rel))
    if lhs: e.words.append(((o.ref, 0x28), lhs))
    return o
SAME, NOT = 1, 5; first = e.clone(u.ptr(ops[30] + 0x28))      # the first of the players
late = [check(36, SAME), check(38, NOT), check(40, NOT), check(46, NOT, first), e.op(ops[30]), e.op(ops[42])]      # player 1's controller, not "ignore players", not paused, somebody there
for i, o in enumerate(late[:4]): o.br = ('rel', len(late) - i)
# the level's own camera starts together with its player and takes the view: note it for later (as line 27 does) and free the view again
assert name(27) == name(29) == 'OpSetReference' and name(28) == 'OpSetValue'
view = [check(46, NOT, e.clone(u.ptr(ops[27] + 0x28))), e.op(ops[27]), e.op(ops[28]), e.op(ops[29])]; view[0].br = ('rel', len(view))
e.insert(sc, 57, late + view)
# line 8: only with Debug Mode. Or with the cheat Free Camera: IF Debug Mode == 0 { IF Cheat_FreeCam <= 1 { stop } }
debug, cheat = e.one('ValueInfo', 'DEBUG_CHEATS_ENABLED'), e.one('ValueInfo', 'Cheat_FreeCam')
assert name(8) == 'OpCheckValue' and name(9) == 'OpFlowBehavior' and debug in e.reach(u.ptr(ops[8] + 0x28))
own = check(38, 0, e.clone(u.ptr(ops[8] + 0x28), {debug: cheat})); own.br = ('rel', 2); e.insert(sc, 9, [own])
e.save(p); print('global: debug camera')
