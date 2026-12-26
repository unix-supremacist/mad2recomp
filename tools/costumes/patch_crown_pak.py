"""Rename the shop text of the unused StringInfo lemurLoot_item_CardMatch_2 to the Julien Crown (restore_crown.py shop).

usage: python3 -I patch_crown_pak.py SRC_DIR DST_DIR   (SRC_DIR holds the 7 DutyFree *.pak; same-size in-place edit, space padded)
The pak string pool index equals the StringInfo's index in address order in level.bld: CardMatch_2 is 54 (Rites Hat 38,
Mustache 45), checked in all 7 languages. Names follow each language's own pattern for the other apparel items."""
import os, struct, sys
NAMES = {'ENGLISH': 'Julien Crown', 'DUTCH': 'Kroon - Julien', 'FRENCH': 'Couronne de Julien', 'GERMAN': 'Julien - Krone',
         'ITALIAN': 'Corona di Julien', 'SPANISH': 'Corona de Julien', 'SWEDISH': 'Juliens krona'}
IDX = 54
src, dst = sys.argv[1:3]
os.makedirs(dst, exist_ok=True)
for lang, name in NAMES.items():
    d = bytearray(open(os.path.join(src, lang + '.pak'), 'rb').read())
    s1 = struct.unpack_from('<I', d, 0x20)[0]; lpi = struct.unpack_from('<I', d, s1 + 0x1c)[0]
    pool = s1 + lpi + 0x20; end = pool + (struct.unpack_from('<I', d, s1 + lpi + 0x18)[0] & 0x7fffffff)
    strs = []; q = pool
    while q < end:
        e = q
        while e < end and d[e:e + 2] != b'\0\0': e += 2
        strs.append((q, e)); q = e + 2
    a, e = strs[IDX]; old = d[a:e].decode('utf-16le'); n = (e - a) // 2
    if not old.endswith('2'): raise SystemExit(f'{lang}: string {IDX} is {old!r}, not the bonus card 2 text')
    if len(name) > n: raise SystemExit(f'{lang}: {name!r} longer than {n}')
    d[a:e] = name.ljust(n).encode('utf-16le')
    open(os.path.join(dst, lang + '.pak'), 'wb').write(d)
    print(f'{lang}: {old!r} -> {name!r}')
