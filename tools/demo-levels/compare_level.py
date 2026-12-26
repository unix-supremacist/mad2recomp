"""Compare a demo level with its retail level: objects by name, scripts line by line, actor positions, ValueInfo start values.
usage: python3 -I compare_level.py RETAIL DEMO [MAXLINES]   (path prefixes; needs PREFIX.level.bld, .tree (level-tree), .obj.json (objects-dump)
and .txt (script-pretty of the varnames.py copy))
References to other files are index-based and shift between builds, so they are compared by pairing: a renumbering is one to one."""
import collections, difflib, json, os, re, struct, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(H, '..', 'mango_uttp'))
from igz import Level
def tree(p):
    N, O = {}, collections.defaultdict(collections.Counter)
    for s in open(p + '.tree', errors='replace'):
        m = re.match(r'\s*(\w+) @0x([0-9A-F]+) "([^"]*)"(.*)$', s)
        if m:
            N.setdefault(int(m[2], 16), m[3])
            if 'already shown' not in m[4]: O[m[1]][m[3].split('/')[-1].lower() if m[1].startswith('ig') or 'Data' in m[1] else m[3]] += 1
    return N, O
def scripts(p, N):
    ks = Level(p + '.level.bld').ext_keys; out = {}; cur = None
    ext = lambda m: 'KEY_%08x' % ks[int(m[1], 16) & 0x7fffffff] if int(m[1], 16) & 0x7fffffff < len(ks) else 'KEY_oob'
    for x in open(p + '.txt', errors='replace'):
        m = re.match(r'(ScriptInfo|ScriptSet) @0x([0-9A-F]+)', x)
        if m:
            i = 0; b = (m[1], N.get(int(m[2], 16), '?').replace('\\', '/'))
            while b + (i,) in out: i += 1
            cur = out[b + (i,)] = []; continue
        if cur is None or x.startswith(('====', '----')) or not x.strip(): continue
        t = re.sub(r'EXTERNAL\[0x([0-9A-F]+)\]', ext, x.rstrip()); t = re.sub(r'\(type=0x[0-9A-Fa-f]+ unresolved\)', '', t)
        t = re.sub(r'  // (branchPC=\d+ out of range|end of script)', '', t); t = re.sub(r'thisPC=\d+', '', t)
        cur.append(re.sub(r'0x([0-9A-Fa-f]{4,8})', lambda m: '<' + N[int(m[1], 16)] + '>' if int(m[1], 16) in N else '@', t))
    return out
def objs(p):
    d = open(p + '.level.bld', 'rb').read(); r = collections.defaultdict(list)
    for v in json.load(open(p + '.obj.json'))['objects']:
        f = v.get('fields') or {}; a = v['addr']
        if v['class_name'] == 'ActorInfo': r['pos', f.get('_name__name')].append(tuple(round(x, 2) for x in struct.unpack_from('<3f', d, a + 0x50)))
        if v['class_name'] == 'ValueInfo': r['val', f.get('_name__name')].append(struct.unpack_from('<I', d, a + 0x24)[0])
    return r
def main(ra, db, mx=14):
    (Na, Oa), (Nb, Ob) = tree(ra), tree(db)
    for c in sorted(set(Oa) | set(Ob)):
        x, y = sorted(set(Oa[c]) - set(Ob[c])), sorted(set(Ob[c]) - set(Oa[c]))
        if x or y: print(f'{c}: retail {len(Oa[c])} demo {len(Ob[c])} | only retail {len(x)} {x[:mx * 3]} | only demo {len(y)} {y[:mx * 3]}')
    a, b = scripts(ra, Na), scripts(db, Nb); sh = [k for k in a if k in b]; tok = re.compile(r'KEY_[0-9a-f]{8}')
    for t in ('ScriptInfo', 'ScriptSet'):
        print(f'\n{t}: retail', sum(k[0] == t for k in a), 'demo', sum(k[0] == t for k in b), 'shared', sum(k[0] == t for k in sh))
        print('  only retail', sorted({k[1].split('/')[-1] for k in a if k[0] == t and k not in b})); print('  only demo', sorted({k[1].split('/')[-1] for k in b if k[0] == t and k not in a}))
    M, I = collections.defaultdict(collections.Counter), collections.defaultdict(set); ch = []
    for k in sh:
        x, y = [tok.sub('#', s) for s in a[k]], [tok.sub('#', s) for s in b[k]]
        ops = difflib.SequenceMatcher(None, x, y, autojunk=False).get_opcodes() if x != y else [('equal', 0, len(x), 0, len(y))]
        if x != y: ch.append((k, ops))
        for o, i1, i2, j1, j2 in ops:
            if o == 'equal':
                for s, t in zip(a[k][i1:i2], b[k][j1:j2]):
                    for p, q in zip(tok.findall(s), tok.findall(t)): M[p][q] += 1; I[q].add(p)
    print('\nshared scripts/sets with real changes:', len(ch))
    for k, ops in ch:
        print('##', k[0], k[1].split('Content/')[-1], k[2])
        for o, i1, i2, j1, j2 in ops:
            if o != 'equal':
                for s in a[k][i1:i2][:mx]: print('   -', s[:170])
                if i2 - i1 > mx: print('   - ...', i2 - i1, 'lines')
                for s in b[k][j1:j2][:mx]: print('   +', s[:170])
                if j2 - j1 > mx: print('   + ...', j2 - j1, 'lines')
    odd = {p: dict(q) for p, q in M.items() if len(q) > 1}; print('references', len(M), 'renumbered', sum(p not in q for p, q in M.items()), 'not one to one', odd, {q: s for q, s in I.items() if len(s) > 1})
    A, B = objs(ra), objs(db)
    for t in ('pos', 'val'):
        ks = [k for k in A if k[0] == t and k in B]; df = [(k[1], A[k][:3], B[k][:3]) for k in ks if sorted(A[k]) != sorted(B[k])]; print(f'\n{t}: compared {len(ks)}, differ {len(df)}', df[:mx * 3])
if __name__ == '__main__': main(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 14)
