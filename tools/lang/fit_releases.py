"""Text files (<level>.<LANG>.pak) of the Czech, Polish and Russian releases, made to fit retail plus new-cheats and the demo levels. LANGUAGE-NOTES.md has the why.
usage: python3 fit_releases.py prep WORK CZECH=DIR POLISH=DIR RUSSIAN=DIR   (DIR: that release's Content/Streams/win; leave a language out to skip it)
                 WORK/base + WORK/retail get title/global/DutyFree of each language in the state the base pack leaves the other languages in, for tools/content/build_*.py
       python3 fit_releases.py finish WORK DEMO_WIN_DIR                       WORK/lang/out: every file that differs from the release's own one"""
import difflib, os, shutil, struct, sys, zlib
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [os.path.join(HERE, '..', x) for x in ('content', 'costumes', 'mango_uttp')]
from pak import Pak
from igz import Level
from igzappend import top_list
from texts import BASE_CHEATS, BASE_CROWN, BASE_GLOBAL, BASE_TITLE, CHEATS, DEMO_TEXTS, RELEASES, rel
DEMO = ('title', 'Waterhole', 'ConvoyChase'); FIX = ('MartyRace', 'Soccer'); LAUNCH = ('Prepare2Launch', 'Prepare2Launch_Plane')      # LAUNCH: new-cheats adds the character switcher's texts (build_checkpoints.py)


def entry(folder, name, want):
    """One file of a .bld (zlib chunks)."""
    real = [x for x in os.listdir(folder) if x.lower() == name.lower() + '.bld']
    if not real: raise SystemExit(f'{folder} has no {name}.bld')
    f = open(os.path.join(folder, real[0]), 'rb'); h = struct.unpack('<12I', f.read(48)); n = h[3]; f.read(4 * n); desc = [struct.unpack('<3I', f.read(12)) for _ in range(n)]
    f.seek(h[6]); nt = f.read(h[7]); names = [nt[o:nt.index(b'\0', o)].decode().upper() for o in struct.unpack(f'<{n}I', nt[:4 * n])]
    if want.upper() not in names: raise SystemExit(f'{real[0]} in {folder} has no {want}')
    pos, left, mode = desc[names.index(want.upper())]; out = bytearray()
    if mode == 0xffffffff: f.seek(pos); return f.read(left)
    while left:
        f.seek(pos); q = f.read(0x8002); k = struct.unpack('>H', q[:2])[0]; size = min(left, 0x8000); c = b''
        if q[2:3] == b'x':
            try: c = zlib.decompressobj().decompress(q[2:2 + k])
            except zlib.error: pass
        if len(c) == size: pos += (k + 2 + 2047) & ~2047
        else: c = q[:size]; pos += (size + 2047) & ~2047      # stored as it is
        out += c; left -= size
    return bytes(out)


def put(path, data): open(path, 'wb').write(data)
def strip(t):
    t = list(t)
    while t and not t[-1]: t.pop()
    return t


def by_english(want, eng, own):
    """own (a release's texts, same order as its English eng) in the order of want (another build's English texts)."""
    out = []
    for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, want, eng, autojunk=False).get_opcodes():
        if op == 'equal': out += own[j1:j2]; continue
        if op == 'insert': continue
        for t in want[i1:i2]:
            if t in eng: out.append(own[eng.index(t)])
            elif not t.strip() or t == 'XXX': out.append(t)
            else: raise SystemExit(f'no text for {t!r}')
    return out


def prep(W, dirs):
    L = f'{W}/lang'
    for lang, d in dirs.items():
        for l in ('title', 'global', 'DutyFree', 'animal_chess', 'Waterhole', 'ConvoyChase', 'IslandFever') + FIX + LAUNCH:
            for g in (lang, 'ENGLISH'): put(f'{L}/{lang}/{l}.{g}.pak', entry(d, l, g + '.pak'))
        src = lambda l, g=lang: f'{L}/{lang}/{l}.{g}.pak'
        # new-cheats' base: the texts the base pack replaces, and global in retail order
        p = Pak(src('title')); eng = Pak(src('title', 'ENGLISH')).texts; assert eng == Pak(f'{W}/retail/title.ENGLISH.pak').texts
        for i, t in BASE_TITLE.items(): p.texts[i] = rel(t, lang)
        p.save(f'{W}/base/title.{lang}.pak')
        p = Pak(src('DutyFree')); assert Pak(src('DutyFree', 'ENGLISH')).texts == Pak(f'{W}/retail/DutyFree.ENGLISH.pak').texts
        p.texts[54] = rel(BASE_CROWN, lang); p.texts[125:140] = [rel(BASE_CHEATS[c], lang) for c in CHEATS]; p.save(f'{W}/base/DutyFree.{lang}.pak'); shutil.copy(src('DutyFree'), f'{W}/retail/')
        for l in ('IslandFever',) + LAUNCH:
            assert Pak(src(l, 'ENGLISH')).texts == Pak(f'{W}/retail/{l}.ENGLISH.pak').texts, l; shutil.copy(src(l), f'{W}/base/')
        p = Pak(src('global')); want = strip(Pak(f'{W}/retail/global.ENGLISH.pak').texts); tail = Pak(f'{W}/base/global.ENGLISH.pak').texts[len(want):]
        p.texts = by_english(want, Pak(src('global', 'ENGLISH')).texts, p.texts)
        for i, t in BASE_GLOBAL.items(): p.texts[i] = rel(t, lang)
        p.texts += tail; p.save(f'{W}/base/global.{lang}.pak')
        shutil.copy(src('animal_chess'), f'{W}/base/')      # build_chess.py adds the Technoblade difficulty text
        print('language', lang, 'read')


def ents(lv): return [(a, lv.name(a).replace('\\', '/').split('/')[-1].lower() if lv.obj_class(a) != 'LanguagePackInfo' else '') for a in top_list(lv)]


def drop_extra(src, ref, out):
    """The retail level counts the entries: take out the ones only this release has."""
    lv, want = Level(src), [n for _, n in ents(Level(ref))]; have = ents(lv); keep = []
    for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, want, [n for _, n in have], autojunk=False).get_opcodes():
        if op == 'equal': keep += [k for k in range(j1, j2)]
        elif op != 'insert': raise SystemExit(f'{src}: entries missing')
    d = bytearray(open(src, 'rb').read()); arr = lv.resolve(lv.word(lv.sec1 + 0x18)); w = [struct.unpack_from('<I', d, arr + 4 * k)[0] for k in keep]
    rest = [struct.unpack_from('<I', d, arr + 4 * k)[0] for k in range(len(have)) if k not in keep]     # stay behind the count, as valid pointers
    struct.pack_into(f'<{len(have)}I', d, arr, *w, *rest); struct.pack_into('<I', d, lv.sec1 + 0x0c, len(keep)); put(out, d); chk = [n for _, n in ents(Level(out))]
    assert chk == want, out; print(os.path.basename(out), len(have), '->', len(keep), 'entries')


def demo_level(demo, demo_texts, src, src_eng, lang, out):
    """The demo level's English file with this release's voices (stream hash, lip data) and texts. Its pictures stay English."""
    p = Pak(demo)
    if demo_texts: p.texts = [rel(DEMO_TEXTS[t], lang) if t in DEMO_TEXTS else x for t, x in zip(p.texts, by_english(p.texts, Pak(src_eng).texts, Pak(src).texts))]
    p.save(out); dl, sl = Level(out), Level(src); by = {n: a for a, n in ents(sl)}; d = bytearray(open(out, 'rb').read()); blobs, fix, n = bytearray(), [], 0
    q = Pak(out); s, (h, _, size), later = q.s1, q.secs[1], q.secs[2:]
    for a, name in ents(dl):
        if dl.obj_class(a) != 'SoundDataInfo': continue
        b = by.get(name.replace('_intro_demo_', '_intro_'))
        if b is None: raise SystemExit(f'{out}: no {lang} voice for {name}')
        struct.pack_into('<I', d, a + 0x1c, sl.word(b + 0x1c)); n += 1
        for o in (0x14, 0x2c):                                                         # resident sound, lip data: size | flag, pointer
            k = sl.word(b + o) & 0x7fffffff
            if not k: struct.pack_into('<I', d, a + o, 0); continue
            if (a + o + 4) not in dl.rofs_locs: raise SystemExit(f'{out}: {name} has no pointer slot')
            q = sl.resolve(sl.word(b + o + 4)); blobs += bytes(-len(blobs) % 16); fix.append((a + o, 0x80000000 | sl.word(b + o), len(blobs))); blobs += sl.d[q:q + k]
    new = (size + 15) & ~15; grow = new - size + len(blobs); grow += -grow % 2048 if later else 0; d[s + size:s + size] = (bytes(new - size) + blobs).ljust(grow, b'\0')
    for at, k, o in fix: struct.pack_into('<2I', d, at, k, new + o)
    struct.pack_into('<I', d, h + 4, size + grow)
    for h2, o2, _ in later: struct.pack_into('<I', d, h2, o2 + grow)                    # the later sections only move
    put(out, d); Level(out); print(os.path.basename(out), n, 'voices', len(p.texts) if demo_texts else 0, 'texts')


def finish(W, demo):
    L, O = f'{W}/lang', f'{W}/lang/out'; os.makedirs(O, exist_ok=True)
    for lang in RELEASES:
        S = f'{L}/{lang}'
        if not os.path.exists(f'{S}/title.{lang}.pak'): continue
        for l in ('title', 'DutyFree', 'animal_chess') + LAUNCH:
            if os.path.exists(f'{W}/out/{l}.{lang}.pak'): shutil.copy(f'{W}/out/{l}.{lang}.pak', O)
        for l in FIX: drop_extra(f'{S}/{l}.{lang}.pak', f'{L}/{l}.ENGLISH.pak', f'{O}/{l}.{lang}.pak')
        for l in DEMO:
            put(f'{L}/{l}_Demo.ENGLISH.pak', entry(demo, l + '_Demo', 'ENGLISH.pak'))
            if l == 'title': shutil.copy(f'{L}/title_Demo.ENGLISH.pak', f'{O}/title_Demo.{lang}.pak'); continue       # three pictures, nothing to read or hear
            demo_level(f'{L}/{l}_Demo.ENGLISH.pak', True, f'{S}/{l}.{lang}.pak', f'{S}/{l}.ENGLISH.pak', lang, f'{O}/{l}_Demo.{lang}.pak')
        # global: the merged demo + retail one the install has; its English file gives the order
        want = strip(Pak(f'{W}/demo/out/global.ENGLISH.pak').texts); eng = strip(Pak(f'{W}/out/global.ENGLISH.pak').texts); p = Pak(f'{W}/out/global.{lang}.pak'); own = p.texts[:len(eng)]
        assert want[:len(eng)] == eng, 'global order'
        rel_eng, rel_own = Pak(f'{S}/global.ENGLISH.pak').texts, Pak(f'{S}/global.{lang}.pak').texts
        p.texts = own + [rel(DEMO_TEXTS[t], lang) if t in DEMO_TEXTS else rel_own[rel_eng.index(t)] for t in want[len(eng):]]; p.save(f'{O}/global.{lang}.pak'); print('global', lang, p.texts[len(eng):])


if __name__ == '__main__':
    mode, W = sys.argv[1:3]
    if mode == 'prep':
        dirs = dict(x.split('=', 1) for x in sys.argv[3:]); [os.makedirs(f'{W}/lang/{l}', exist_ok=True) for l in dirs]; prep(W, dirs)
    else:
        r = os.environ['RETAIL_WIN']; [put(f'{W}/lang/{l}.ENGLISH.pak', entry(r, l, 'ENGLISH.pak')) for l in FIX]; finish(W, sys.argv[3])
