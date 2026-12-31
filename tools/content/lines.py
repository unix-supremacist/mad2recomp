"""Script lines written as text, the way tools/test/script_text.py prints them.

  L = Lines(edit, script)                        edit = igs.Edit, script = edit.script(name)
  L.insert(pc, '''                               in front of the line that is now at pc
      IF [G:Cheat_CubMagnet] >= 2 else out
      IF [SELF PositionMeasurement.distance] from [ActorInfo.players SetVariant.first] <= 50 else out
      [$cutscene state] = 5
      BEHAVIOR 89                                [the user behaviour at line 89]
      out:''')

  lines  IF a REL b else WHERE     IFREF a ==/!= b else WHERE     a = b     REF a = b     INC a     DEC a     REMOVE a     GOTO WHERE     END (over for this frame)     BEHAVIOR pc     COPY pc
  WHERE  a label of the text, or @pc (a line of the script as it was)
  a, b   [item item ..] or [..] from [..]; b also a number or (x + y), - * /
  items  $variable, a field (script_fields.json), G:name in global.bld, Class:name in the level, SELF, {pc} (what the line at pc found or made)

Nothing is made from nothing: every line is a copy of one in the level with the same shape, with the names exchanged (pointers of a file have to stand in its tables). No such line: an error that says so."""
import json, os, re, struct
from igs import Ref, Op, glob_key
HERE = os.path.dirname(os.path.abspath(__file__))
FIELDS = {v: int(k, 16) for k, v in json.load(open(os.path.join(HERE, '..', 'test', 'script_fields.json'))).items()}
REL = {'<=': 0, '==': 1, '>=': 2, '<': 3, '>': 4, '!=': 5}; MATH = {'+': 0, '-': 1, '*': 2, '/': 3}


class Lines:
    known = {}      # G:name -> key, filled by globals_from

    @classmethod
    def globals_from(cls, retail_global, index_json):
        """retail_global: the unpacked global.level.bld (names of the game's own), index_json: what build_global.py wrote (short name -> place of the new ones)"""
        from igzappend import Level, top_list
        g = Level(retail_global)
        for i, a in enumerate(top_list(g)):
            if a in g.objects and g.name(a): cls.known.setdefault(g.name(a).split('/')[-1], glob_key(i))
        new = json.load(open(index_json)); cls.known.update({k: glob_key(i) for k, i in {**new.pop('places', {}), **new}.items() if isinstance(i, int)})      # (skip nested maps such as 'mango')

    def __init__(self, e, sc):
        self.e, self.sc, self.u = e, sc, e.u; u = self.u
        self.vars = {str(u.tstr[u.word(v + 0x2c)]): v for v in sc.vars.values()}
        self.by = {}
        for x in sorted(u.objects): self.by.setdefault(u.obj_class(x), []).append(x)
        self.kinds = None

    # ---- reading
    def _items(self, t):
        """the names between the brackets; they have spaces inside, so: the longest one that is known"""
        out = []
        while t:
            t = t.strip(); m = re.match(r'\{(\d+)\}', t)
            if m: out.append(('obj', self.sc.ops[int(m[1])])); t = t[m.end():].strip(); continue
            if t.startswith('#'): out.append(('ext', int(t[1:9], 16))); t = t[9:].strip(); continue
            w = t.split(' ')
            for n in range(len(w), 0, -1):
                s = ' '.join(w[:n]); r = self._item(s)
                if r: out.append(r); t = ' '.join(w[n:]); break
            else: raise SystemExit('lines: no such name: ' + t)
        return out

    def _item(self, s):
        if s[0] == '$': return ('obj', self.vars[s[1:]]) if s[1:] in self.vars else None
        if s.startswith('G:'): return ('ext', self.known[s[2:]]) if s[2:] in self.known else None
        if s in FIELDS: return ('ext', FIELDS[s])
        m = re.match(r'(\w+):(.+)$', s)
        if m:
            c = m[1] if m[1] in self.by else m[1] + 'Info'
            h = [x for x in self.by.get(c, ()) if (self.u.name(x) or '').split('/')[-1] == m[2]]
            if len(h) > 1: raise SystemExit('lines: %d objects are called %s' % (len(h), s))
            if h: return ('obj', h[0])

    def _list(self, x):
        li = self.u.list_info(x)
        if not li or li[2] != 4: return []
        r = []
        for i in range(li[1]):
            w = self.u.word(li[0] + 4 * i); r.append(('ext', self.u.ext_keys[w & 0xffffff]) if w >> 31 else ('obj', self.u.ptr(li[0] + 4 * i)))
        return r

    # ---- making
    def stack(self, t, cls):
        """'[a b c] from [d]' as an object of class cls"""
        m = re.match(r'\[([^\]]*)\](?: from (\[[^\]]*\]))?$', t.strip())
        if not m: raise SystemExit('lines: not understood: ' + t)
        want = self._items(m[1]); org = self.stack(m[2], 'PositionStack') if m[2] else None; shape = [k for k, _ in want]
        for x in self.by.get(cls, ()):
            have = self._list(x); o = self.u.ptr(x + 0x18) if self.u.osize(x) > 0x18 and self.u.word(x + 0x18) and cls != 'ScriptGroupStack' and cls != 'PositionStack' else None
            if o is not None and (o not in self.u.objects or self.u.obj_class(o) != 'PositionStack'): o = None
            if [k for k, _ in have] != shape or (o is None) != (org is None): continue
            ext, rep = {}, {}
            if any((ext if k == 'ext' else rep).setdefault(a, b) != b for (k, a), (_, b) in zip(have, want)) or any(k == 'obj' and a not in self.u.objects for k, a in have): continue
            if o is not None:
                if o in rep: continue
                rep[o] = org
            return self.e.clone(x, repl=rep, ext=ext)
        raise SystemExit('lines: the level has no %s like %s' % (cls, t))

    def number(self, s):
        """a number: whole or with a point; the kind (+0x1c) is numbered per level, taken from constants that look the same"""
        if self.kinds is None:
            K = {}
            for x in self.by.get('RHSValueStack', ()):
                if self.u.word(x + 8) == 0: K.setdefault(self.u.word(x + 0x1c), []).append((self.u.word(x + 0x20), x))
            small = lambda v: sum(0 < w < 1 << 16 or w >> 16 == 0xffff for w, _ in v); point = lambda v: sum(0x30 <= w >> 24 < 0x4c or 0xb0 <= w >> 24 < 0xcc for w, _ in v)      # (not all of them look right: colours, hashes)
            whole, pt = max(K.values(), key=small), max(K.values(), key=point); self.kinds = whole[0][1], pt[0][1] if point(pt) and pt is not whole else None
        v = int(s) if re.match(r'-?\d+$', s) else struct.unpack('<I', struct.pack('<f', float(s)))[0]
        r = self.e.clone(self.kinds[0] if re.match(r'-?\d+$', s) else self.kinds[1]); self.e.words.append(((r, 0x20), v & 0xffffffff)); return r

    def side(self, t): return self.number(t.strip()) if re.match(r'-?[\d.]+$', t.strip()) else self.stack(t, 'RHSValueStack')

    def rhs(self, t):
        t = t.strip(); two = None
        if t[0] == '(':
            d = 0
            for i, c in enumerate(t[1:-1], 1):
                d += (c == '[') - (c == ']')
                if d == 0 and c in MATH and t[i - 1] == ' ' and t[i + 1] == ' ': two = (t[1:i], c, t[i + 1:-1]); break
            if not two: raise SystemExit('lines: not understood: ' + t)
        want = MATH[two[1]] if two else 0xffffffff
        for x in self.by.get('ValueRHSVariant', ()):
            l, r = self.u.ptr(x + 8), self.u.ptr(x + 0x10)
            if self.u.word(x + 0xc) != want or l not in self.u.objects or (two and (r not in self.u.objects or r == l)): continue
            return self.e.clone(x, repl={l: self.side(two[0] if two else t), **({r: self.side(two[2])} if two else {})})
        raise SystemExit('lines: the level has no sum like ' + t)

    def like(self, cls, *offs, zero=()):
        """an op of the level of this class that has something at offs and nothing at zero"""
        for x in self.by.get(cls, ()):
            p = [self.u.ptr(x + o) if self.u.word(x + o) else None for o in offs]
            if all(q in self.u.objects for q in p) and len(set(p)) == len(p) and not any(self.u.word(x + o) for o in zero): return x, p
        raise SystemExit('lines: the level has no ' + cls)

    def line(self, s):
        """-> (op, where it goes when the test fails, or None)"""
        e, u = self.e, self.u; to = None; m = re.match(r'(IF|IFREF) (.*) (<=|==|>=|<|>|!=) (.*) else (\S+)$', s)
        if m and m[1] == 'IF':
            x, (l, r) = self.like('OpCheckValue', 0x28, 0x30, zero=(0x34, 0x38)); o = e.op(x, {l: self.stack(m[2], 'ValueStack'), r: self.rhs(m[4])}); e.words.append(((o.ref, 0x2c), REL[m[3]])); return o, m[5]
        if m:
            x, (l, r) = self.like('OpCheckReference', 0x28, 0x30, zero=(0x34,)); a, b = u.obj_class(l), u.obj_class(r); o = e.op(x, {l: self.stack(m[2], a), r: self.stack(m[4], b)}); e.words.append(((o.ref, 0x2c), {'==': 1, '!=': 5}[m[3]])); return o, m[5]
        m = re.match(r'(GOTO|BEHAVIOR|COPY|INC|DEC|REMOVE) (.*)$', s)
        if m and m[1] == 'GOTO': return e.op(self.by['OpFlow'][0]), m[2]
        if m and m[1] == 'COPY':
            o, = e.ops(self.sc, int(m[2]), int(m[2]) + 1); return o, None
        if m and m[1] == 'BEHAVIOR':
            x, (l,) = self.like('OpSetBehavior', 0x24); b = self.sc.ops[int(m[2])]; assert u.obj_class(b) == 'OpUserBehavior', s
            t = next(k for _, k in self._list(l)); return e.op(x, {t: b}), None
        if m:
            x, (l,) = self.like({'INC': 'OpIncValue', 'DEC': 'OpDecValue', 'REMOVE': 'OpRemove'}[m[1]], 0x24); return e.op(x, {l: self.stack(m[2], u.obj_class(l))}), None
        if s == 'END': o = e.op(self.by['OpFlowBehavior'][0]); o.br = ('end',); return o, None
        m = re.match(r'(REF )?(\[[^\]]*\](?: from \[[^\]]*\])?) = (.*)$', s)
        if m and m[1]: x, (l, r) = self.like('OpSetReference', 0x24, 0x28, zero=(0x2c,)); return e.op(x, {l: self.stack(m[2], u.obj_class(l)), r: self.stack(m[3], u.obj_class(r))}), None
        if m: x, (l, r) = self.like('OpSetValue', 0x24, 0x28); return e.op(x, {l: self.stack(m[2], 'ValueStack'), r: self.rhs(m[3])}), None
        raise SystemExit('lines: not understood: ' + s)

    def make(self, text):
        ops, label = [], {}
        for s in text.strip().split('\n'):
            s = re.sub(r'\s{2,}\[\[.*', '', s).strip()
            if not s: continue
            if re.match(r'\w+:$', s): label[s[:-1]] = len(ops); continue
            ops.append((*self.line(s), s))
        for i, (o, to, s) in enumerate(ops):
            if to is None: continue
            if to[0] == '@': o.br = ('pc', int(to[1:]))
            elif to in label: o.br = ('rel', label[to] - i)
            else: raise SystemExit('lines: no label ' + to)
        return [o for o, _, _ in ops]

    def insert(self, pc, text): self.e.insert(self.sc, pc, self.make(text))
