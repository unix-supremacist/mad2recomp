#!/usr/bin/env python3
"""Pack the .lang files a player made into one: python3 tools/ship/make_languages.py OUT.zip   (OUT should be called mad2recomp-languages.zip)
The launcher takes the zip as it is: next to the AppImage, or its folder chosen at Extra languages. It has the game's voices in it: not for the repository or the release."""
import sys
from pathlib import Path
from common import patches, zip_file

files = patches(voices=True)
missing = {"CZECH.lang", "POLISH.lang", "RUSSIAN.lang"} - {p.name for p in files.values()}
if missing:
    sys.exit("missing in patches/languages: " + ", ".join(sorted(missing)))
zip_file(sys.argv[1], files)
print("%s: %d files, %.1f MB" % (sys.argv[1], len(files), Path(sys.argv[1]).stat().st_size / 1e6))
