"""build_freecam.py OUT_DIR: the debug camera (Debug Mode, both triggers held and A) flies and turns as fast at every frame rate.
The one that flies is FlyaroundCamController.ai in global; the CameraController.ai of the levels has the same code but never gets to it. It moved a fixed way per frame:
45 feet a second at 60 fps, 182 at 240. Every amount goes through "math scratch" (up and down on the PlayStation: "math scratch 2"), so that is multiplied by the frame time
as the last step before it is used (frametime.py; System.Frame Rate Scale is 1 at 60 fps)."""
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
e.save(p); print('global: debug camera')
