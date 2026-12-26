"""Script lines that do a fixed amount every frame, times the frame time (docs/PHYSICS-NOTES.md). System.Frame Rate Scale = frame time * 60, so 60 fps stays as it was."""
import igs
from igs import Ref
KEY, NOW = igs.ihash('System.Frame Rate Scale'), 0x946e72c8      # (the clock)


def variables(e, sc): return {e.u.tstr[e.u.word(v + 0x2c)]: v for v in sc.vars.values()}
def rhs(e, op): return next(p for o in range(0x28, e.u.osize(op), 4) for p in [e.u.ptr(op + o)] if p in e.u.objects and e.u.obj_class(p) == 'ValueRHSVariant')


def scale(e, want=KEY):
    """a value [System.Frame Rate Scale] (or of another global variable: want); a level that never uses it has the clock to copy from"""
    u = e.u
    for key in (KEY, NOW):
        if key not in u.ext_keys: continue
        k = u.ext_keys.index(key) | 0x80000000
        for x in sorted(u.objects):
            li = u.list_info(x) if u.obj_class(x) == 'RHSValueStack' else None
            if li and li[1] == 1 and li[2] == 4 and u.word(li[0]) == k: return e.clone(x, ext={key: want} if key != want else None)
    raise SystemExit('frametime: no value to copy')


def times(e, left):
    """a new right side: left * frame time. left: a value of this level (it is copied)"""
    u = e.u; m = next(x for x in sorted(u.objects) if u.obj_class(x) == 'ValueRHSVariant' and u.word(x + 0xc) == 2 and u.ptr(x + 0x10) in u.objects)
    new = e.clone(m); e.poke((new, 8), e.clone(left)); e.poke((new, 0x10), scale(e)); return new


def plain(e, op, side=8):
    """the value on one side of an op's right side; for side 8 there must be nothing else"""
    r = rhs(e, op)
    if side == 8 and e.u.word(r + 0xc) != 0xffffffff: raise SystemExit('frametime: more than one value')
    return e.u.ptr(r + side)


def per_frame(e, op):
    """an op of the level with one plain value on the right (OpDisplace: its strength): times the frame time"""
    r = rhs(e, op); new = times(e, plain(e, op)); e.poke(op + next(o for o in range(0x28, e.u.osize(op), 4) if e.u.ptr(op + o) == r), new)


def again(e, op, left):
    """a copy of the OpSetValue op that sets the same variable to left * frame time"""
    if e.u.obj_class(op) != 'OpSetValue': raise SystemExit('frametime: ' + e.u.obj_class(op))
    o = e.op(op); e.poke((o.ref, 0x28), times(e, left)); return o
