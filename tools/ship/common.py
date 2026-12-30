#!/usr/bin/env python3
"""What the pack scripts share. By itself, python3 tools/ship/common.py: search the files of the repository for personal paths and for what must not be published."""
import os, re, subprocess, sys, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PACKS = ("new-cheats", "demo-levels", "languages")
PERSONAL = re.compile(rb"/ho(?:)me/[a-z][\w-]*|/tm(?:)p/claude|/dev/sh(?:)m/t\d|/sr(?:)v/files|claude\.a(?:)i/code|~/sr(?:)c/|~/\.ca(?:)che/mad|/tm(?:)p/opencode|[\w.]+@(gmail|outlook|proton)\.\w+")
# (words from other people's sources, such as a build folder of a library, are not ours)
OTHERS = ("source/third_party/", "toolchain/", "lib/libdxvk")
WINDOWS_LIBRARIES = {
    "source/third_party/wine/msvcr80.dll",
    "lib/uwp/d3d9on11.dll",
    "lib/uwp/libvkd3d-shader-1.dll",
    "lib/uwp/SDL3.dll",
}


def tracked():
    """name -> path of every file git knows here, as it is on the disk now"""
    out = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, stdout=subprocess.PIPE, check=True).stdout.decode()
    return {f: ROOT / f for f in out.split("\0") if f}


def patches(voices=False):
    """The patch packs (not in the repository), or the .lang files a player made"""
    d = [p for n in PACKS for p in sorted((ROOT / "patches" / n).iterdir()) if p.is_file()]
    return {p.relative_to(ROOT).as_posix(): p for p in d if (p.suffix == ".lang") == voices and not re.search(r"\.bak|\.pre-|\.part$|~$", p.name)}


def problems(label, files):
    """Personal paths in files (programs too), and what belongs to the game"""
    bad = []
    for f, p in files.items():
        m = None if f.startswith(OTHERS) else PERSONAL.search(p.read_bytes())
        if m:
            bad.append("%s: %s: %s" % (label, f, m.group().decode(errors="replace")))
        if f.endswith(".lang"):
            bad.append("%s: %s: voices of another release" % (label, f))
    return bad


def executable(p):
    return os.access(p, os.X_OK)


def zip_file(out, files, method=zipfile.ZIP_DEFLATED, level=6):
    """A zip with fixed order and dates, so the same content gives the same file."""
    with zipfile.ZipFile(out, "w", method, compresslevel=level) as z:
        for f, p in sorted(files.items()):
            i = zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0))
            i.compress_type, i.external_attr = method, 0o100644 << 16
            with p.open("rb") as r, z.open(i, "w", force_zip64=True) as w:
                while b := r.read(1 << 20):
                    w.write(b)


if __name__ == "__main__":
    files = tracked()
    bad = problems("repository", files)
    for f, p in files.items():
        if p.stat().st_size > 50 << 20:
            bad.append("%s is too large for a repository" % f)
        if f not in WINDOWS_LIBRARIES and p.open("rb").read(2) == b"MZ":
            bad.append(f + ": a Windows program file")
    print("%d files, %.1f MB" % (len(files), sum(p.stat().st_size for p in files.values()) / 1e6))
    if bad:
        sys.exit("%d problems:\n  " % len(bad) + "\n  ".join(bad))
