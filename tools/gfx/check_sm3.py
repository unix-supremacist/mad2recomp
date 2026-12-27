#!/usr/bin/env python3
"""check_sm3.py [FILE.h | FILE.bin | FOLDER ...]: do shader model 2/3 programs keep to the rules of Microsoft's Direct3D 9?

DXVK (Linux, Android, Proton) takes any length and any register use; the Direct3D 9 of Windows does not: on 2026-12-27 two of our picture shaders were longer than the 512 slots every graphics
card must have, the first refused one took all later ones with it, and the world stayed black. .h = arrays "static const unsigned NAME[] = {...}" as tools/gfx/build.sh writes them; .bin = a
program as MAD2_DUMP_SHADERS writes it. Exit code 1 when a rule is broken. Rules: learn.microsoft.com, "ps_3_0 instructions" (slots), "ps_3_0 registers" (read ports), "output color register"."""
import collections, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shaderdis import OPS, RT
SLOTS = {'texldl': 2, 'texldd': 3, 'nrm': 3, 'pow': 3, 'sincos': 8, 'lrp': 2, 'dp2add': 2, 'crs': 2, 'dsx': 2, 'dsy': 2, 'if': 3, 'ifc': 3, 'breakc': 3, 'rep': 3, 'endrep': 2, 'loop': 3, 'endloop': 2, 'texkill': 2,
         'm4x4': 4, 'm4x3': 3, 'm3x3': 3, 'dcl': 0, 'def': 0, 'defi': 0, 'defb': 0}
NO_DST = {'if', 'ifc', 'else', 'endif', 'rep', 'endrep', 'loop', 'endloop', 'break', 'breakc', 'texkill'}
SCALAR = {'rcp', 'rsq', 'exp', 'log', 'pow'}
def typ(t): return RT.get((t >> 28) & 7 | (t >> 8) & 0x18, '?')
def used(op, k, sw, mask):
    """components a source with swizzle sw really gives to this instruction"""
    want = {'dp3': 7, 'dp4': 15, 'nrm': 7, 'crs': 7}.get(op, mask)
    if op in SCALAR or op == 'sincos': want = 1
    if op in ('texld', 'texldl', 'texldd'): want = 15 if op == 'texldl' and k == 0 else 3 if k != 1 else 0
    if op == 'dp2add': want = 3 if k < 2 else 1
    if op in ('ifc', 'breakc'): want = 1
    return {sw >> 2 * i & 3 for i in range(4) if want >> i & 1}
def check(w):
    bad, i, slots, n_ins, depth, dcl, have = [], 1, 0, 0, 0, set(), collections.defaultdict(set)
    ps, major = w[0] >> 16 == 0xffff, w[0] >> 8 & 255
    if w[0] >> 16 not in (0xffff, 0xfffe): return ['not a shader'], 0, 0
    while i < len(w) and w[i] != 0xffff:
        t = w[i]; op = t & 0xffff
        if op == 0xfffe: i += 1 + (t >> 16 & 0x7fff); continue
        n = t >> 24 & 15; a = w[i + 1:i + 1 + n]; name = OPS.get(op, 'op%d' % op); i += 1 + n
        if name == 'dcl': dcl.add((typ(a[1]), a[1] & 0x7ff)); continue
        if name in ('def', 'defi', 'defb'): continue
        n_ins += 1; slots += SLOTS.get(name, 1); at = '%d %s' % (n_ins, name)
        src = a if name in NO_DST else a[1:]; dst = None if name in NO_DST or not a else a[0]; mask = (dst >> 16) & 15 if dst is not None else 15
        rel = [k for k, x in enumerate(src) if x & 0x2000]
        if rel and major >= 2: src = [x for k, x in enumerate(src) if k - 1 not in rel]         # the address register follows the source it belongs to
        ports = collections.defaultdict(set)
        for k, x in enumerate(src):
            ty, nr, sw = typ(x), x & 0x7ff, x >> 16 & 255; ports[ty].add(nr)
            if ty == 'r' and not depth and not used(name, k, sw, mask) <= have[nr]: bad.append(f'{at}: r{nr} is read before it was written ({"".join("xyzw"[c] for c in sorted(used(name, k, sw, mask) - have[nr]))})')
            if ty in ('v', 's') and major == 3 and (ty, nr) not in dcl: bad.append(f'{at}: {ty}{nr} is not declared')
            if name in SCALAR and len({sw >> 2 * c & 3 for c in range(4)}) != 1: bad.append(f'{at}: needs one component')
            if (x >> 24 & 15) not in (0, 1) and major < 3: bad.append(f'{at}: source modifier')
        for ty, most in (('c', 1), ('v', 1), ('r', 3)):
            if len(ports[ty]) > most: bad.append(f'{at}: reads {len(ports[ty])} different {ty} registers, {most} allowed')
        if depth and ps and name in ('texld', 'dsx', 'dsy'): bad.append(f'{at}: inside a branch')
        if name in ('if', 'ifc', 'rep', 'loop'): depth += 1
        if name in ('endif', 'endrep', 'endloop'): depth -= 1
        if dst is not None:
            ty, nr = typ(dst), dst & 0x7ff
            if ty == 'r': have[nr] |= {c for c in range(4) if mask >> c & 1}
            if ty == 'r' and nr > 31 or ty == 'r' and major == 2 and nr > 11: bad.append(f'{at}: r{nr}')
            if ty in ('oC', 'oDepth') and depth: bad.append(f'{at}: output inside a branch')
            if ty in ('oC', 'oDepth') and dst >> 20 & 1: bad.append(f'{at}: _sat on an output')
            if name == 'nrm' and mask not in (7, 15) or name == 'crs' and mask > 7 or name == 'sincos' and mask > 3: bad.append(f'{at}: write mask')
    most = (512 if ps else 512) if major == 3 else 96 if ps else 256
    if slots > most: bad.insert(0, f'{slots} slots, only {most} are sure')
    return bad, n_ins, slots
def programs(p):
    if os.path.isdir(p):
        for f in sorted(os.listdir(p)):
            if f.endswith('.bin'): yield from programs(os.path.join(p, f))
    elif p.endswith('.h'):
        for m in re.finditer(r'static const unsigned (\w+)\[\] = \{(.*?)\};', open(p, encoding='latin1').read(), re.S): yield m[1], [int(x, 16) for x in re.findall(r'0x[0-9a-f]+', m[2])]
    else: b = open(p, 'rb').read(); yield os.path.basename(p), struct.unpack('<%dI' % (len(b) // 4), b)
if __name__ == '__main__':
    R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../source/runtime/'); quiet = '-q' in sys.argv; args = [a for a in sys.argv[1:] if a != '-q']; rc = 0; total = 0
    for p in args or [R + 'native_gfx_shaders.h', R + 'native_fx_shaders.h']:
        for name, w in programs(p):
            bad, n, s = check(w); total += 1; rc |= bool(bad)
            if bad or not quiet: print(f'{name}: {n} instructions, {s} slots' + (': ' + '; '.join(bad[:4]) + (f' ... {len(bad)} in all' if len(bad) > 4 else '') if bad else ''))
    print(f'{total} programs, {"RULES BROKEN" if rc else "all keep to the rules"}'); sys.exit(rc)
