"""Script lines that do a fixed amount every frame, times the frame time (docs/PHYSICS-NOTES.md). System.Frame Rate Scale = frame time * 60, so 60 fps stays as it was."""
import struct, igs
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


class Scaler:
    """Scale fixed-per-frame script arithmetic by System.Frame Rate Scale without changing the 60 fps result.
    Every transformation copies or creates new stacks/ops: it never edits a shared child object. A scratch variable
    holds the time-scaled delta (x * (1-k) * scale for multiplications, amount * scale for additions and IncValue/DecValue)."""
    NO_OP, ADD, MINUS, MULT = 0xffffffff, 0, 1, 2

    def __init__(self, e):
        self.e = e; self.u = e.u; self._scale = None; self._one = None
        self._var_tpl = {}; self._templates = {}; self._rhs_map = None; self._rhs_shape = {}
        self._donors = None; self._set_tpl = None; self._scratch = {}

    # ---- stack/value lookup
    def scale_ref(self):
        if self._scale is None: self._scale = scale(self.e)
        return self._scale

    def copy(self, x): return x if isinstance(x, Ref) else self.e.clone(x)

    def stack_elems(self, x):
        u = self.u; li = u.list_info(x)
        if not li: return None
        arr, cnt, _, _ = li; out = []
        for j in range(cnt):
            loc = arr + 4 * j; w = u.word(loc); p = u.ptr(loc)
            if p and p in u.objects: out.append(('o', p))
            elif w >> 31: out.append(('x', u.ext_keys[w & 0xffffff] if (w & 0xffffff) < len(u.ext_keys) else w))
            else: out.append(('w', w))
        return out

    def stack_sig(self, x):
        u = self.u
        if not x or x not in u.objects: return None
        li = u.list_info(x); vals = []
        if li:
            vals = self.stack_elems(x)
        elif u.obj_class(x) == 'RHSValueStack' and u.word(x + 8) == 0:
            vals.append(('lit', u.word(x + 0x1c), u.word(x + 0x20)))
        else:
            vals.append(('raw', tuple(u.word(x + o) for o in range(8, u.osize(x), 4))))
        p18 = u.ptr(x + 0x18) if u.osize(x) > 0x18 else 0
        return (u.word(x + 8), u.word(x + 0xc), u.word(x + 0x10), p18, tuple(vals))

    def stack_shape(self, x):
        u = self.u; elems = self.stack_elems(x)
        if elems is None: return None
        shape = tuple('o' if k == 'o' else 'x' if k == 'x' else ('w', v) for k, v in elems)
        p18 = u.ptr(x + 0x18) if u.osize(x) > 0x18 else 0
        return (u.word(x + 8), u.word(x + 0xc), u.word(x + 0x10), bool(p18), shape)

    def rhs_for_lhs(self, lhs):
        """a RHSValueStack for the same target as the LHS ValueStack (for OpIncValue / OpDecValue -> OpSetValue)"""
        if self._rhs_map is None:
            self._rhs_map = {}; u = self.u
            for x in sorted(u.objects):
                if u.obj_class(x) != 'RHSValueStack': continue
                sig = self.stack_sig(x)
                if sig is not None: self._rhs_map.setdefault(sig, x)
                sh = self.stack_shape(x)
                if sh is not None: self._rhs_shape.setdefault(sh, []).append(x)
        u, e = self.u, self.e; sig = self.stack_sig(lhs)
        if sig in self._rhs_map:
            tpl = self._rhs_map[sig]; repl = {}
            for k, v in (self.stack_elems(tpl) or []):
                if k == 'o': repl[v] = v
            if u.osize(tpl) > 0x18:
                p = u.ptr(tpl + 0x18)
                if p and p in u.objects: repl[p] = p
            return e.clone(tpl, repl=repl or None)
        sh = self.stack_shape(lhs)
        if not sh or sh not in self._rhs_shape:
            raise SystemExit('frametime: no RHS stack for ' + u.describe(lhs) + ' sig ' + str(sig))
        target = self.stack_elems(lhs); p18 = u.ptr(lhs + 0x18) if u.osize(lhs) > 0x18 else 0
        for tpl in self._rhs_shape[sh]:
            tpl_elems = self.stack_elems(tpl); repl = {}; ext = {}; ok = True
            for (k1, a), (k2, b) in zip(tpl_elems, target):
                if k1 != k2: ok = False; break
                if k1 == 'o':
                    if repl.setdefault(a, b) != b: ok = False; break
                elif k1 == 'x':
                    if ext.setdefault(a, b) != b: ok = False; break
            if not ok: continue
            if p18:
                tp = u.ptr(tpl + 0x18)
                if not (tp and tp in u.objects): continue
                if repl.setdefault(tp, p18) != p18: continue
            return e.clone(tpl, repl=repl or None, ext=ext or None)
        raise SystemExit('frametime: no RHS stack shape for ' + u.describe(lhs) + ' sig ' + str(sig))

    def var_stack(self, cls, var):
        key = (cls, id(var.job), var.src) if isinstance(var, Ref) else (cls, var)
        if key not in self._var_tpl:
            u, e = self.u, self.e; tpl = None
            for x in sorted(u.objects):
                if u.obj_class(x) != cls: continue
                li = u.list_info(x)
                if not li or li[1] != 1 or li[2] != 4: continue
                p = u.ptr(li[0])
                if p and p in u.objects and u.obj_class(p) == 'OpCreateVariable' and u.osize(x) > 0x18 and u.word(x + 0x18) == 0:
                    tpl = x; break
            if tpl is None: raise SystemExit('frametime: no variable stack template ' + cls)
            old = u.ptr(u.list_info(tpl)[0])
            self._var_tpl[key] = e.clone(tpl, repl={old: var})
        return self._var_tpl[key]

    def var_lhs(self, var): return self.var_stack('ValueStack', var)
    def var_rhs(self, var): return self.var_stack('RHSValueStack', var)

    def set_template(self):
        if self._set_tpl is None:
            u = self.u
            for x in sorted(u.objects):
                if u.obj_class(x) == 'OpSetValue':
                    l, r = u.ptr(x + 0x24), u.ptr(x + 0x28)
                    if l and l in u.objects and r and r in u.objects and u.obj_class(l) == 'ValueStack' and u.obj_class(r) == 'ValueRHSVariant':
                        self._set_tpl = x; break
            if self._set_tpl is None: raise SystemExit('frametime: no SetValue template')
        return self._set_tpl

    def make_set(self, lhs, rhs):
        t = self.set_template(); u = self.u
        return self.e.op(t, repl={u.ptr(t + 0x24): lhs, u.ptr(t + 0x28): rhs})

    def variant(self, op, left, right=None):
        u, e = self.u, self.e
        if op not in self._templates:
            tpl = None
            for x in sorted(u.objects):
                if u.obj_class(x) != 'ValueRHSVariant' or u.word(x + 0xc) != op: continue
                l = u.ptr(x + 8); r = u.ptr(x + 0x10)
                if not (l and l in u.objects): continue
                if op == self.NO_OP:
                    if u.word(x + 0x10) == 0: tpl = x; break
                elif op in (self.ADD, self.MINUS, self.MULT) and r and r in u.objects and r != l:
                    tpl = x; break
            if tpl is None: raise SystemExit(f'frametime: no variant template op {op}')
            self._templates[op] = tpl
        tpl = self._templates[op]; oldl = u.ptr(tpl + 8); oldr = u.ptr(tpl + 0x10)
        repl = {oldl: left}
        if op != self.NO_OP:
            if right is None: raise SystemExit('frametime: missing right operand')
            if oldr == oldl: raise SystemExit('frametime: template shares operands')
            repl[oldr] = right
        return e.clone(tpl, repl=repl)

    def literal_value(self, x):
        u = self.u
        if not x or x not in u.objects: return None
        if u.obj_class(x) != 'RHSValueStack' or u.list_info(x) is not None or u.word(x + 8) != 0: return None
        return u.word(x + 0x20)

    def lit_is(self, x, v):
        raw = self.literal_value(x)
        if raw is None: return False
        if raw == struct_f32(v): return True
        return (raw - (1 << 32) if raw >> 31 else raw) == v

    def stack_keys(self, x):
        u = self.u; seen = set(); todo = [x]; keys = set()
        while todo:
            a = todo.pop()
            if not a or a in seen or a not in u.objects: continue
            seen.add(a); c = u.obj_class(a)
            if not (c.endswith('Stack') or c == 'ValueRHSVariant'): continue
            li = u.list_info(a)
            if li:
                arr, cnt, _, _ = li
                for j in range(cnt):
                    loc = arr + 4 * j; w = u.word(loc); p = u.ptr(loc)
                    if w >> 31 and (w & 0xffffff) < len(u.ext_keys): keys.add(u.ext_keys[w & 0xffffff])
                    if p and p in u.objects and (u.obj_class(p).endswith('Stack') or u.obj_class(p) == 'ValueRHSVariant'): todo.append(p)
            for o in range(8, u.osize(a), 4):
                loc = a + o; w = u.word(loc); p = u.ptr(loc)
                if w >> 31 and (w & 0xffffff) < len(u.ext_keys): keys.add(u.ext_keys[w & 0xffffff])
                if p and p in u.objects and (u.obj_class(p).endswith('Stack') or u.obj_class(p) == 'ValueRHSVariant'): todo.append(p)
        return keys

    def one_lit(self):
        if self._one is None:
            u, e = self.u, self.e; tpl = None
            for x in sorted(u.objects):
                if u.obj_class(x) != 'RHSValueStack' or u.list_info(x) is not None or u.word(x + 8) != 0: continue
                v = u.word(x + 0x20)
                if v > 0x100000:
                    f = struct.unpack('<f', struct.pack('<I', v))[0]
                    if 1e-5 < abs(f) < 1e5 and abs(f) != int(abs(f)):
                        tpl = x; break
            if tpl is None: raise SystemExit('frametime: no float literal template')
            r = e.clone(tpl); e.poke((r, 0x20), struct_f32(1.0)); self._one = r
        return self._one

    # ---- variables
    # OpCreateVariable +0x24/+0x28 are external keys for the contents and container type. Script numbers have the
    # same pair in every level; storing arithmetic in an object-typed variable (SoundRef, SplashSound, ...) makes
    # the typed setter treat the number as an object pointer and crashes. Scratch variables must be numbers.
    NUM_CONTENTS, NUM_CONTAINER = 0x310cf053, 0xf0185e33

    def number_var(self, v):
        u = self.u
        if not v or v not in u.objects or u.obj_class(v) != 'OpCreateVariable': return False
        try: t = (u.ext_keys[u.word(v + 0x24) & 0x7fffffff], u.ext_keys[u.word(v + 0x28) & 0x7fffffff])
        except (IndexError, KeyError): return False
        return t == (self.NUM_CONTENTS, self.NUM_CONTAINER)

    def add_var(self, sc, names):
        e, u = self.e, self.u
        if self._donors is None:
            self._donors = []
            for x in sorted(u.objects):
                if self.number_var(x):
                    try: self._donors.append((u.tstr[u.word(x + 0x2c)], x))
                    except Exception: pass
        donor = next((d for nm, d in self._donors if nm not in names), None)
        if donor is None: raise SystemExit('frametime: no donor variable')
        newvar = e.clone(donor); si = sc.si; lst = u.ptr(si + 0x24)
        if lst and lst in u.objects and u.list_info(lst):
            e.add_member(lst, newvar)
        else:
            dl = dv = None
            for si2 in u.find('ScriptInfo'):
                l2 = u.ptr(si2 + 0x24)
                if l2 and l2 in u.objects and u.obj_class(l2) == 'OpCreateVariableList':
                    li = u.list_info(l2)
                    if li and li[1] == 1:
                        v = u.ptr(li[0])
                        if v and v in u.objects and u.obj_class(v) == 'OpCreateVariable':
                            dl, dv = l2, v; break
            if dl is None: raise SystemExit('frametime: no single-variable list template')
            nl = e.clone(dl, repl={dv: newvar})
            e.app.extra_rofs.append(si + 0x24 - u.sec1)
            e.poke(si + 0x24, nl)
        return newvar

    def scratch(self, sc, reserved=()):
        key = sc.si
        if key not in self._scratch:
            e, u = self.e, self.u; vars_objs = set(sc.vars.values()); used = set(); names = set(sc.vars)
            for op in sc.ops:
                used |= e.reach(op) & vars_objs
                for x in e.reach(op):
                    if u.obj_class(x) == 'OpCreateVariable':
                        try: names.add(u.tstr[u.word(x + 0x2c)])
                        except Exception: pass
            free = [(nm, v) for nm, v in sorted(sc.vars.items()) if v not in used and nm not in reserved and self.number_var(v)]
            tmp = free[0][1] if free else self.add_var(sc, names | set(reserved))
            self._scratch[key] = tmp
        return self._scratch[key]

    # ---- selecting lines
    def setvalue_info(self, sc, pc):
        op = sc.ops[pc]; u = self.u
        if u.obj_class(op) != 'OpSetValue': return None
        rhs = u.ptr(op + 0x28)
        if not rhs or rhs not in u.objects or u.obj_class(rhs) != 'ValueRHSVariant': return None
        oc = u.word(rhs + 0xc); left = u.ptr(rhs + 8); right = u.ptr(rhs + 0x10)
        if not (left and left in u.objects and right and right in u.objects): return None
        return oc, u.ptr(op + 0x24), left, right, rhs

    def select_set(self, sc, ops=(ADD, MINUS, MULT), literal=None, target_any=None, target_all=None, target_none=None, recursive=True, variable_rhs=None):
        out = []
        for pc in range(len(sc.ops)):
            inf = self.setvalue_info(sc, pc)
            if not inf: continue
            oc, lhs, left, right, rhs = inf
            if oc not in ops: continue
            if recursive and self.stack_sig(lhs) != self.stack_sig(left): continue
            if literal is not None:
                if literal_values := (literal if isinstance(literal, (list, tuple)) else [literal]):
                    if not any(self.lit_is(right, v) for v in literal_values): continue
            if variable_rhs is True and self.literal_value(right) is not None: continue
            if variable_rhs is False and self.literal_value(right) is None: continue
            keys = self.stack_keys(lhs)
            if target_any is not None and not (keys & target_any): continue
            if target_all is not None and not (keys >= target_all): continue
            if target_none is not None and (keys & target_none): continue
            out.append(pc)
        return out

    def select_incdec(self, sc, target_any=None, which='both'):
        u = self.u; out = []
        classes = ('OpIncValue', 'OpDecValue') if which == 'both' else (('OpIncValue',) if which == 'inc' else ('OpDecValue',))
        for pc, op in enumerate(sc.ops):
            if u.obj_class(op) not in classes: continue
            lhs = u.ptr(op + 0x24)
            if not lhs or lhs not in u.objects: continue
            if target_any is not None and not (self.stack_keys(lhs) & target_any): continue
            out.append(pc)
        return out

    # ---- transformations
    def scale_mul(self, sc, pc, tmp):
        e, u = self.e, self.u; inf = self.setvalue_info(sc, pc); assert inf
        oc, lhs, left, right, rhs = inf
        assert oc == self.MULT and self.stack_sig(lhs) == self.stack_sig(left)
        raw = self.literal_value(right); assert raw is not None, (pc, 'not literal mul')
        k = struct.unpack('<f', struct.pack('<I', raw))[0]
        assert 0 < k < 5 and k != 1, (pc, k)
        c = (1 - k) if k < 1 else (k - 1)
        lit = self.copy(right); e.poke((lit, 0x20), struct_f32(c))
        var_l = self.var_lhs(tmp); var_r = self.var_rhs(tmp)
        v1 = self.variant(self.MULT, self.copy(left), lit)
        op1 = self.make_set(var_l, v1)
        v2 = self.variant(self.MULT, var_r, self.copy(self.scale_ref()))
        op2 = self.make_set(var_l, v2)
        nrhs = self.variant(self.MINUS if k < 1 else self.ADD, self.copy(left), self.var_rhs(tmp))
        e.poke(sc.ops[pc] + 0x28, nrhs)
        e.insert(sc, pc, [op1, op2])

    def scale_add(self, sc, pc, tmp):
        e = self.e; inf = self.setvalue_info(sc, pc); assert inf
        oc, lhs, left, right, rhs = inf
        assert oc in (self.ADD, self.MINUS) and self.stack_sig(lhs) == self.stack_sig(left)
        var_l = self.var_lhs(tmp); var_r = self.var_rhs(tmp)
        v = self.variant(self.MULT, self.copy(right), self.copy(self.scale_ref()))
        op1 = self.make_set(var_l, v)
        nrhs = self.variant(oc, self.copy(left), self.var_rhs(tmp))
        e.poke(sc.ops[pc] + 0x28, nrhs)
        e.insert(sc, pc, [op1])

    def scale_incdec(self, sc, pc, tmp):
        e, u = self.e, self.u; op = sc.ops[pc]; c = u.obj_class(op)
        assert c in ('OpIncValue', 'OpDecValue'), (pc, c)
        lhs = u.ptr(op + 0x24); var_l = self.var_lhs(tmp); var_r = self.var_rhs(tmp)
        v = self.variant(self.MULT, self.one_lit(), self.copy(self.scale_ref()))
        op1 = self.make_set(var_l, v)
        trhs = self.rhs_for_lhs(lhs)
        v2 = self.variant(self.ADD if c == 'OpIncValue' else self.MINUS, trhs, self.var_rhs(tmp))
        op2 = self.make_set(lhs, v2)
        e.poke(op + 0x24, var_l)
        e.insert(sc, pc, [op1, op2])

    def scale_displace(self, sc, pc, tmp, expect_expression=False):
        e, u = self.e, self.u; op = sc.ops[pc]
        assert u.obj_class(op) == 'OpDisplace', (pc, u.obj_class(op))
        field = next((o for o in range(0x24, u.osize(op), 4) if u.ptr(op + o) in u.objects and u.obj_class(u.ptr(op + o)) == 'ValueRHSVariant'), None)
        assert field is not None, pc
        r = u.ptr(op + field); oc = u.word(r + 0xc)
        if oc == self.NO_OP:
            assert not expect_expression, (pc, 'plain')
            left = u.ptr(r + 8); assert left and left in u.objects
            nv = self.variant(self.MULT, self.copy(left), self.copy(self.scale_ref()))
            e.poke(op + field, nv)
        else:
            assert expect_expression, (pc, oc)
            var_l = self.var_lhs(tmp); var_r = self.var_rhs(tmp)
            op1 = self.make_set(var_l, e.clone(r))
            v2 = self.variant(self.MULT, var_r, self.copy(self.scale_ref()))
            op2 = self.make_set(var_l, v2)
            nv = self.variant(self.NO_OP, self.var_rhs(tmp))
            e.poke(op + field, nv)
            e.insert(sc, pc, [op1, op2])


def struct_f32(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]
