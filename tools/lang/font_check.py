"""Letters in the game's font (contemp) and its picture, per unpacked global level.bld.
usage: python3 -I font_check.py OUTDIR NAME=level.bld ...
igCharMetrics (0x30 bytes): +8 u16 character (the next u16 is junk), +0xC step, +0x18 w, +0x1C h, +0x20 uv min/max (floats)."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'costumes'))
from igzappend import Level
SETS = {'Russian': 'АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяёЁ', 'Polish': 'ĄĆĘŁŃÓŚŹŻąćęłńóśźż',
        'Czech': 'ÁČĎÉĚÍŇÓŘŠŤÚŮÝŽáčďéěíňóřšťúůýž', 'Hungarian': 'ÁÉÍÓÖŐÚÜŰáéíóöőúüű'}
G, I = {}, {}
for arg in sys.argv[2:]:
    name, path = arg.split('=', 1); u = Level(path); d = u.d
    fi = d.find(struct.pack('<4I', 0x11, 1, 0x20, 0x41b80000))       # first record: the space
    n = 0; g = {}
    while struct.unpack_from('<I', d, fi + 48 * n)[0] == 0x11 and n < 294:
        w = struct.unpack_from('<12f', d, fi + 48 * n); g[struct.unpack_from('<H', d, fi + 48 * n + 8)[0]] = w[3:]; n += 1
    G[name] = g
    print(name, 'records', n, 'characters', len(g), {k: ''.join(c for c in s if ord(c) not in g) or 'complete' for k, s in SETS.items()})
    im = d.find(struct.pack('<II', 1, 0)) and None
    for h in u.handles:                                            # the font picture is the biggest blob of the font's pool
        if h['size'] in (1024 * 2048, 2048 * 1024 // 2, 2796208, 1398128): I.setdefault(name, []).append((h['base'], h['size']))
    print('  picture candidates', [(hex(a), s) for a, s in I.get(name, [])][:6])
    for a, s in I.get(name, [])[:3]: open(f'{sys.argv[1]}/{name}_{a:x}.bin', 'wb').write(d[a:a + s])
k = list(G)
for x in k[1:]: print(k[0], 'vs', x, 'same characters', set(G[k[0]]) == set(G[x]), 'same metrics', sum(G[k[0]][c] == G[x].get(c) for c in G[k[0]]), 'of', len(G[k[0]]))
