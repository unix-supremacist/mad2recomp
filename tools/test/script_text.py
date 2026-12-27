"""script_text.py FILE.level.bld [SCRIPT.ai [FROM [TO]]] [-o FOLDER]: the scripts of a level as text, one line an op, with everything an op names.

  12  IF [Actor:Gloria PositionMeasurement.distance] <= 5   else 20
  $x a variable of the script, Class:name an object of the level, Class.name a field of the engine, G:name an object of global.bld (WORK or the level's folder has global.level.bld).
Without SCRIPT.ai: all of them (-o: a file each). The field names are in script_fields.json (hash -> name, found by hashing the engine's own strings)."""
import json, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'content'))
from igs import Edit, Level, glob_key      # noqa: E402
from igzappend import top_list      # noqa: E402
HERE = os.path.dirname(os.path.abspath(__file__))
FIELDS = {int(k, 16): v for k, v in json.load(open(os.path.join(HERE, 'script_fields.json'))).items()}
REL = {0: '<=', 1: '==', 2: '>=', 3: '<', 4: '>', 5: '!='}; MATH = {0: '+', 1: '-', 2: '*', 3: '/', 4: '%'}


def globals_of(path):
    for d in (os.environ.get('WORK'), os.path.dirname(os.path.abspath(path))):
        p = d and os.path.join(d, 'global.level.bld')
        if p and os.path.exists(p):
            G = Level(p); short = lambda n: str(n).split('/')[-1]
            return {glob_key(i): 'G:' + (short(G.name(a)) if a in G.objects else '#%d' % i) for i, a in enumerate(top_list(G))}
    return {}


class Text:
    def __init__(self, path, names=None):
        self.e = Edit(path); self.u = self.e.u; self.G = globals_of(path) if names is None else names; self.vars = {}

    def key(self, w):
        k = self.u.ext_keys[w & 0xffffff]; return self.G.get(k) or FIELDS.get(k) or '#%08x' % k

    def thing(self, a):
        """a named object, a variable or an expression"""
        u = self.u; c = u.obj_class(a)
        if a in self.vars: return '$' + self.vars[a]
        if c in ('OpCreateVariable',): return '$' + str(u.tstr[u.word(a + 0x2c)])
        n = u.name(a)
        if n and not c.startswith('Op'): return c.replace('Info', '') + ':' + str(n).split('/')[-1]
        if c == 'ValueRHSVariant':
            l, o, r = u.ptr(a + 8), u.word(a + 0xc), u.ptr(a + 0x10); s = self.thing(l) if l in u.objects else '?'
            return s if o == 0xffffffff or r not in u.objects else '(%s %s %s)' % (s, MATH.get(o, 'op%d' % o), self.thing(r))
        if c == 'RHSValueStack' and u.word(a + 8) == 0:
            v = u.word(a + 0x20); f = struct.unpack('<f', struct.pack('<I', v))[0]; i = v - (1 << 32) if v >> 31 else v
            return str(i) if abs(i) < 1 << 20 else '%.6g' % f if 1e-7 < abs(f) < 1e9 else hex(v)
        if c.endswith('Stack'):
            li = u.list_info(a); L = []
            for i in range(li[1]) if li else ():
                w = u.word(li[0] + 4 * i); p = u.ptr(li[0] + 4 * i)
                L.append(self.key(w) if w >> 31 else self.thing(p) if p in u.objects else '?%x' % w)
            s = '[' + ' '.join(L) + ']'
            for o in range(0x18, u.osize(a), 4):      # where a direction or a distance is measured from
                p = u.ptr(a + o)
                if p in u.objects and u.obj_class(p).endswith('Stack') and u.word(a + o): s += ' from ' + self.thing(p)
            return s
        if c.startswith('Op'): return '{%s}' % c[2:]
        return c

    def line(self, sc, pc):
        u = self.u; o = sc.ops[pc]; c = u.obj_class(o); L = []
        for off in range(0x24, u.osize(o), 4):
            w = u.word(o + off); p = u.ptr(o + off)
            if w and p in u.objects and p != o: L.append((off, self.thing(p)))
        g = {k: v for k, v in L}; br = sc.br(pc); to = '' if br in (None, pc + 1) or br > len(sc.ops) + 1 else str(br)
        if c == 'OpCheckValue': s = 'IF %s %s %s' % (g.get(0x28), REL.get(u.word(o + 0x2c), '?'), g.get(0x30)); to = to and '   else ' + to
        elif c == 'OpSetValue': s = '%s = %s' % (g.get(0x24), g.get(0x28))
        elif c == 'OpFindVariable': s = 'FIND %s %r of %s' % (u.tstr[u.word(o + 0x2c)], u.tstr[u.word(o + 0x30)], g.get(0x34)); to = to and '   none: ' + to
        elif c == 'OpFlow': s = 'GOTO ' + (to or str(pc + 1)); to = ''
        else: s = '%s %s' % (c[2:], '  '.join('%x:%s' % x for x in L)); small = ['%x=%d' % (x, u.word(o + x)) for x in range(0x24, u.osize(o), 4) if x not in g and 0 < u.word(o + x) < 0x8000 and u.word(o + x) not in (br,)]; s += '  (%s)' % ' '.join(small) if small else ''; to = to and '   -> ' + to
        return s + to

    def script(self, name):
        u = self.u; sc = self.e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith(name))); self.vars = {v: str(u.tstr[u.word(v + 0x2c)]) for v in sc.vars.values()}
        return sc, ['%4d  %s' % (pc, self.line(sc, pc)) for pc in range(len(sc.ops))]


if __name__ == '__main__':
    a = sys.argv[1:]; out = None
    if '-o' in a: i = a.index('-o'); out = a[i + 1]; del a[i:i + 2]
    t = Text(a[0])
    if len(a) > 1:
        sc, L = t.script(a[1]); print('\n'.join(L[int(a[2]) if len(a) > 2 else 0:int(a[3]) if len(a) > 3 else None]))
    else:
        for n in sorted({t.u.name(x) for x in t.u.find('ScriptInfo')} - {None}):
            try: sc, L = t.script(n)
            except (Exception, SystemExit) as x: L = ['(%r)' % x]
            if out: os.makedirs(out, exist_ok=True); open(os.path.join(out, n.split('/')[-1] + '.txt'), 'w').write('\n'.join(L) + '\n')
            else: print('====', n); print('\n'.join(L))
