"""build_progress.py OUT_DIR LEVEL...: the island and the launch levels work with numbers of their own instead of the saved ones (build_global.py, STORY), so that free roam and replays leave the story alone.
A level names another file's variables in one table; the name of the saved number becomes the name of the level's own. Last of all: the other steps look for the names of the original."""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import glob_key
from igzappend import Level, top_list
O = sys.argv[1]; G = json.load(open(f'{O}/global_index.json')); g = Level(f'{O}/global.level.bld'); names = [g.name(a) if a in g.objects else '' for a in top_list(g)]
STORY = {'Story_Island': 'Save Point Island Fever', 'Story_Launch': 'Save_Point_P2L', 'Story_Climb': 'Alex_Platforming_Pt'}
to = {glob_key(names.index(n)): (glob_key(G[k]), n) for k, n in STORY.items()}
for l in sys.argv[2:]:
    f = f'{O}/{l}.level.bld'
    if not os.path.exists(f): continue
    u = Level(f); d = bytearray(open(f, 'rb').read()); keys = list(u.ext_keys); table = struct.pack(f'<{len(keys)}I', *keys); at = d.find(table)
    if at < 0 or d.find(table, at + 1) >= 0: raise SystemExit(f'{l}: table of names')
    done = [n for i, k in enumerate(keys) if k in to for n in [to[k][1]] if struct.pack_into('<I', d, at + 4 * i, to[k][0]) is None]
    if done:
        open(f + '.new', 'wb').write(d); os.replace(f + '.new', f)
    elif not any(v[0] in keys for v in to.values()): raise SystemExit(f'{l}: names none of them')
    print(l, 'own numbers for', done or 'all already')
