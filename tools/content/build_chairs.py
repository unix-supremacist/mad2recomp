"""build_chairs.py BASE_DIR OUT_DIR: Musical Chairs hangs the sign of the button to press over each chair, as on the consoles.

RoP_Chairs_Master.ai picks the signs by platform (0 = 360, 3 = Wii, 1 and 4 = PlayStation) and has no case for 2 = PC, so the PC spawns nothing although
all four Xbox signs are in the level. The first test becomes `== 2`. The recomp changes the letters to the controller's (native_icons.h)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit      # noqa: E402
B, O = sys.argv[1:3]
for lv in ('RoP_MusicalChairs', 'RitesOfPassage'):
    e = Edit(f'{B}/{lv}.level.bld'); u = e.u
    m = e.script('C:/TFB/Content/Levels/RitesOfPassage/scripts/RoP_Chairs_Master.ai')
    first = min(e.pcs(m, 'OpSetReference', e.one('ActorInfo', 'Button 1 360')))
    pc = max(k for k in range(first) if u.obj_class(m.ops[k]) == 'OpCheckValue')
    lit = [x for x in e.reach(m.ops[pc]) if not e.shared(x) and u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0]
    assert len(lit) == 1 and u.word(lit[0] + 0x20) == 0 and first - pc <= 3, (lv, pc, first, lit)
    # the number object is shared by many script lines: point this test at a 2 that is already there (one pointer, no rebuild)
    var = [x for x in e.reach(m.ops[pc]) if u.obj_class(x) == 'ValueRHSVariant' and u.ptr(x + 8) == lit[0]]; assert len(var) == 1, var
    k = [k for k in range(4, u.osize(m.ops[pc]), 4) if u.ptr(m.ops[pc] + k) == var[0]]; assert len(k) == 1, k
    two = next(x for x in sorted(u.objects) if u.obj_class(x) == 'ValueRHSVariant' and (t := u.ptr(x + 8)) and t in u.objects and u.obj_class(t) == 'RHSValueStack'
               and all(u.word(t + n) == (2 if n == 0x20 else u.word(lit[0] + n)) for n in (8, 0x1c, 0x20)) and u.word(x + 0x10) == u.word(var[0] + 0x10))
    d = bytearray(open(f'{B}/{lv}.level.bld', 'rb').read()); a = m.ops[pc] + k[0]
    d[a:a + 4] = (u.word(a) + two - var[0]).to_bytes(4, 'little');
    for x, n in ((var[0], -1), (two, 1)): d[x + 4:x + 8] = (u.word(x + 4) + n).to_bytes(4, 'little')      # +4 = reference count
    open(f'{O}/{lv}.level.bld', 'wb').write(d); print(lv, 'platform test at pc', pc, hex(var[0]), '->', hex(two))
