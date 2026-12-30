package main

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path"
	"path/filepath"
	"runtime"
	"sort"
	"strings"
	"time"

	"mad2launcher/iga"
)

// The Android app: the same translated code, compiled for the phone's 64-bit ARM processor into libmain.so, in an APK with SDL's activity.
// It is made here, from the player's own copy, like the PC program; android/ has the finished parts (SDL, DXVK, vkd3d-shader, the manifest).

const phoneFiles = "/sdcard/Android/data/recomp.mad2/files"
const androidHelp = "Making the Android app needs the compiler folder of the release (toolchain/android), or an Android NDK (sdkmanager \"ndk;27.2.12479018\"; ANDROID_HOME or ANDROID_NDK_HOME names its folder)."

var androidLibs = []string{"libSDL3.so", "libdxvk_d3d9.so", "libdxvk_d3d9_sarek.so", "libvkd3d-shader.so"}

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
	for _, l := range androidLibs {
		if !exists(filepath.Join(root, "android", "lib", abi, l)) {
			return t, fmt.Errorf("android/lib/%s/%s is missing (tools/android/build_libs.sh makes it)", abi, l)
		}
	}
	own := os.Getenv("MAD2_TOOLCHAIN") // developers: another one than the package's
	if own == "" {
		own = filepath.Join(root, "toolchain")
	}
	if sys := filepath.Join(own, "android"); abi == "arm64-v8a" && exists(sys) {
		t.cc = filepath.Join(own, "bin", "clang"+exeSuffix())
		t.link = []string{t.cc, "--target=" + target, "--sysroot=" + sys, "-rtlib=compiler-rt", "-unwindlib=libunwind", "-fuse-ld=" + filepath.Join(own, "bin", "ld.lld"+exeSuffix())}
		return t, nil
	}
	ndk := os.Getenv("ANDROID_NDK_HOME")
	if ndk == "" {
		ndk = newest(filepath.Join(androidSDK(), "ndk", "*"))
	}
	t.cc = newest(filepath.Join(ndk, "toolchains", "llvm", "prebuilt", "*", "bin", "clang"+exeSuffix()))
	if ndk == "" || t.cc == "" {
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

// makeAPK packs and signs the app.
func makeAPK(root, abi, lib string) error {
	k, err := loadApkKey(root)
	if err != nil {
		return err
	}
	dir := filepath.Join(root, "android")
	files := [][2]string{{"resources.arsc", filepath.Join(dir, "resources.arsc")}, {"AndroidManifest.xml", filepath.Join(dir, "AndroidManifest.bin")}, {"classes.dex", filepath.Join(dir, "classes.dex")}, {"lib/" + abi + "/libmain.so", lib}}
	for _, l := range androidLibs {
		files = append(files, [2]string{"lib/" + abi + "/" + l, filepath.Join(dir, "lib", abi, l)})
	}
	to := apkPath(root, abi)
	if err := os.MkdirAll(filepath.Dir(to), 0o755); err != nil {
		return err
	}
	if err := writeAPK(to+".new", files, k); err != nil {
		return err
	}
	return os.Rename(to+".new", to)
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

// phoneReadsBC tells from Android's own report ("cmd gpu vkjson") whether the phone can run DXVK (Vulkan 1.3) with the game's own textures.
// The formats count, not the feature textureCompressionBC: PowerVR has the one without the other. Anything unclear is a no.
func phoneReadsBC(js []byte) bool {
	var r struct {
		Devices []struct {
			Properties struct {
				APIVersion uint32 `json:"apiVersion"`
			} `json:"properties"`
			Formats [][2]json.RawMessage `json:"formats"`
		} `json:"devices"`
	}
	if json.Unmarshal(js, &r) != nil {
		return false
	}
	for _, d := range r.Devices {
		if d.Properties.APIVersion < 1<<22|3<<12 {
			continue
		}
		found := 0
		for _, f := range d.Formats {
			var id int
			var p struct {
				Optimal uint32 `json:"optimalTilingFeatures"`
			}
			if json.Unmarshal(f[0], &id) == nil && json.Unmarshal(f[1], &p) == nil && (id == 133 || id == 135 || id == 137) && p.Optimal&1 != 0 { // VK_FORMAT_BC1_RGBA, BC2, BC3 UNORM; can be sampled
				found++
			}
		}
		if found == 3 {
			return true
		}
	}
	return false
}

// modFiles lists the recomp's Lua mods for the phone, without mods/data: that holds each device's own enabled list and mod settings.
func modFiles(root string) ([][2]string, error) {
	dir := modsDir(root)
	l, err := os.ReadDir(dir)
	if os.IsNotExist(err) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	var out [][2]string
	for _, e := range l {
		n := e.Name()
		if n == "data" || strings.HasPrefix(n, ".") {
			continue
		}
		out = append(out, [2]string{filepath.Join(dir, n), "mods/" + n})
	}
	return out, nil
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
func toPhone(root, abi string, cfg Config, progress func(int, string), cancel func() bool) error {
	adb := findAdb(root, cfg)
	if adb == "" {
		return errors.New("Google's adb tool is missing: download the SDK Platform-Tools (" + platformTools + "), unpack them and choose their folder")
	}
	ctx, stop := context.WithCancel(context.Background())
	defer stop()
	go func() { // a copy of a gigabyte can be stopped, too
		for ctx.Err() == nil {
			if cancel() {
				stop()
			}
			time.Sleep(200 * time.Millisecond)
		}
	}()
	run := func(args ...string) error {
		c := toolCommand(ctx, adb, args...)
		if msg, err := c.CombinedOutput(); ctx.Err() != nil {
			return ctx.Err()
		} else if err != nil {
			return fmt.Errorf("adb %s: %v\n%s", args[0], err, tail(msg, 800))
		}
		return nil
	}
	if !exists(apkPath(root, abi)) {
		return errors.New("the app is not made yet: press Make first (command line: --build --android)")
	}
	gd := findGameDir(root, cfg)
	if gd == "" || !exists(filepath.Join(gd, "Mad2Demo.exe")) {
		return errors.New("the phone gets the installed game: use Install in the launcher first, then choose that folder as the Game folder")
	}
	if err := run("get-state"); err != nil {
		return fmt.Errorf("no phone: switch on USB debugging on it, connect it, and allow this computer there (%v)", err)
	}
	env, err := launchEnv(root, cfg)
	if err != nil {
		return err
	}
	// A phone that cannot read the PC's textures, or has no Vulkan 1.3 for DXVK, gets ETC2 ones and DXVK-Sarek; the others keep the game's own.
	cache, etc2 := &etc2Cache{}, true
	if js, err := toolCommand(ctx, adb, "shell", "cmd", "gpu", "vkjson").Output(); err == nil {
		etc2 = !phoneReadsBC(js)
	}
	if e := os.Getenv("MAD2_PHONE_ETC2"); e != "" { // tests: 1 or 0
		etc2 = e != "0"
	}
	if etc2 {
		progress(0, "converting textures for the phone")
		if cache, err = prepareETC2Phone(gd, func(msg string) { progress(0, msg) }, cancel); errors.Is(err, iga.ErrCancelled) {
			return iga.ErrCancelled
		} else if err != nil {
			return fmt.Errorf("converting textures: %w", err)
		}
		if err := prepareIconsETC2(root, cfg, func(msg string) { progress(0, msg) }); err == nil {
			env = setEnv(env, "MAD2_ICONS_FILE", sp(cfg.iconsETC2File(root)))
		} else {
			progress(0, "button pictures not converted: "+err.Error())
		}
		progress(0, "converting first-game textures for the phone")
		if env, err = rewriteFirstGameEnvETC2(env, 0, func(msg string) { progress(0, msg) }, cancel); errors.Is(err, iga.ErrCancelled) {
			return iga.ErrCancelled
		} else if err != nil {
			return fmt.Errorf("converting first-game textures: %w", err)
		}
	}
	text, push := phoneSettings(env)
	if etc2 {
		text += "DXVK_SAREK_ETC2=1\n"
	}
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
	mods, err := modFiles(root)
	if err != nil {
		return err
	}
	push = append(push, mods...)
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
	progress(0, "installing the app")
	if err := run("install", "-r", apkPath(root, abi)); err != nil {
		return err
	}
	batch := map[string][]string{} // folder on the phone: files (file by file, so that linked ones arrive as what they point to)
	for _, p := range push {
		if err := listFiles(p[0], p[1], batch); err != nil {
			return err
		}
	}
	// Replace the installed game's archive lists and pools by the converted
	// ETC2 ones; files that only exist in the converted overlay are added.
	overlay := map[string]string{}
	for rel, conv := range cache.overlay {
		overlay[filepath.Join(gd, filepath.FromSlash(rel))] = conv
	}
	haveDest := map[string]bool{}
	for d, files := range batch {
		for i, f := range files {
			haveDest[d+"/"+filepath.Base(f)] = true
			if conv, ok := overlay[f]; ok {
				files[i] = conv
			}
		}
	}
	for rel, conv := range cache.overlay {
		d := "game/" + path.Dir(rel)
		dest := d + "/" + path.Base(rel)
		if haveDest[dest] {
			continue
		}
		batch[d] = append(batch[d], conv)
		haveDest[dest] = true
	}
	var order []string
	for d := range batch {
		order = append(order, d)
	}
	sort.Strings(order)
	size := func(files []string) (n int64) {
		for _, f := range files {
			if st, err := os.Stat(f); err == nil {
				n += st.Size()
			}
		}
		return n
	}
	var total, done int64
	for _, d := range order {
		total += size(batch[d])
	}
	for _, d := range order {
		if err := run("shell", "mkdir", "-p", phoneFiles+"/"+d); err != nil {
			return err
		}
		for l := batch[d]; len(l) > 0; {
			n, now := 1, size(l[:1])
			for n < min(len(l), 50) && now < 100<<20 { // (progress moves after each of these)
				now += size(l[n : n+1])
				n++
			}
			progress(int(done*100/max(1, total)), fmt.Sprintf("%.1f of %.1f GB, %s", float64(done)/1e9, float64(total)/1e9, d))
			if err := run(append(append([]string{"push", "--sync"}, l[:n]...), phoneFiles+"/"+d+"/")...); err != nil {
				return fmt.Errorf("copying %s: %v (is there enough space on the phone?)", d, err)
			}
			l, done = l[n:], done+now
		}
	}
	// adb keeps the PC's file rights; the app is another user than adb
	for _, d := range []string{"game", "input", "override", "extra", "mods", "settings.txt", "my-settings.txt", "saves"} { // saves: copied there by hand
		_ = run("shell", "chmod", "-R", "a+rwX", phoneFiles+"/"+d)
	}
	progress(100, "ready: start Mad2 Recomp on the phone")
	return nil
}
