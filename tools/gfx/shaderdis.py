#!/usr/bin/env python3
"""shaderdis.py FILE.bin ...: Direct3D 9 bytecode (MAD2_DUMP_SHADERS=dir) as text, with the constant names of its CTAB."""
import struct, sys
OPS = {1: 'mov', 2: 'add', 3: 'sub', 4: 'mad', 5: 'mul', 6: 'rcp', 7: 'rsq', 8: 'dp3', 9: 'dp4', 10: 'min', 11: 'max', 12: 'slt', 13: 'sge', 14: 'exp', 15: 'log', 18: 'lrp', 19: 'frc', 20: 'm4x4', 21: 'm4x3', 23: 'm3x3',
       31: 'dcl', 32: 'pow', 33: 'crs', 35: 'abs', 36: 'nrm', 37: 'sincos', 38: 'rep', 39: 'endrep', 40: 'if', 41: 'ifc', 42: 'else', 43: 'endif', 44: 'break', 45: 'breakc', 46: 'mova', 27: 'loop', 29: 'endloop', 65: 'texkill', 66: 'texld', 81: 'def',
       47: 'defb', 48: 'defi', 88: 'cmp', 90: 'dp2add', 91: 'dsx', 92: 'dsy', 93: 'texldd', 95: 'texldl', 94: 'setp'}
RT = {0: 'r', 1: 'v', 2: 'c', 3: 'a', 4: 'oR', 5: 'oD', 6: 'o', 7: 'i', 8: 'oC', 9: 'oDepth', 10: 's', 14: 'b', 15: 'aL', 17: 'vMisc', 19: 'p'}
def reg(t, dst):
    ty = (t >> 28) & 7 | (t >> 8) & 0x18; n = f"{RT.get(ty, '?%d_' % ty)}{t & 0x7ff}"
    if t & 0x2000: n += '[a0]'
    if dst: m = (t >> 16) & 15; return n + ('' if m == 15 else '.' + ''.join('xyzw'[i] for i in range(4) if m >> i & 1)) + ('_sat' if t >> 20 & 1 else '')
    sw = (t >> 16) & 255; w = ''.join('xyzw'[sw >> 2 * i & 3] for i in range(4)); w = '' if w == 'xyzw' else '.' + (w[0] if len(set(w)) == 1 else w)
    mod = (t >> 24) & 15; r = n + w
    return {0: r, 1: '-' + r, 11: f'|{r}|', 12: f'-|{r}|'}.get(mod, f'mod{mod}({r})')
def dis(b):
    w = struct.unpack(f'<{len(b) // 4}I', b); out = [f"{'ps' if w[0] >> 16 == 0xffff else 'vs'}_{w[0] >> 8 & 255}_{w[0] & 255}"]; i = 1
    while i < len(w) and w[i] != 0xffff:
        t = w[i]; op = t & 0xffff
        if op == 0xfffe:
            n = t >> 16 & 0x7fff; body = struct.pack(f'<{n}I', *w[i + 1:i + 1 + n])
            if body[:4] == b'CTAB':
                c = body[4:]; cnt, off = struct.unpack_from('<II', c, 12)
                for k in range(cnt):
                    nm, st, idx, num = struct.unpack_from('<IHHH', c, off + 20 * k); s = c[nm:c.index(b'\0', nm)].decode(); out.append(f"// {'bics'[st]}{idx}{'..+%d' % num if num > 1 else ''} {s}")
            i += 1 + n; continue
        n = t >> 24 & 15; a = w[i + 1:i + 1 + n]; name = OPS.get(op, f'op{op}')
        if op == 48: out.append(f"defi {reg(a[0], 1)} " + ' '.join(str(x) for x in a[1:]))
        elif op == 81: out.append(f"def {reg(a[0], 1)} " + ' '.join('%.7g' % struct.unpack('<f', struct.pack('<I', x))[0] for x in a[1:]))
        elif op == 31: out.append(f"dcl usage{a[0] & 31}.{a[0] >> 16 & 15} tex{a[0] >> 27 & 15} {reg(a[1], 1)}")
        else: out.append(name + ('_cmp%d' % (t >> 16 & 7) if op in (41, 45, 94) else '') + ' ' + ', '.join(reg(x, k == 0 and op not in (38, 40, 41, 45)) for k, x in enumerate(a)))
        i += 1 + n
    return '\n'.join(out)
if __name__ == '__main__':
    for f in sys.argv[1:]: print(f'=== {f}'); print(dis(open(f, 'rb').read()))
