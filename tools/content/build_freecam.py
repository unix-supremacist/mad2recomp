"""build_freecam.py BASE_DIR OUT_DIR LEVEL...: the camera of the debug mode (both triggers held and A) flies as fast at every frame rate.
CameraController.ai, the same in all levels, moved it a fixed way per frame: four times as fast at 240 fps as at 60. System.Frame Rate Scale is 1 at 60 fps (frametime.py)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import frametime as ft                        # noqa: E402
from igs import Edit                          # noqa: E402
B, O = sys.argv[1:3]
for l in sys.argv[3:]:
    out = f'{O}/{l}.level.bld'; e = Edit(out if os.path.exists(out) else f'{B}/{l}.level.bld'); u = e.u
    s = [a for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/CameraController.ai')]
    if not s: print(l + ': no free camera'); continue
    sc = e.script(u.name(s[0])); ops = sc.ops; at = [pc for pc in range(len(ops)) if u.obj_class(ops[pc]) == 'OpDisplace']; assert len(at) == 8, (l, at)
    scratch = ft.variables(e, sc)['math scratch']; f = at[1] - 128           # 0: the numbers of the original level
    assert [x - f for x in at[1:]] == [128, 132, 140, 142, 143, 145, 146], (l, at)
    sets = lambda pc: u.obj_class(ops[pc]) == 'OpSetValue' and scratch in e.reach(u.ptr(ops[pc] + 0x24)); assert all(sets(pc + f) for pc in (114, 122, 126, 130, 135, 139)), l
    now = ft.plain(e, ops[115 + f], 0x10); assert scratch in e.reach(now) | {now}, l                                  # the value "math scratch"
    again = lambda left: ft.again(e, ops[126 + f], left)
    for pc in (115, 123, 128, 132, 140): e.insert(sc, pc + f, [again(now)])      # turning: stick * n; flying: stick * stick * 4
    for pc in (142, 145): ft.per_frame(e, ops[pc + f])                                                                # up and down, by 1
    for pc in (143, 146):                                                                                             # and 3 * how far the trigger is pulled
        r = ft.rhs(e, ops[pc + f]); e.insert(sc, pc + f, [again(ft.plain(e, ops[pc + f], 0x10))]); new = e.clone(r); e.poke((new, 0x10), e.clone(now))
        e.poke(ops[pc + f] + next(o for o in range(0x28, u.osize(ops[pc + f]), 4) if u.ptr(ops[pc + f] + o) == r), new)
    e.save(out); print(l + ': free camera')
