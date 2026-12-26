"""Like remap_demo_keys.py, for any merged global (also one with extra roots of its own, e.g. the new-cheats global): roots are matched by class + name + occurrence.
usage: remap_demo_keys_any.py DEMO_GLOBAL_LEVEL MERGED_GLOBAL_LEVEL OUT_DIR DEMO_LEVEL..."""
import collections, os, struct, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(H, '..', 'mango_uttp')); from igz import Level
s = open(os.path.join(H, 'remap_demo_keys.py')).read(); exec(s[s.index('def ihash'):s.index('def top_objs')])
def ids(p):
    L = Level(p); n = L.word(L.sec1 + 0xc); a = L.resolve(L.word(L.sec1 + 0x18)); seen = collections.Counter(); r = []
    for i in range(n):
        w = L.word(a + 4 * i); o = L.resolve(w) if w >> 24 in (0, 1) else None
        k = (L.obj_class(o), L.name(o)) if o in L.objects else ('?', ''); r.append(k + (seen[k],)); seen[k] += 1
    return r
D, M = ids(sys.argv[1]), ids(sys.argv[2]); at = {k: i for i, k in enumerate(M)}; lost = [(i, k) for i, k in enumerate(D) if k not in at]
assert not [x for x in lost if x[1][0] != '?'], lost
h = lambda i: ihash('global.bld.%dGLOB_ASSET%d' % (i, i)); mp = {h(i): h(at[k]) for i, k in enumerate(D) if k[0] != '?'}; unk = {h(i) for i, k in enumerate(D) if k[0] == '?'}
for p in sys.argv[4:]:
    d = bytearray(open(p, 'rb').read()); s0 = struct.unpack_from('<I', d, 0x10)[0]; cnt, rel = struct.unpack_from('<II', d, s0 + 0x10); pos = s0 + rel; hit = ch = 0
    for _ in range(cnt):
        ty, _, _, c, st, _ = struct.unpack_from('<6I', d, pos)
        if ty == 2:
            for i in range(c):
                k = struct.unpack_from('<I', d, pos + 0x18 + 4 * i)[0]; assert k not in unk, (p, i)
                if k in mp: hit += 1; ch += mp[k] != k; struct.pack_into('<I', d, pos + 0x18 + 4 * i, mp[k])
            break
        pos += st
    open(os.path.join(sys.argv[3], os.path.basename(p)), 'wb').write(d); print(os.path.basename(p), 'shared references', hit, 'changed', ch)
