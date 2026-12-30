package main

// Xbox/UWP game package builder: builds the MAD2_UWP x64 runtime from the
// translated modules, then packs the installed .pieces game, the translated
// module images, the renderer/vkd3d DLLs and the default override into one
// streaming Appx signed with the player's certificate.  The translated code
// and the game data come from the player's own copy and are not distributed
// with the launcher.

import (
	"context"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"runtime"
	"sort"
	"strings"
	"sync"
)

const (
	uwpBackendOwn        = "own"
	uwpBackendSdl3       = "sdl3"
	uwpBackendSdl3Marker = "uwp-backend-sdl3.txt"
)

// normalizeUwpBackend maps the --xbox-backend flag to the two supported
// backend names. The built-in backend stays the default.
func normalizeUwpBackend(s string) (string, error) {
	switch strings.ToLower(strings.TrimSpace(s)) {
	case "", "own", "builtin", "default":
		return uwpBackendOwn, nil
	case "sdl3", "sdl":
		return uwpBackendSdl3, nil
	default:
		return "", fmt.Errorf("unknown Xbox backend %q (use own or sdl3)", s)
	}
}

func uwpAddPackageFile(list *[]uwpStreamInput, name, path string, compress bool) error {
	st, err := os.Stat(path)
	if err != nil {
		return err
	}
	if st.IsDir() {
		return fmt.Errorf("%s is a directory", path)
	}
	*list = append(*list, uwpStreamInput{
		Name:     name,
		Size:     st.Size(),
		Compress: compress,
		Open:     func() (io.ReadCloser, error) { return os.Open(path) },
	})
	return nil
}

// uwpRedirectsText writes the same tab-separated redirects.txt format the
// installed desktop copy gets from writeRedirects.
func uwpRedirectsText(rs []PatchRedirect) ([]byte, error) {
	var b strings.Builder
	for _, r := range rs {
		if strings.ContainsAny(r.From+r.To+r.Var, "\t\n") || r.From == "" || r.To == "" {
			return nil, fmt.Errorf("bad redirect %q -> %q", r.From, r.To)
		}
		b.WriteString(r.From + "\t" + r.To)
		if r.Var != "" {
			fmt.Fprintf(&b, "\t%s\t%d", r.Var, r.Value)
		}
		b.WriteString("\n")
	}
	if b.Len() == 0 {
		return nil, nil
	}
	return []byte(b.String()), nil
}

// planUwpGamePackage collects the package layout: the manifest and logo, the
// UWP runtime, d3d9on11/vkd3d-shader/SDL3 DLLs, the installed game folder
// (without saves or mad2-install.json), the translated module images and the
// override-retail folder with default engine settings and install redirects.
// backend selects the runtime's default Xbox backend and, for sdl3, adds the
// package marker file that asks the runtime to use the optional SDL3 backend.
func planUwpGamePackage(root, gameDir, runtimeExe, backend string) ([]uwpStreamInput, error) {
	backend, err := normalizeUwpBackend(backend)
	if err != nil {
		return nil, err
	}
	if gameDir == "" {
		return nil, errors.New("no game folder: press Install first and pass the finished folder with --game")
	}
	in := readInstall(gameDir)
	if in == nil {
		return nil, errors.New("the Xbox package needs an installed game folder: press Install first, choose that folder as Game folder, then run --build --xbox")
	}
	if !in.Complete {
		return nil, errors.New("the installed game folder is not finished: press Install to continue it first")
	}
	demoExe := filepath.Join(gameDir, "Mad2Demo.exe")
	if st, err := os.Stat(demoExe); err != nil || st.IsDir() {
		return nil, errors.New("the installed game folder has no Mad2Demo.exe: choose the installed copy as Game folder")
	}
	var files []uwpStreamInput

	manifestPath := filepath.Join(root, "source", "uwp", "AppxManifestGame.xml")
	manifest, err := os.ReadFile(manifestPath)
	if err != nil {
		return nil, err
	}
	m, err := parseAppxManifest(manifest)
	if err != nil {
		return nil, fmt.Errorf("%s: %v", manifestPath, err)
	}
	if strings.TrimSpace(m.Identity.Publisher) != uwpPublisher {
		return nil, fmt.Errorf("%s: Publisher %q is not %q", manifestPath, m.Identity.Publisher, uwpPublisher)
	}
	files = append(files, uwpStreamInput{Name: "AppxManifest.xml", Data: manifest})
	logo, err := os.ReadFile(filepath.Join(root, "source", "uwp", "Assets", "StoreLogo.png"))
	if err != nil {
		return nil, err
	}
	files = append(files, uwpStreamInput{Name: "Assets/StoreLogo.png", Data: logo})

	if err := uwpAddPackageFile(&files, "Mad2Uwp.exe", runtimeExe, true); err != nil {
		return nil, fmt.Errorf("UWP runtime: %w", err)
	}
	for _, dll := range []string{"d3d9on11.dll", "libvkd3d-shader-1.dll", "SDL3.dll"} {
		p := filepath.Join(root, "lib", "uwp", dll)
		if err := uwpAddPackageFile(&files, dll, p, true); err != nil {
			return nil, fmt.Errorf("%s (use a complete release download, or rebuild the UWP libraries with tools/uwp/build_*.sh): %w", p, err)
		}
	}
	if backend == uwpBackendSdl3 {
		files = append(files, uwpStreamInput{
			Name: uwpBackendSdl3Marker,
			Data: []byte("SDL3-UWP backend requested.\nDelete this file and rebuild the package for the built-in Xbox backend.\n"),
		})
	}

	// The installed copy: every top-level entry except saves* and
	// mad2-install.json goes under game/, as the Android phone copy does.
	top, err := os.ReadDir(gameDir)
	if err != nil {
		return nil, err
	}
	gameFiles := 0
	for _, e := range top {
		n := e.Name()
		low := strings.ToLower(n)
		if n == installFile || strings.HasPrefix(low, "saves") {
			continue
		}
		base := filepath.Join(gameDir, n)
		err := filepath.WalkDir(base, func(path string, d fs.DirEntry, werr error) error {
			if werr != nil {
				return werr
			}
			if d.IsDir() {
				return nil
			}
			if d.Type()&os.ModeSymlink != 0 {
				return fmt.Errorf("installed game contains a symlink: %s", path)
			}
			if !d.Type().IsRegular() {
				return nil
			}
			rel, err := filepath.Rel(gameDir, path)
			if err != nil {
				return err
			}
			if err := uwpAddPackageFile(&files, "game/"+filepath.ToSlash(rel), path, false); err != nil {
				return err
			}
			gameFiles++
			return nil
		})
		if err != nil {
			return nil, err
		}
	}
	if gameFiles == 0 {
		return nil, fmt.Errorf("%s has no game files", gameDir)
	}

	// Rebased module images read by the translated runtime through MAD2_RECOMP_DIR.
	// fmod.dll here is the image the runtime maps (the 91-byte fmod.txt patch is
	// applied only to build/images/fmod.dll for the translator, never to this one).
	man, err := readManifest(root)
	if err != nil {
		return nil, err
	}
	moduleNames := make([]string, 0, len(man.Modules))
	for name := range man.Modules {
		moduleNames = append(moduleNames, name)
	}
	sort.Strings(moduleNames)
	seenMod := map[string]bool{}
	for _, name := range moduleNames {
		mf := man.Modules[name].File
		low := strings.ToLower(mf)
		if seenMod[low] {
			continue
		}
		seenMod[low] = true
		p := filepath.Join(root, "input", "recomp-retail", mf)
		if err := uwpAddPackageFile(&files, "input/recomp-retail/"+mf, p, true); err != nil {
			return nil, fmt.Errorf("%s (build the game once first): %w", p, err)
		}
	}

	alchemyPath := filepath.Join(root, "override-retail", "alchemy.xml")
	alchemy, err := os.ReadFile(alchemyPath)
	if os.IsNotExist(err) {
		alchemy = []byte(engineSettings())
	} else if err != nil {
		return nil, err
	}
	files = append(files, uwpStreamInput{Name: "override-retail/alchemy.xml", Data: alchemy, Compress: true})
	redirects, err := uwpRedirectsText(in.Redirects)
	if err != nil {
		return nil, err
	}
	if redirects != nil {
		files = append(files, uwpStreamInput{Name: "override-retail/redirects.txt", Data: redirects, Compress: true})
	}
	return files, nil
}

// ---- UWP runtime build -------------------------------------------------------

func uwpHasLib(mingwLib, gccLib, lib string) bool {
	if exists(filepath.Join(mingwLib, "lib"+lib+".a")) {
		return true
	}
	return gccLib != "" && exists(filepath.Join(gccLib, "lib"+lib+".a"))
}

func uwpStripTool(root string) string {
	if runtime.GOOS == "windows" {
		for _, p := range []string{
			filepath.Join(root, "toolchain", "bin", "llvm-strip.exe"),
			filepath.Join(root, "toolchain", "bin", "strip.exe"),
		} {
			if exists(p) {
				return p
			}
		}
	}
	return firstTool("x86_64-w64-mingw32-strip", "llvm-strip", "strip")
}

// sourcePathForThisSystem reports whether a recorded source game folder is
// usable here. The Linux launcher stores absolute POSIX paths such as /games/...;
// on Windows those start with a slash but have no drive, so the Windows
// launcher must use the translated game code already in the recomp folder.
func sourcePathForThisSystem(p string) bool {
	return sourcePathForSystem(runtime.GOOS, p, exists)
}

func sourcePathForSystem(goos, p string, exists func(string) bool) bool {
	if p == "" {
		return false
	}
	if goos == "windows" && strings.HasPrefix(p, "/") {
		return false
	}
	return exists(p)
}

func translatedModuleNames(root string, man dllManifest) ([]string, error) {
	names := make([]string, 0, len(man.Modules))
	for name, mod := range man.Modules {
		if !exists(filepath.Join(root, "build", "gen", name, "xrc_table.c")) ||
			!exists(filepath.Join(root, "input", "recomp-retail", mod.File)) {
			return nil, fmt.Errorf("the translated game code is missing (build the game once, or keep the original retail folder available): %s / %s", name, mod.File)
		}
		names = append(names, name)
	}
	sort.Strings(names)
	return names, nil
}

// buildUwpRuntime compiles the translated game modules, Lua, the runtime and
// the UWP host/audio/CRT layer with the store import libraries and patches the
// PE for UWP.  sourceGame is the original retail copy used for DLL translation;
// if it is gone but the translated modules were already built, those are used.
func buildUwpRuntime(root, sourceGame string, jobs int, progress func(int, string), cancel func() bool) (string, error) {
	if progress == nil {
		progress = func(int, string) {}
	}
	if cancel == nil {
		cancel = func() bool { return false }
	}
	if jobs < 1 {
		jobs = runtime.NumCPU()
	}
	if abs, err := filepath.Abs(root); err == nil {
		root = abs
	}
	check := func() error {
		if cancel() {
			return errors.New("stopped")
		}
		return nil
	}
	clang, ld, mingwLib, gccLib, err := findUwpTools(root)
	if err != nil {
		return "", err
	}
	progress(0, "preparing the translated game code")
	man, err := readManifest(root)
	if err != nil {
		return "", err
	}
	names := make([]string, 0, len(man.Modules))
	if sourcePathForThisSystem(sourceGame) {
		images, err := prepareImages(root, sourceGame, man)
		if err != nil {
			return "", err
		}
		for name := range images {
			names = append(names, name)
		}
		sort.Strings(names)
		ctx := context.Background()
		if err := translate(ctx, root, names, images, jobs, check); err != nil {
			return "", err
		}
	} else {
		if sourceGame != "" {
			fmt.Fprintf(os.Stderr, "mad2launcher: source game folder %s is not usable on this system; using the translated build already here\n", sourceGame)
		}
		var err error
		names, err = translatedModuleNames(root, man)
		if err != nil {
			return "", err
		}
	}
	if len(names) == 0 {
		return "", errors.New("no game modules found")
	}

	srcRoot := filepath.Join(root, "source")
	obj := filepath.Join(root, "build", "obj-uwp")
	if err := os.MkdirAll(obj, 0o755); err != nil {
		return "", err
	}
	target := append([]string{clang}, uwpTargetFlags(root, mingwLib)...)
	base := append(append([]string{}, target...), "-msse2", "-fno-strict-aliasing", "-fwrapv", "-w", "-ffunction-sections", "-fdata-sections")
	gameFlags := append(append([]string{}, base...),
		"-DXRC_NATIVE_TLS=1", "-fno-emulated-tls", "-ffp-contract=off", "-fno-delete-null-pointer-checks",
		"-DMAD2_NATIVE32=1", "-DXRC_NO_FIXED_BASE", "-DMAD2_UWP")
	incDirs := []string{
		filepath.Join(srcRoot, "XRC", "include"),
		filepath.Join(srcRoot, "XRC", "examples", "linux-i386", "runtime"),
		filepath.Join(srcRoot, "runtime"),
		filepath.Join(srcRoot, "third_party", "include"),
		filepath.Join(srcRoot, "third_party", "include", "vkd3d"),
	}
	for _, d := range incDirs {
		gameFlags = append(gameFlags, "-I", d)
	}
	var us []unit
	add := func(c, o string, flags []string, more ...string) {
		us = append(us, unit{src: c, obj: o, cmd: append(append(append([]string{}, flags...), more...), "-MMD", "-MF", o+".d", "-c", c, "-o", o)})
	}
	addModule := func(name, dir string) error {
		pages, _ := filepath.Glob(filepath.Join(dir, "src", "*.c"))
		if len(pages) == 0 {
			return fmt.Errorf("no translated code in %s", dir)
		}
		sort.Strings(pages)
		for _, c := range pages {
			add(c, filepath.Join(obj, name, strings.TrimSuffix(filepath.Base(c), ".c")+".o"), gameFlags, "-O1")
		}
		var defs []string
		for _, s := range []string{"xrc_fns", "xrc_nfns", "xrc_overrides", "xrc_noverrides", "xrc_entry", "xrc_hash_ranges", "xrc_nhash_ranges", "xrc_data_hash"} {
			defs = append(defs, "-D"+s+"="+s+"_"+name)
		}
		add(filepath.Join(dir, "xrc_table.c"), filepath.Join(obj, name, "xrc_table.o"), gameFlags, append(defs, "-O1")...)
		return nil
	}
	for _, name := range names {
		if err := addModule(name, filepath.Join(root, "build", "gen", name)); err != nil {
			return "", err
		}
	}
	if err := addModule("Mad2_exe", filepath.Join(srcRoot, "demo-exe")); err != nil {
		return "", err
	}
	if exists(hotUnit(root)) {
		add(hotUnit(root), filepath.Join(obj, "hot", "hot.o"), gameFlags, "-O2")
	}
	add(filepath.Join(srcRoot, "runtime", "linux_runtime64.c"), filepath.Join(obj, "runtime.o"),
		gameFlags, "-O2", "-Wno-return-mismatch")
	luaDir := filepath.Join(srcRoot, "runtime", "third_party", "lua")
	luaFiles, _ := filepath.Glob(filepath.Join(luaDir, "*.c"))
	sort.Strings(luaFiles)
	for _, c := range luaFiles {
		n := filepath.Base(c)
		if n == "lua.c" || n == "luac.c" || n == "onelua.c" || n == "ltests.c" {
			continue
		}
		flags := append(append([]string{}, base...), "-O2", "-DMAD2_UWP", "-include", filepath.Join(srcRoot, "uwp", "uwp_lua_compat.h"), "-I", luaDir)
		add(c, filepath.Join(obj, "lua", strings.TrimSuffix(n, ".c")+".o"), flags)
	}
	hostFlags := append(append([]string{}, target...), "-O2", "-DMAD2_UWP", "-w")
	add(filepath.Join(srcRoot, "uwp", "uwp_crt_stubs.c"), filepath.Join(obj, "uwp_crt_stubs.o"), hostFlags)
	add(filepath.Join(srcRoot, "uwp", "uwp_pthread.c"), filepath.Join(obj, "uwp_pthread.o"), hostFlags)
	cppFlags := append(append([]string{}, target...), "-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti",
		"-fno-threadsafe-statics", "-fno-stack-protector", "-fno-asynchronous-unwind-tables", "-ffunction-sections", "-fdata-sections", "-w")
	add(filepath.Join(srcRoot, "uwp", "uwp_game.cpp"), filepath.Join(obj, "uwp_game.o"),
		append(append([]string{}, cppFlags...), "-I", filepath.Join(srcRoot, "third_party", "include")))
	add(filepath.Join(srcRoot, "uwp", "uwp_sound.cpp"), filepath.Join(obj, "uwp_sound.o"),
		append(append([]string{}, cppFlags...), "-I", filepath.Join(srcRoot, "third_party", "include")))

	var todo []unit
	var total, done int64
	for _, u := range us {
		if u.fresh() {
			continue
		}
		if err := check(); err != nil {
			return "", err
		}
		st, err := os.Stat(u.src)
		if err != nil {
			return "", err
		}
		u.size = st.Size() + 1
		total += u.size
		todo = append(todo, u)
	}
	sort.Slice(todo, func(i, j int) bool { return todo[i].size > todo[j].size })
	progress(5, "compiling the UWP runtime")
	var mu sync.Mutex
	if err := parallel(jobs, len(todo), func(i int) error {
		u := todo[i]
		if err := check(); err != nil {
			return err
		}
		if err := os.MkdirAll(filepath.Dir(u.obj), 0o755); err != nil {
			return err
		}
		cmd := toolCommand(context.Background(), u.cmd[0], u.cmd[1:]...)
		out, err := cmd.CombinedOutput()
		if err != nil {
			if e := check(); e != nil {
				return e
			}
			if strings.Contains(string(out), "file not found") {
				return fmt.Errorf("%s\nCompiling %s: %s", uwpMingwHelp, filepath.Base(u.src), tail(out, 1500))
			}
			return fmt.Errorf("compiling %s: %v\n%s", filepath.Base(u.src), err, tail(out, 1500))
		}
		if err := os.WriteFile(u.obj+".cmd", []byte(strings.Join(u.cmd, "\n")), 0o644); err != nil {
			return err
		}
		mu.Lock()
		done += u.size
		progress(5+int(done*60/max(1, total)), "compiling the UWP runtime")
		mu.Unlock()
		return nil
	}); err != nil {
		return "", err
	}

	if err := check(); err != nil {
		return "", err
	}
	progress(70, "linking the UWP runtime")
	exe := filepath.Join(obj, "Mad2Uwp.exe")
	lf := filepath.Join(obj, "link.txt")
	var list strings.Builder
	for _, u := range us {
		fmt.Fprintf(&list, "\"%s\"\n", filepath.ToSlash(u.obj))
	}
	if err := os.WriteFile(lf, []byte(list.String()), 0o644); err != nil {
		return "", err
	}
	link := []string{"-m", "i386pep", "--subsystem", "windows:6.02", "--gc-sections", "-o", exe,
		filepath.Join(mingwLib, "crt2.o"), "@" + lf, "-L", uwpOwnLib(root), "-L", mingwLib}
	if gccLib != "" {
		link = append(link, "-L", gccLib)
	}
	link = append(link, "--start-group")
	for _, l := range []string{"windowsapp", "xinputuap", "mingw32", "mingwex", "moldname"} {
		if uwpHasLib(mingwLib, gccLib, l) || uwpHasLib(uwpOwnLib(root), "", l) {
			link = append(link, "-l"+l)
		}
	}
	if gccLib != "" && exists(filepath.Join(gccLib, "libgcc.a")) {
		link = append(link, "-lgcc", "-lgcc_eh")
	} else if p := findUwpBuiltins(root); p != "" {
		link = append(link, p)
	}
	if l := uwpCrtLink(func(l string) bool { return uwpHasLib(mingwLib, gccLib, l) }); l != "" {
		link = append(link, l)
	}
	link = append(link, "-lwindowsapp", "--end-group")
	cmd := toolCommand(context.Background(), ld, link...)
	if out, err := cmd.CombinedOutput(); err != nil {
		return "", fmt.Errorf("could not link the Xbox runtime with the selected toolchain. %s\n%v\n%s", uwpMingwHelp, err, tail(out, 2000))
	}

	progress(78, "stripping and patching the UWP runtime")
	if st := uwpStripTool(root); st != "" {
		tmp := exe + ".stripped"
		c := toolCommand(context.Background(), st, "--strip-all", "-o", tmp, exe)
		if out, err := c.CombinedOutput(); err == nil {
			if err := os.Rename(tmp, exe); err != nil {
				os.Remove(tmp)
				return "", err
			}
		} else {
			os.Remove(tmp)
			_ = out
		}
	}
	raw, err := os.ReadFile(exe)
	if err != nil {
		return "", err
	}
	if err := patchUwpPE(raw); err != nil {
		return "", err
	}
	if err := os.WriteFile(exe, raw, 0o755); err != nil {
		return "", err
	}
	return exe, nil
}

// buildUwpGame builds the runtime and then the signed game package.
func buildUwpGame(root, sourceGame, gameDir, outDir string, jobs int, backend string, progress func(int, string), cancel func() bool) (string, error) {
	if progress == nil {
		progress = func(int, string) {}
	}
	if cancel == nil {
		cancel = func() bool { return false }
	}
	backend, err := normalizeUwpBackend(backend)
	if err != nil {
		return "", err
	}
	if gameDir == "" {
		return "", errors.New("pass the installed game folder with --game FOLDER (press Install first)")
	}
	if in := readInstall(gameDir); in == nil || !in.Complete {
		return "", errors.New("the Xbox builder needs a finished install: press Install in the launcher and pass the finished folder with --game")
	}
	gameDir, err = filepath.Abs(gameDir)
	if err != nil {
		return "", err
	}
	outDir, err = filepath.Abs(outDir)
	if err != nil {
		return "", err
	}
	if inside(outDir, gameDir) {
		return "", errors.New("choose an Xbox output folder outside the installed game (set MAD2_UWP_OUT)")
	}
	for _, dll := range []string{"d3d9on11.dll", "libvkd3d-shader-1.dll", "SDL3.dll"} {
		if !exists(filepath.Join(root, "lib", "uwp", dll)) {
			return "", fmt.Errorf("the Xbox runtime file lib/uwp/%s is missing. Use a complete release download, or restore the UWP files from the release", dll)
		}
	}
	exe, err := buildUwpRuntime(root, sourceGame, jobs, func(p int, msg string) { progress(p*80/100, msg) }, cancel)
	if err != nil {
		return "", err
	}
	if cancel() {
		return "", errors.New("stopped")
	}
	progress(82, "collecting the game files")
	files, err := planUwpGamePackage(root, gameDir, exe, backend)
	if err != nil {
		return "", err
	}
	var total int64
	for _, f := range files {
		if f.Open == nil {
			total += int64(len(f.Data))
		} else {
			total += f.Size
		}
	}
	k, err := loadUwpKey()
	if err != nil {
		return "", fmt.Errorf("could not open or create the private Xbox signing key in the launcher settings folder: %w", err)
	}
	if err := os.MkdirAll(outDir, 0o755); err != nil {
		return "", err
	}
	appx := filepath.Join(outDir, "Mad2Recomp.appx")
	progress(85, fmt.Sprintf("packing and signing %.1f GB", float64(total)/1e9))
	if _, err := writeUwpPackageStream(appx, files, k); err != nil {
		if errors.Is(err, errUwpSize) {
			return "", fmt.Errorf("the Xbox package must fit below 4 GiB (4,294,967,296 bytes). Try a smaller game install without optional data: %w", err)
		}
		return "", err
	}
	progress(96, "checking the finished package")
	if _, err := checkUwpPackageFile(appx); err != nil {
		return "", fmt.Errorf("finished package failed own check: %v", err)
	}
	if err := exportUwpCert(k, filepath.Join(outDir, "mad2recomp-uwp.cer")); err != nil {
		return "", err
	}
	if b, err := os.ReadFile(filepath.Join(root, "source", "uwp", "XBOX-SETUP.md")); err == nil {
		if err := os.WriteFile(filepath.Join(outDir, "XBOX-SETUP.md"), b, 0o644); err != nil {
			return "", err
		}
	} else {
		return "", err
	}
	progress(100, "ready")
	return appx, nil
}
