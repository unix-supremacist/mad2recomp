"""Does another release's language .pak line up with the retail levels? The engine links pak entries by position.
usage: python3 -I lang_fit.py WORK   WORK/{en,re,ru}/<level>.<LANG>.pak (retail English, other release's English, its new language)
and WORK/tr_{en,re,ru}/<level> (mad2repack level-tree of each). Compares voice/picture entries by base name, and the texts:
retail English against the other release's English, which shows any text that moved."""
import os, re, sys
D = sys.argv[1] + '/'; TAG = {'en': 'ENGLISH', 're': 'ENGLISH', 'ru': os.environ.get('LANG_TAG', 'RUSSIAN')}
def load(l, lv):
    t = open(f'{D}tr_{l}/{lv}', errors='replace').read(); b = open(f'{D}{l}/{lv}.{TAG[l]}.pak', 'rb').read()
    ob = [m[2].split('/')[-1].lower() for m in re.finditer(r'^(\w+) @0x[0-9A-F]+ "(.*?)"', t, re.M) if m[1] != 'LanguagePackInfo']
    a = int(re.search(r'LanguagePackInfo @0x([0-9A-F]+)', t)[1], 16); n = int(re.search(r'- _stringDict: (\d+)', t)[1]) & 0xffffff
    s = b[a + 0x20:a + 0x20 + n].decode('utf-16le', 'replace').split('\0')
    while s and not s[-1]: s.pop()
    return ob, s
if __name__ == '__main__':
    ok = []
    for lv in sorted(os.listdir(D + 'tr_en')):
        (eo, es), (xo, xs), (ro, rs) = load('en', lv), load('re', lv), load('ru', lv)
        d = [(i, a, b) for i, (a, b) in enumerate(zip(es, xs)) if a != b]
        if eo == ro and es == xs and len(rs) == len(es): ok.append(lv); continue
        print(f'{lv}: entries {"same order" if eo == ro else "DIFFER"} ({len(eo)}/{len(ro)}); texts retail {len(es)}, other English {len(xs)}, new language {len(rs)}; texts that differ {len(d)}', d[:3])
        if eo != ro: print('    only retail', sorted(set(eo) - set(ro))[:5], 'only other', sorted(set(ro) - set(eo))[:8])
    print('fully matching levels', len(ok), ok)
