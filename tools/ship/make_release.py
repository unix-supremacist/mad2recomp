#!/usr/bin/env python3
"""Make the release downloads: python3 tools/ship/make_release.py PARTS OUT_DIR
  PARTS    the folder tools/ship/build_parts.sh filled
  OUT_DIR  new; gets mad2recomp-<version>-linux.tar.gz, -windows.zip, -library-sources.tar, mad2recomp-patches.zip (for a launcher built from the source tree) and SHA256SUMS
Both archives hold the clean source tree (make_tree.py), the finished launcher and libraries, and patches/ without the voices of other releases.
Every file is searched for personal paths, programs too. Needs Go."""
import gzip, hashlib, io, os, re, subprocess, sys, tarfile, tempfile, zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from make_tree import PERSONAL, ROOT, SKIP

DATE = (2026, 1, 1, 0, 0, 0)
NOT_WINDOWS = re.compile(r"^(lib/|run-retail\.sh$|source/XRC/xrc$)")
NOT_LINUX = re.compile(r"^source/XRC/build\.bat$")


def launcher(system, out):
    flags = "-s -w" + (" -H windowsgui" if system == "windows" else "")
    env = dict(os.environ, CGO_ENABLED="0", GOOS=system, GOARCH="amd64")
    subprocess.run(["go", "build", "-trimpath", "-ldflags=" + flags, "-o", str(out), "."], cwd=ROOT / "launcher", env=env, check=True)


def folder(d, to=""):
    return {to + p.relative_to(d).as_posix(): p for p in sorted(d.rglob("*")) if p.is_file()}


def main():
    parts, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    if out.exists() and any(out.iterdir()):
        sys.exit("%s is not empty" % out)
    out.mkdir(parents=True, exist_ok=True)
    version = re.search(r'const version = "([^"]+)"', (ROOT / "launcher/version.go").read_text())[1]
    name = "mad2recomp-" + version
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        tmp = Path(tmp)
        subprocess.run([sys.executable, str(ROOT / "tools/ship/make_tree.py"), str(tmp / "tree"), str(tmp / "bundles")], check=True)
        base = {f: p for f, p in folder(tmp / "tree").items() if f not in (".mad2-tree", ".gitignore")}
        for pack in ("new-cheats", "demo-levels", "languages"):
            base.update({"patches/%s/%s" % (pack, p.name): p for p in sorted((ROOT / "patches" / pack).iterdir()) if p.suffix != ".lang" and not SKIP.search(p.as_posix())})
        launcher("linux", tmp / "mad2launcher")
        launcher("windows", tmp / "mad2launcher.exe")
        linux = {f: p for f, p in base.items() if not NOT_LINUX.search(f)}
        linux["mad2launcher"] = tmp / "mad2launcher"
        win = {f: p for f, p in base.items() if not NOT_WINDOWS.search(f)}
        win.update(folder(parts / "windows/toolchain", "toolchain/"))
        win.update({"mad2launcher.exe": tmp / "mad2launcher.exe", "source/XRC/xrc.exe": parts / "windows/xrc.exe", "SDL3.dll": parts / "windows/SDL3-x64.dll",
                    "bin/SDL3.dll": parts / "windows/SDL3-x86.dll", "bin/libvkd3d-shader-1.dll": parts / "windows/libvkd3d-shader-1.dll"})
        bad = []
        for label, files in (("linux", linux), ("windows", win)):
            for f, p in files.items():
                # (words from other people's sources, such as a build folder of a library, are not ours)
                m = None if f.startswith(("source/third_party/", "toolchain/", "lib/libdxvk")) else PERSONAL.search(p.read_bytes())
                if m:
                    bad.append("%s: %s: %s" % (label, f, m.group().decode(errors="replace")))
        for f in ("lib/launcher/libSDL3.so.0", "source/XRC/xrc", "patches/demo-levels/patch.json", "LICENSE"):
            if f not in linux:
                bad.append("linux: no " + f)
        if any(f.endswith(".lang") for f in (*linux, *win)):
            bad.append("voices of another release are in the files")
        if bad:
            sys.exit("%d problems:\n  " % len(bad) + "\n  ".join(bad))
        with open(out / (name + "-linux.tar.gz"), "wb") as raw, gzip.GzipFile("", "wb", 6, raw, 0) as gz, tarfile.open(fileobj=gz, mode="w") as t:
            for f, p in sorted(linux.items()):
                i = tarfile.TarInfo(name + "/" + f)
                i.size, i.mode, i.mtime = p.stat().st_size, 0o755 if os.access(p, os.X_OK) else 0o644, 1767225600
                with p.open("rb") as h:
                    t.addfile(i, h)
        with zipfile.ZipFile(out / (name + "-windows.zip"), "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
            for f, p in sorted(win.items()):
                i = zipfile.ZipInfo(name + "/" + f, DATE)
                i.compress_type, i.external_attr = zipfile.ZIP_DEFLATED, 0o100644 << 16
                z.writestr(i, p.read_bytes())
        with tarfile.open(out / (name + "-library-sources.tar"), "w") as t:
            for f, p in folder(parts / "sources").items():
                i = tarfile.TarInfo("library-sources/" + f)
                i.size, i.mode, i.mtime = p.stat().st_size, 0o644, 1767225600
                with p.open("rb") as h:
                    t.addfile(i, h)
        (out / "mad2recomp-patches.zip").write_bytes((tmp / "bundles/mad2recomp-patches.zip").read_bytes())
    sums = []
    for p in sorted(out.iterdir()):
        with p.open("rb") as h:
            sums.append("%s  %s\n" % (hashlib.file_digest(h, "sha256").hexdigest(), p.name))
        print("%-45s %7.1f MB" % (p.name, p.stat().st_size / 1e6))
    (out / "SHA256SUMS").write_text("".join(sums))


if __name__ == "__main__":
    main()
