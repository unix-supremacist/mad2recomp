#!/usr/bin/env python3
"""check_scopes.py BEFORE.bld AFTER.bld: script lines in AFTER that use a variable or a line of ANOTHER script, which BEFORE did not have.
The engine takes such a variable by its number from the wrong actor: it reads or writes somewhere (crash in ScriptInfoLib 4a01c1e0). It happens when a line is copied from one script into
another; easy to overlook in a direction (bearing), which also holds the place it is measured from (RHSValueStack +0x18). Exit code 1 if there are any."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import igs                      # noqa: E402
from igs import rc              # noqa: E402

def strangers(path):
    e = igs.Edit(path); u = e.u; find = u.find; out = {}; old = rc.CL; rc.CL = ''; scripts = []
    for si in find('ScriptInfo'):
        u.find = lambda c, n=None, si=si: [si] if c == 'ScriptInfo' else find(c, n)
        try: scripts.append((u.name(si) or '?', rc.Script(u, 'x')))
        except BaseException: pass
    u.find = find; rc.CL = old; home = {}
    for i, (_, sc) in enumerate(scripts):
        for x in list(sc.vars.values()) + list(sc.ops): home.setdefault(x, set()).add(i)
    for i, (n, sc) in enumerate(scripts):
        mine = set(sc.ops)
        for pc, o in enumerate(sc.ops):
            seen = {o}; todo = [o]
            while todo:
                x = todo.pop(); near = [u.ptr(x + k) for k in range(4, u.osize(x), 4)]; li = u.list_info(x)
                if li and li[2] == 4: near += [u.ptr(li[0] + 4 * j) for j in range(li[1])]
                for t in near:
                    if not t or t not in u.objects or t in seen: continue
                    seen.add(t); c = u.obj_class(t)
                    if t in home:
                        if i not in home[t]: out.setdefault((n.split('/')[-1], u.obj_class(o), c, u.tstr[u.word(t + 0x2c)] if c == 'OpCreateVariable' else ''), []).append(pc)
                    elif c.endswith(('Stack', 'Variant', 'List')): todo.append(t)
    return out

if __name__ == '__main__':
    a, b = (strangers(p) for p in sys.argv[1:3]); bad = {k: v for k, v in b.items() if len(v) > len(a.get(k, []))}
    print(os.path.basename(sys.argv[2]), 'before', sum(map(len, a.values())), 'after', sum(map(len, b.values())), '' if not bad else 'NEW:')
    for k, v in bad.items(): print('   ', *k, 'lines', v[:6])
    sys.exit(1 if bad else 0)
