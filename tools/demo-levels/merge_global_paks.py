"""Global text files for the merged global: the demo's file as container (it is retail's + room for 7 texts), filled with the texts of the retail/new-cheats file
in their own order, then the 7 demo-only texts, which is where build_hybrid_global.py puts their StringInfos.
usage: merge_global_paks.py DEMO_DIR RETAIL_DIR BASE_DIR OUT_DIR   (each: global.<LANGUAGE>.pak; BASE = new-cheats or retail)"""
import difflib, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'content'))
from pak import Pak


def load(path):
    p = Pak(path)
    while p.texts and not p.texts[-1]: p.texts.pop()
    return p


dd, rd, bd, out = sys.argv[1:]; os.makedirs(out, exist_ok=True)
F, E, N = (load(f'{x}/global.ENGLISH.pak').texts for x in (rd, dd, bd))
extra = [j for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, F, E, autojunk=False).get_opcodes() if t == 'insert' for j in range(j1, j2)]
assert len(extra) == 7 and len(N) >= len(F), (len(extra), len(N), len(F))
for l in 'ENGLISH FRENCH GERMAN ITALIAN SPANISH DUTCH SWEDISH'.split():
    d, b = load(f'{dd}/global.{l}.pak'), load(f'{bd}/global.{l}.pak').texts
    assert len(b) <= len(N) and len(d.texts) == len(E), (l, len(b), len(d.texts))
    b += [''] * (len(N) - len(b)); x = [d.texts[j] for j in extra]; d.texts = b + x; d.save(f'{out}/global.{l}.pak'); print(l, len(b), '+', x[:4])
