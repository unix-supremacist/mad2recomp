"""make_ui_font.py OUT.h: the lettering of the recomp's menu and notices (source/runtime/native_uifont.h) out of DejaVu Sans, only the letters the game's languages need. Needs fonttools."""
import io, sys
from fontTools import subset
from fontTools.ttLib import TTFont
D = '/usr/share/fonts/TTF/'
LATIN = list(range(32, 127)) + list(range(0xa0, 0x180)) + [0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x201e, 0x2022, 0x2026]
out = ['/* DejaVu Sans, a part of its letters, made by tools/content/make_ui_font.py. Licence: licenses/DejaVu.txt */', '#ifndef NATIVE_UIFONT_H', '#define NATIVE_UIFONT_H']
for name, file, chars in (('sans', 'DejaVuSans.ttf', LATIN + list(range(0x400, 0x460))), ('bold', 'DejaVuSans-Bold.ttf', LATIN)):
    f = TTFont(D + file); o = subset.Options(); o.hinting = False; o.layout_features = []; o.name_IDs = [0, 1, 2]; o.notdef_outline = True; o.legacy_kern = False
    s = subset.Subsetter(o); s.populate(unicodes=chars); s.subset(f); b = io.BytesIO(); f.save(b); b = b.getvalue()
    out.append(f'static const unsigned char mad2_ttf_{name}[{len(b)}] = {{'); out += [','.join(map(str, b[i:i + 48])) + ',' for i in range(0, len(b), 48)]; out.append('};'); print(name, len(b))
open(sys.argv[1], 'w').write('\n'.join(out + ['#endif', '']))
