#!/usr/bin/env python3
"""Make the release downloads: python3 tools/ship/make_release.py PARTS OUT_DIR
  PARTS    the folder tools/ship/build_parts.sh filled
  OUT_DIR  new; gets mad2recomp-<version>-x86_64.AppImage, -linux.tar.gz, -windows.zip, -library-sources.tar, mad2recomp-patches.zip (for a launcher
           built from the repository), developer-packs.zip (for tools/content/build_packs.sh) and SHA256SUMS
They hold the files of the repository as they are on the disk, the finished launcher and libraries, and patches/ without the voices of other releases.
Every file is searched for personal paths, programs too. Needs Go."""
import gzip, hashlib, os, re, shutil, subprocess, sys, tarfile, tempfile, zipfile
from pathlib import Path
from common import ROOT, executable, patches, problems, tracked, zip_file

NOT_SHIPPED = re.compile(r"^\.git")
NOT_WINDOWS = re.compile(r"^(lib/(?!uwp/)|run-retail\.sh$|source/XRC/xrc$)")
NOT_LINUX = re.compile(r"^source/XRC/build\.bat$")
DATE = 1767225600


def launcher(system, out):
    flags = "-s -w" + (" -H windowsgui" if system == "windows" else "")
    env = dict(os.environ, CGO_ENABLED="0", GOOS=system, GOARCH="amd64")
    subprocess.run(["go", "build", "-trimpath", "-buildvcs=false", "-ldflags=" + flags, "-o", str(out), "."], cwd=ROOT / "launcher", env=env, check=True)


def folder(d, to=""):
    return {to + p.relative_to(d).as_posix(): p for p in sorted(d.rglob("*")) if p.is_file()}


def tar(t, name, p, mode=None):
    i = tarfile.TarInfo(name)
    i.size, i.mode, i.mtime = p.stat().st_size, mode or (0o755 if executable(p) else 0o644), DATE
    with p.open("rb") as h:
        t.addfile(i, h)


def appimage(files, version, parts, tmp, out):
    """AppRun is the launcher itself (launcher/appimage.go copies recomp/ to a folder it can write to)."""
    app, lines = tmp / "AppDir", []
    for f, p in sorted(files.items()):
        mode = "755" if executable(p) else "644"
        (app / "recomp" / f).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, app / "recomp" / f)
        (app / "recomp" / f).chmod(int(mode, 8))
        lines.append("%s %s %s\n" % (hashlib.sha256(p.read_bytes()).hexdigest(), mode, f))
    (app / "recomp/files.txt").write_text("".join(lines))
    (app / "AppRun").symlink_to("recomp/mad2launcher")
    for n in ("mad2recomp.desktop", "mad2recomp.png"):
        shutil.copyfile(ROOT / "tools/ship/appimage" / n, app / n)
    (app / ".DirIcon").symlink_to("mad2recomp.png")
    tool = tmp / "appimagetool"
    shutil.copyfile(parts / "dl/appimagetool", tool)
    tool.chmod(0o755)
    r = subprocess.run([str(tool), "--appimage-extract-and-run", "--no-appstream", "--comp", "zstd", "--runtime-file", str(parts / "dl/runtime-x86_64"), str(app), str(out)],
                       env=dict(os.environ, ARCH="x86_64", VERSION=version, SOURCE_DATE_EPOCH=str(DATE)), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode:
        sys.exit("appimagetool:\n" + r.stdout[-2000:])


def main():
    parts, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    if out.exists() and any(out.iterdir()):
        sys.exit("%s is not empty" % out)
    out.mkdir(parents=True, exist_ok=True)
    version = re.search(r'const version = "([^"]+)"', (ROOT / "launcher/version.go").read_text())[1]
    name = "mad2recomp-" + version
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        tmp = Path(tmp)
        packs = patches()
        base = {f: p for f, p in tracked().items() if not NOT_SHIPPED.search(f)} | packs
        launcher("linux", tmp / "mad2launcher")
        launcher("windows", tmp / "mad2launcher.exe")
        linux = {f: p for f, p in base.items() if not NOT_LINUX.search(f)}
        linux["mad2launcher"] = tmp / "mad2launcher"
        app = linux | folder(parts / "linux/toolchain", "toolchain/")
        win = {f: p for f, p in base.items() if not NOT_WINDOWS.search(f)}
        win.update(folder(parts / "windows/toolchain", "toolchain/"))
        win.update({"mad2launcher.exe": tmp / "mad2launcher.exe", "source/XRC/xrc.exe": parts / "windows/xrc.exe", "SDL3.dll": parts / "windows/SDL3-x64.dll",
                    "bin/SDL3.dll": parts / "windows/SDL3-x86.dll", "bin/libvkd3d-shader-1.dll": parts / "windows/libvkd3d-shader-1.dll",
                    "bin64/SDL3.dll": parts / "windows/SDL3-x64.dll", "bin64/libvkd3d-shader-1.dll": parts / "windows/vkd3d-shader-x64.dll",
                    "dxvk/x86/d3d9.dll": parts / "windows/dxvk-x86.dll", "dxvk/x64/d3d9.dll": parts / "windows/dxvk-x64.dll"})
        for a in ("x86", "x64"):
            win.update({"d3d11/%s/d3d9.dll" % a: parts / ("windows/d3d9on11-%s.dll" % a), "dxvk/%s/d3d11.dll" % a: parts / ("windows/dxvk-d3d11-%s.dll" % a),
                        "dxvk/%s/dxgi.dll" % a: parts / ("windows/dxvk-dxgi-%s.dll" % a)})
        bad = problems("linux", app) + problems("windows", win)
        for f in ("lib/launcher/libSDL3.so.0", "source/XRC/xrc", "patches/demo-levels/patch.json", "LICENSE", "toolchain/bin/clang", "toolchain/bin/ld", "toolchain/bin/ld.lld", "toolchain/android/usr/include/jni.h", "android/AndroidManifest.bin"):
            if f not in app:
                bad.append("linux: no " + f)
        for f in ("lib/uwp/d3d9on11.dll", "lib/uwp/libvkd3d-shader-1.dll", "lib/uwp/SDL3.dll", "lib/uwp/libwindowsapp.a", "lib/uwp/libxinputuap.a", "licenses/MinGW-w64-import-libs.txt"):
            for platform, files in (("linux", app), ("windows", win)):
                if f not in files:
                    bad.append(platform + ": no " + f)
        if "toolchain/licenses/MinGW-w64-COPYING.txt" not in win:
            bad.append("windows: no toolchain/licenses/MinGW-w64-COPYING.txt")
        if bad:
            sys.exit("%d problems:\n  " % len(bad) + "\n  ".join(bad))
        appimage(app, version, parts, tmp, out / (name + "-x86_64.AppImage"))
        with open(out / (name + "-linux.tar.gz"), "wb") as raw, gzip.GzipFile("", "wb", 6, raw, 0) as gz, tarfile.open(fileobj=gz, mode="w") as t:
            for f, p in sorted(linux.items()):
                tar(t, name + "/" + f, p)
        zip_file(out / (name + "-windows.zip"), {name + "/" + f: p for f, p in win.items()})
        with tarfile.open(out / (name + "-library-sources.tar"), "w") as t:
            for f, p in folder(parts / "sources").items():
                tar(t, "library-sources/" + f, p, 0o644)
        zip_file(out / "mad2recomp-patches.zip", packs, zipfile.ZIP_STORED)
        zip_file(out / "developer-packs.zip", folder(ROOT / "tools/content/base-packs", "tools/content/base-packs/"), zipfile.ZIP_STORED)
    sums = []
    for p in sorted(out.iterdir()):
        with p.open("rb") as h:
            sums.append("%s  %s\n" % (hashlib.file_digest(h, "sha256").hexdigest(), p.name))
        print("%-45s %7.1f MB" % (p.name, p.stat().st_size / 1e6))
    (out / "SHA256SUMS").write_text("".join(sums))


if __name__ == "__main__":
    main()
