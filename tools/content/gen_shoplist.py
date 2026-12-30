#!/usr/bin/env python3
"""Write source/runtime/native_shoplist.h from tools/content/shop_catalog.py.

Usage: gen_shoplist.py [--check]
--check exits 1 if the header is missing or out of date.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shop_catalog

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'source', 'runtime', 'native_shoplist.h')
text = shop_catalog.header_text()

if '--check' in sys.argv[1:]:
    try:
        old = open(OUT).read()
    except OSError:
        old = ''
    if old != text:
        print(OUT + ': out of date; run tools/content/gen_shoplist.py', file=sys.stderr)
        sys.exit(1)
    print(OUT + ': up to date')
else:
    open(OUT, 'w').write(text)
    print(OUT + ': written (%d buyable cheats, %d goods, total %d)' % (
        len(shop_catalog.BUYABLE_CHEATS), len(shop_catalog.GOODS), shop_catalog.total_cost()))
