package main

import (
	"archive/zip"
	"compress/flate"
	"context"
	"errors"
	"fmt"
	"io"
	"os"
	"path"
	"path/filepath"
	"runtime"
	"sort"
	"strings"
)

// The Android app: the same translated code, compiled for the phone's 64-bit ARM processor into libmain.so, in an APK with SDL's activity.
// It is made here, from the player's own copy, like the PC program; android/ has the finished parts (SDL, DXVK, vkd3d-shader, the manifest).

const phoneFiles = "/sdcard/Android/data/recomp.mad2/files"
const androidHelp = "The Android app needs the Android SDK with an NDK, build-tools and a platform, and Java (sdkmanager \"ndk;27.2.12479018\" \"build-tools;36.1.0\" \"platforms;android-36\" \"platform-tools\"); ANDROID_HOME names its folder."

var androidTargets = map[string]string{"arm64-v8a": "aarch64-linux-android29", "x86_64": "x86_64-linux-android29"} // (x86_64: the emulator)

func apkPath(root, abi string) string {
	if abi == "x86_64" {
		return filepath.Join(root, "bin", "mad2-emulator.apk")
	}
	return filepath.Join(root, "bin", "mad2.apk")
}

func androidSDK() string {
	home, _ := os.UserHomeDir()
	for _, d := range []string{os.Getenv("ANDROID_HOME"), os.Getenv("ANDROID_SDK_ROOT"), filepath.Join(home, "Android", "Sdk"), filepath.Join(os.Getenv("LOCALAPPDATA"), "Android", "Sdk"), "/opt/android-sdk"} {
		if d != "" && exists(filepath.Join(d, "build-tools")) {
			return d
		}
	}
	return ""
}

// newest is the last match of a pattern whose folder names are versions (36.1.0 after 9.0.0).
func newest(pattern string) string {
	m, _ := filepath.Glob(pattern)
	key := func(s string) string {
		out, num := "", ""
		for _, r := range s + " " {
			if r >= '0' && r <= '9' {
				num += string(r)
				continue
			}
			if num != "" {
				out, num = out+fmt.Sprintf("%012s", num), ""
			}
			out += string(r)
		}
		return out
	}
	sort.Slice(m, func(i, j int) bool { return key(m[i]) < key(m[j]) })
	if len(m) == 0 {
		return ""
	}
	return m[len(m)-1]
}

func findAndroidTools(root, abi string) (buildTarget, error) {
	t := buildTarget{android: abi, out: filepath.Join(root, "build", "obj-android-"+abi, "libmain.so"), obj: filepath.Join(root, "build", "obj-android-"+abi)}
	target := androidTargets[abi]
	if target == "" {
		return t, errors.New("--abi is arm64-v8a (phones and tablets) or x86_64 (the emulator)")
	}
	for _, l := range []string{"libSDL3.so", "libdxvk_d3d9.so", "libvkd3d-shader.so"} {
		if !exists(filepath.Join(root, "android", "lib", abi, l)) {
			return t, fmt.Errorf("android/lib/%s/%s is missing (tools/android/build_libs.sh makes it)", abi, l)
		}
	}
	ndk := os.Getenv("ANDROID_NDK_HOME")
	if ndk == "" {
		ndk = newest(filepath.Join(androidSDK(), "ndk", "*"))
	}
	t.cc = newest(filepath.Join(ndk, "toolchains", "llvm", "prebuilt", "*", "bin", "clang"+exeSuffix()))
	if androidSDK() == "" || ndk == "" || t.cc == "" {
		return t, errNoTools{androidHelp}
	}
	t.link = []string{t.cc, "--target=" + target}
	return t, nil
}

func exeSuffix() string {
	if runtime.GOOS == "windows" {
		return ".exe"
	}
	return ""
}

// makeAPK packs and signs the app. The key is made on this computer once (build/android.keystore): an update installs over the app only with the same key.
func makeAPK(ctx context.Context, root, abi, lib string) error {
	sdk := androidSDK()
	bt, jar := newest(filepath.Join(sdk, "build-tools", "*")), newest(filepath.Join(sdk, "platforms", "android-*", "android.jar"))
	keytool := firstTool(filepath.Join(os.Getenv("JAVA_HOME"), "bin", "keytool"+exeSuffix()), "keytool")
	if bt == "" || jar == "" || keytool == "" {
		return errNoTools{androidHelp}
	}
	run := func(name string, args ...string) error {
		if msg, err := toolCommand(ctx, name, args...).CombinedOutput(); err != nil {
			return fmt.Errorf("%s: %v\n%s", filepath.Base(name), err, tail(msg, 1500))
		}
		return nil
	}
	dir := filepath.Join(root, "build", "apk-"+abi)
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return err
	}
	base, loose, aligned, done := filepath.Join(dir, "base.apk"), filepath.Join(dir, "loose.apk"), filepath.Join(dir, "aligned.apk"), filepath.Join(dir, "signed.apk")
	if err := run(filepath.Join(bt, "aapt2"+exeSuffix()), "link", "-o", base, "-I", jar, "--manifest", filepath.Join(root, "android", "AndroidManifest.xml")); err != nil {
		return err
	}
	files := [][2]string{{"classes.dex", filepath.Join(root, "android", "classes.dex")}, {"lib/" + abi + "/libmain.so", lib}}
	for _, l := range []string{"libSDL3.so", "libdxvk_d3d9.so", "libvkd3d-shader.so"} {
		files = append(files, [2]string{"lib/" + abi + "/" + l, filepath.Join(root, "android", "lib", abi, l)})
	}
	if err := addToZip(base, loose, files); err != nil {
		return err
	}
	if err := run(filepath.Join(bt, "zipalign"+exeSuffix()), "-f", "-P", "16", "4", loose, aligned); err != nil {
		return err
	}
	key := filepath.Join(root, "build", "android.keystore")
	if !exists(key) {
		if err := run(keytool, "-genkeypair", "-keystore", key, "-storepass", "android", "-alias", "k", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=recomp"); err != nil {
			return err
		}
	}
	signer := filepath.Join(bt, "apksigner")
	if runtime.GOOS == "windows" {
		signer += ".bat"
	}
	if err := run(signer, "sign", "--ks", key, "--ks-pass", "pass:android", "--out", done, aligned); err != nil {
		return err
	}
	if err := os.MkdirAll(filepath.Dir(apkPath(root, abi)), 0o755); err != nil {
		return err
	}
	return os.Rename(done, apkPath(root, abi))
}

func addToZip(from, to string, files [][2]string) error {
	r, err := zip.OpenReader(from)
	if err != nil {
		return err
	}
	defer r.Close()
	f, err := os.Create(to)
	if err != nil {
		return err
	}
	defer f.Close()
	w := zip.NewWriter(f)
	w.RegisterCompressor(zip.Deflate, func(o io.Writer) (io.WriteCloser, error) { return flate.NewWriter(o, flate.BestSpeed) })
	for _, e := range r.File {
		if err := w.Copy(e); err != nil {
			return err
		}
	}
	for _, e := range files {
		in, err := os.Open(e[1])
		if err != nil {
			return err
		}
		o, err := w.Create(e[0])
		if err == nil {
			_, err = io.Copy(o, in)
		}
		in.Close()
		if err != nil {
			return err
		}
	}
	if err := w.Close(); err != nil {
		return err
	}
	return f.Close()
}

// Settings of the PC's screen, input and graphics card: a phone has its own.
var notOnPhone = map[string]bool{"MAD2_WINDOW_SIZE": true, "MAD2_WINDOW_MODE": true, "MAD2_MONITOR": true, "MAD2_MONITOR_NAME": true, "MAD2_MONITOR_RECT": true, "MAD2_GPU": true,
	"MAD2_KEYBOARD_PAD": true, "MAD2_MOUSE_CAPTURE": true, "MAD2_NOVSYNC": true, "MAD2_FPS_LIMIT": true, "MAD2_TICK60": true, "MAD2_AA": true, "MAD2_RENDER_SCALE": true, "MAD2_SHADOW_RES": true, "MAD2_SHADOW_DIST": true, "MAD2_DRAW_DIST": true, "MAD2_LOD_DIST": true, "MAD2_LOOK": true,
	"MAD2_GAME_DIR": true, "MAD2_EXE_IMAGE": true, "MAD2_OVERRIDE_DIR": true, "MAD2_SAVE_DIR": true, "MAD2_ACH_FILE": true, "MAD2_AUDIO_OFF": true}

// phoneSettings turns the launcher's environment into the phone's settings.txt; own files that a setting names go to extra/ there.
func phoneSettings(env []string) (text string, push [][2]string) {
	var out []string
	for _, e := range env {
		k, v, _ := strings.Cut(e, "=")
		if !strings.HasPrefix(k, "MAD2_") || notOnPhone[k] {
			continue
		}
		if filepath.IsAbs(v) {
			to := "extra/" + filepath.Base(v)
			push = append(push, [2]string{v, to})
			v = to
		}
		out = append(out, k+"="+v)
	}
	sort.Strings(out)
	return "# written by the launcher (--phone); your own lines go into my-settings.txt next to this file, which wins\n" + strings.Join(out, "\n") + "\n", push
}

// listFiles adds src (a file or a folder, links followed) to the files for each folder of the phone; a file keeps its name.
func listFiles(src, dst string, batch map[string][]string) error {
	st, err := os.Stat(src)
	if err != nil {
		return err
	}
	if !st.IsDir() {
		batch[path.Dir(dst)] = append(batch[path.Dir(dst)], src)
		return nil
	}
	l, err := os.ReadDir(src)
	if err != nil {
		return err
	}
	for _, e := range l {
		if err := listFiles(filepath.Join(src, e.Name()), dst+"/"+e.Name(), batch); err != nil {
			return err
		}
	}
	return nil
}

// toPhone installs the app and copies what it needs over USB (adb). Saved games on the phone are left alone; a second run copies only what changed.
func toPhone(root, abi string, cfg Config) error {
	adb := firstTool("adb")
	if adb == "" {
		adb = filepath.Join(androidSDK(), "platform-tools", "adb"+exeSuffix())
	}
	run := func(show bool, args ...string) error {
		c := toolCommand(context.Background(), adb, args...)
		if show {
			c.Stdout, c.Stderr = os.Stdout, os.Stderr
			return c.Run()
		}
		if msg, err := c.CombinedOutput(); err != nil {
			return fmt.Errorf("adb %s: %v\n%s", args[0], err, tail(msg, 800))
		}
		return nil
	}
	if !exists(apkPath(root, abi)) {
		return errors.New("there is no bin/mad2.apk yet: --build --android makes it")
	}
	gd := findGameDir(root, cfg)
	if gd == "" || !exists(filepath.Join(gd, "Mad2Demo.exe")) {
		return errors.New("the phone gets the installed game: use Install in the launcher first, then choose that folder as the Game folder")
	}
	if err := run(false, "get-state"); err != nil {
		return fmt.Errorf("no phone: switch on USB debugging on it, connect it, and allow this computer there (%v)", err)
	}
	env, err := launchEnv(root, cfg)
	if err != nil {
		return err
	}
	text, push := phoneSettings(env)
	tmp, err := os.MkdirTemp("", "mad2-phone")
	if err != nil {
		return err
	}
	defer os.RemoveAll(tmp)
	settings := filepath.Join(tmp, "settings.txt")
	if err := os.WriteFile(settings, []byte(text), 0o644); err != nil {
		return err
	}
	push = append(push, [2]string{settings, "settings.txt"})
	for _, e := range env {
		if v, ok := strings.CutPrefix(e, "MAD2_OVERRIDE_DIR="); ok {
			push = append(push, [2]string{v, "override"})
		}
	}
	man, err := readManifest(root)
	if err != nil {
		return err
	}
	for _, m := range man.Modules {
		push = append(push, [2]string{filepath.Join(root, "input", "recomp-retail", m.File), "input/recomp-retail/" + m.File})
	}
	list, err := os.ReadDir(gd)
	if err != nil {
		return err
	}
	for _, e := range list {
		if n := strings.ToLower(e.Name()); !strings.HasPrefix(n, "saves") && n != "mad2-install.json" {
			push = append(push, [2]string{filepath.Join(gd, e.Name()), "game/" + e.Name()})
		}
	}
	sort.Slice(push, func(i, j int) bool { return push[i][1] < push[j][1] })
	fmt.Println("installing the app")
	if err := run(false, "install", "-r", apkPath(root, abi)); err != nil {
		return err
	}
	batch := map[string][]string{} // folder on the phone: files (file by file, so that linked ones arrive as what they point to)
	for _, p := range push {
		if err := listFiles(p[0], p[1], batch); err != nil {
			return err
		}
	}
	var order []string
	for d := range batch {
		order = append(order, d)
	}
	sort.Strings(order)
	for _, d := range order {
		fmt.Printf("copying %s (%d files)\n", d, len(batch[d]))
		if err := run(false, "shell", "mkdir", "-p", phoneFiles+"/"+d); err != nil {
			return err
		}
		for l := batch[d]; len(l) > 0; {
			n, size := min(len(l), 50), int64(0)
			for _, f := range l[:n] {
				if st, err := os.Stat(f); err == nil {
					size += st.Size()
				}
			}
			if err := run(size > 50<<20, append(append([]string{"push", "--sync"}, l[:n]...), phoneFiles+"/"+d+"/")...); err != nil {
				return fmt.Errorf("copying %s: %v (is there enough space on the phone?)", d, err)
			}
			l = l[n:]
		}
	}
	// adb keeps the PC's file rights; the app is another user than adb
	for _, d := range []string{"game", "input", "override", "extra", "settings.txt"} {
		_ = run(false, "shell", "chmod", "-R", "a+rwX", phoneFiles+"/"+d)
	}
	fmt.Println("ready: start Mad2 Recomp on the phone (its log: " + phoneFiles + "/mad2.log)")
	return nil
}
