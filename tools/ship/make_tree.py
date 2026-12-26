#!/usr/bin/env python3
"""Write the clean source tree (only what is listed here): python3 tools/ship/make_tree.py OUT_DIR [BUNDLE_DIR]
With BUNDLE_DIR also what does not belong into the repository: mad2recomp-patches.zip (for a launcher built from the tree) and the packs for developers.
The release downloads are made by make_release.py.
OUT_DIR must be new, empty, or a tree this script made before (its files are then brought up to date; .git is left alone).
Ends with a check for personal paths, backups and files that must not be published; anything found is an error."""
import os, re, sys, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = """
run-retail.sh .gitignore README.md CHANGELOG.md BUILDING.md LICENSE THIRD-PARTY.md licenses/*
lib/libdxvk_d3d9.so.0 lib/libvkd3d-shader.so.1 lib/libSDL3.so.0 lib/launcher/libSDL3.so.0
tools/ship/*.py tools/ship/*.sh tools/ship/libs/*.sh source/XRC/patches/odin-rexcode-i386.patch
launcher/*.go launcher/go.mod launcher/go.sum launcher/build.sh launcher/README.md launcher/iga/*
source/README.md source/demo-exe/xrc_table.c source/demo-exe/src/*.c
source/runtime/*.c source/runtime/*.h source/runtime/third_party/**
source/maps/ghidra-merged-demo/*/function_map.csv source/maps/retail-fixed/*.csv
source/scripts/rebase_pe.py source/metadata/dlls.json source/patches/* source/third_party/**
source/overrides/mad2-demo/* source/overrides/mad2-retail/*
source/XRC/LICENSE source/XRC/README.md source/XRC/build.sh source/XRC/build.bat source/XRC/xrc source/XRC/src/*.odin source/XRC/include/*
source/XRC/examples/linux-i386/**
android/** tools/android/*
icons/** mods/*.lua mods/lib/** mods/assets/**
tools/content/** tools/lang/*.py tools/lang/add_pak/** tools/demo-levels/*.py tools/demo-levels/build_demo_pack.sh tools/gfx/* tools/fold/*.py
tools/costumes/igzappend.py tools/costumes/restore_costumes.py tools/costumes/restore_crown.py tools/costumes/port_ps3_bottom.py tools/costumes/patch_crown_pak.py
tools/cheatwatch/key2name_all.json tools/mango_uttp/igz.py tools/mango_uttp/list_classes.json
tools/perf/*.py tools/perf/samp.c tools/mad1/*.py tools/rave/*.py tools/translate/map_from_c.py tools/test/*.py tools/test/mad1vm.c tools/test/run_game.sh tools/test/physics.sh tools/test/title_keys.sh tools/test/title_game.sh tools/test/pooltest.c tools/test/first_game_level.sh tools/test/many_starts.sh tools/ship/*
""".split()
DOCS = """ANDROID-NOTES.md CHEAT-CODES.md PHYSICS-NOTES.md PERFORMANCE-NOTES.md GRAPHICS-NOTES.md CAVES-NOTES.md CONTROLLER-NOTES.md COSTUMES-NOTES.md DEMO-LEVELS-NOTES.md LANGUAGE-NOTES.md
MODS.md RECOMP-MENU.md MAD1-PORT-NOTES.md ASSET-SAVINGS-NOTES.md UNUSED-CONTENT-NOTES.md FMOD-STATUS.md XRC-UPDATES.md""".split()
SKIP = re.compile(r"^tools/content/base-packs|/SDL_test|global_text_in_retail_order|__pycache__|\.pre-|\.bak|\.pyc$|\.lang$|\.lzma$|^mods/data|^tools/igzedit/igzedit$|\.orig$|~$")
PERSONAL = re.compile(rb"/ho(?:)me/[a-z][\w-]*|/tm(?:)p/claude|/dev/sh(?:)m/t\d|/sr(?:)v/files|claude\.a(?:)i/code|~/sr(?:)c/|~/\.ca(?:)che/mad|/tm(?:)p/opencode|[\w.]+@(gmail|outlook|proton)\.\w+")
TEXT = {".md", ".py", ".sh", ".go", ".c", ".h", ".txt", ".json", ".cfg", ".tsv", ".csv", ".lua", ".xml", ".hlsl", ".odin", ".mod", ".edit", ""}


def doc(b):
    """Notes were written next to the working copy: make their paths general."""
    s = b.decode()
    s = s.replace(str(ROOT) + "/", "").replace(str(ROOT), "this folder")
    s = re.sub(r"/home/[a-z][\w-]*", "~", s)
    # folders of the working copy that others do not have: only the last part says something
    s = re.sub(r"~/s[r]c/mad2modloader/|~/s[r]c/|~/\.ca[c]he/mad2-tmp/|~/\.ca[c]he/(?=mad)|/tmp/op[e]ncode/", "", s)
    return s.encode()


def bundle(path, files):
    """A zip with fixed order and dates, so the same content gives the same file."""
    with zipfile.ZipFile(path, "w", zipfile.ZIP_STORED) as z:      # deltas and voices are compressed already
        for p in sorted(files):
            t = zipfile.ZipInfo.from_file(p, p.relative_to(ROOT).as_posix())
            t.external_attr = 0o100644 << 16
            with p.open("rb") as i, z.open(t, "w") as o:
                while b := i.read(1 << 20):
                    o.write(b)
    print("%s: %d files, %.1f MB" % (path.name, len(files), path.stat().st_size / 1e6))


def main():
    out = Path(sys.argv[1]).resolve()
    mark = out / ".mad2-tree"
    if out.exists() and any(p.name != ".git" for p in out.iterdir()) and not mark.exists():
        sys.exit("%s is not empty and was not made by this script" % out)
    want = {}
    for pat in FILES:
        hits = [p for p in ROOT.glob(pat) if p.is_file() and not SKIP.search(p.relative_to(ROOT).as_posix())]
        if not hits:
            sys.exit("nothing matches " + pat)
        for p in hits:
            want[p.relative_to(ROOT).as_posix()] = p.read_bytes()
    for d in DOCS:
        want["docs/" + d] = doc((ROOT / d).read_bytes())
    out.mkdir(parents=True, exist_ok=True)
    old = mark.read_text().split("\n") if mark.exists() else []
    for f in old:
        if f and f not in want and (out / f).is_file():
            (out / f).unlink()
            for q in (out / f).parents:
                if q == out or any(q.iterdir()):
                    break
                q.rmdir()
    n = 0
    for f, b in want.items():
        p = out / f
        if not p.exists() or p.read_bytes() != b:
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(b)
            n += 1
        src = ROOT / f
        if src.exists():
            p.chmod(0o755 if os.access(src, os.X_OK) else 0o644)
    mark.write_text("\n".join(sorted(want)) + "\n")
    bad = []
    for f, b in want.items():
        m = PERSONAL.search(b)
        if m and not f.startswith("source/third_party/"):
            bad.append("%s: %s (line %d)" % (f, m.group().decode(errors="replace"), b.count(b"\n", 0, m.start()) + 1))
        if len(b) > 50 << 20:
            bad.append("%s: %d MB is too large for a repository" % (f, len(b) >> 20))
        if b[:2] == b"MZ" and f != "source/third_party/wine/msvcr80.dll":
            bad.append(f + ": a Windows program file")
    size = sum(map(len, want.values()))
    print("%d files, %.1f MB, %d written to %s" % (len(want), size / 1e6, n, out))
    top = {}
    for f, b in want.items():
        k = "/".join(f.split("/")[:2])
        top[k] = top.get(k, 0) + len(b)
    print("largest:", ", ".join("%s %.1f MB" % (k, v / 1e6) for k, v in sorted(top.items(), key=lambda x: -x[1])[:10]))
    if bad:
        sys.exit("%d problems:\n  " % len(bad) + "\n  ".join(bad))


if __name__ == "__main__":
    main()
    if len(sys.argv) > 2:
        d = Path(sys.argv[2])
        d.mkdir(parents=True, exist_ok=True)
        packs = [ROOT / "patches" / n for n in ("new-cheats", "demo-levels", "languages")]
        bundle(d / "mad2recomp-patches.zip", [p for n in packs for p in n.iterdir() if p.suffix != ".lang" and not SKIP.search(p.as_posix())])
        bundle(d / "developer-packs.zip", [p for p in (ROOT / "tools/content/base-packs").rglob("*") if p.is_file()])   # for tools/content/build_packs.sh
