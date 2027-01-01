// mad2launcher: a small SDL3 (via purego, no cgo) launcher for the Madagascar 2 native recomp.
//
//	mad2launcher [--root DIR] [--dry-run [--demo]] [--install DIR] [--screenshot out.bmp]

package main

import (
	"errors"
	"flag"
	"fmt"
	"os"
	"os/exec"
	"os/signal"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"syscall"
	"time"

	"mad2launcher/iga"
)

const (
	rRes = iota
	rWindow
	rMonitor
	rQuality
	rAA
	rScale
	rShaders
	rShadows
	rShadowDist
	rDrawDist
	rLodDist
	rCaves
	rVSync
	rCap
	rTick
	rAudio
	rLang
	rPad
	rIcons
	rGPU
	rHud
	rPatch
	rMods
	rProfile
	rDir
	rFirst
	rStory
	rExtra
	rPhone
	rDest
	rInstall
	rPlay
	rDemo // right of rPlay
	nRows
)

// lite is set at build time (-X main.lite=1) for playtest builds: no patch packs, no install.
var lite string

var rowLabels = [nRows]string{"Resolution", "Display mode", "Monitor", "Quality", "Anti-aliasing", "Render scale", "Shaders", "Shadows", "Shadow distance", "Draw distance", "Detail distance", "Water Caves", "VSync", "Frame cap", "Game logic", "Audio", "Language", "Keyboard", "Button icons", "Renderer", "HUD (ultrawide)", "Patches", "Mods", "Slow-PC profile", "Game folder", "First game", "First game level", "Extra languages", "Android phone", "Install to", "Install", "", ""}

const (
	winW, winH = 800, 974 // fits a screen 1080 high with a panel
	scale      = 2        // everything is laid out in 400x487 logical units
	rowY0      = 36
	rowH       = 12
	valX0      = 160
	valX1      = 388
)

// ---- running the game --------------------------------------------------------

type runner struct {
	mu          sync.Mutex
	cmd         *exec.Cmd
	running     bool
	userStopped bool
	started     time.Time
	status      string
	adding      bool // a language file is being made
	busy        bool // preparing patches before launch
	installing  bool
	instMsg     string
	jobName     string // what is running instead of an install (phone.go)
	instStop    bool
}

// occupied says what keeps the game files in use, "" when nothing does. Call with r.mu held.
func (r *runner) occupied() string {
	switch {
	case r.installing && r.jobName != "":
		return r.jobName + " is still running (row Android phone)."
	case r.installing:
		return "The install is still running; wait for it, or press Install to stop it."
	case r.running:
		return "The game is running."
	case r.adding:
		return "A language is being added; one moment."
	case r.busy:
		return "The game is starting."
	}
	return ""
}

func (r *runner) snapshot() (bool, time.Duration, string) {
	r.mu.Lock()
	defer r.mu.Unlock()
	var el time.Duration
	if r.running {
		el = time.Since(r.started)
	}
	return r.running, el, r.status
}

func (r *runner) setStatus(s string) { r.mu.Lock(); r.status = s; r.mu.Unlock() }

func (r *runner) start(root string, c Config) error {
	script := filepath.Join(root, variantRun[c.Variant])
	if use64 && runtime.GOOS == "windows" && c.Variant == 1 {
		script = recompPath(root, pcWin64)
	}
	if _, err := os.Stat(script); err != nil {
		return fmt.Errorf("missing %s", script)
	}
	if canBuild(root) && !recompBuilt(root) {
		return errors.New("the game program is not made yet - choose the Game folder and press Install")
	}
	env, err := launchEnv(root, c)
	if err != nil {
		return err
	}
	if gd := findGameDir(root, c); c.Variant == 1 && canBuild(root) && os.Getenv("MAD2_EXE_IMAGE") == "" && !exists(filepath.Join(gd, "Mad2Demo.exe")) {
		return errors.New("choose a folder at \"Install to\" and press Install first; the original game folder cannot be played directly")
	}
	logf, err := os.Create(filepath.Join(stateDir(), "last-run.log"))
	if err != nil {
		return err
	}
	cmd := gameCommand(script)
	cmd.Dir = root
	cmd.Env = env
	cmd.Stdout, cmd.Stderr = logf, logf
	setProcAttr(cmd)
	if err := cmd.Start(); err != nil {
		logf.Close()
		return err
	}
	r.mu.Lock()
	r.cmd, r.running, r.userStopped, r.started = cmd, true, false, time.Now()
	r.status = "Starting..."
	if exists(staleFile(root)) {
		r.status = "Starting the game program of the previous version. Press Out of date [Update] to renew it."
	}
	r.mu.Unlock()
	over := make(chan struct{})
	go followStory(root, c, over)
	go func() {
		err := cmd.Wait()
		close(over)
		logf.Close()
		r.mu.Lock()
		defer r.mu.Unlock()
		el := time.Since(r.started).Round(time.Second)
		r.running = false
		switch {
		case r.userStopped:
			r.status = fmt.Sprintf("Stopped after %s.", el)
		case err == nil:
			r.status = fmt.Sprintf("Game exited normally after %s.", el)
		default:
			code := -1
			if ee, ok := err.(*exec.ExitError); ok {
				code = ee.ExitCode()
			}
			if el < 60*time.Second {
				r.status = fmt.Sprintf("Game failed to start (code %d, %s). Try once more; if it stays so, please send the file last-run.log.", code, el)
				if why := whyEnded(logf.Name()); why != "" {
					r.status = fmt.Sprintf("Game failed to start (code %d): %s", code, why)
				}
			} else {
				r.status = fmt.Sprintf("Game exited with code %d after %s.", code, el)
			}
		}
	}()
	return nil
}

// install runs or continues an install; pressed again it stops it (what is finished stays). finished gets the folder on success.
func (r *runner) install(root string, c Config, finished chan<- string) {
	r.mu.Lock()
	defer r.mu.Unlock()
	if r.installing && r.jobName == "" {
		r.instStop = true
		r.status = "Stopping the install..."
		return
	}
	if why := r.occupied(); why != "" {
		r.status = why
		return
	}
	r.installing, r.instStop, r.instMsg = true, false, "starting"
	go func() {
		start := time.Now()
		stop := func() bool { r.mu.Lock(); defer r.mu.Unlock(); return r.instStop }
		note, err := prepareInstall(root, installSource(root, c), func(p int, now string) {
			r.mu.Lock()
			defer r.mu.Unlock()
			r.instMsg = fmt.Sprintf("%d%%", p)
			if !r.instStop {
				r.status = fmt.Sprintf("Step 1 of 2, making the game program: %d%%, %s", p, now)
			}
		}, stop)
		if err == nil {
			err = installGame(root, installSource(root, c), c.InstallDir, func(done, total int64, now string) {
				r.mu.Lock()
				defer r.mu.Unlock()
				r.instMsg = fmt.Sprintf("%d%%", done*100/max(1, total))
				if !r.instStop && now != "" {
					r.status = fmt.Sprintf("Step 2 of 2, installing: %.1f of %.1f GB, %s", float64(done)/1e9, float64(total)/1e9, now)
					if done == 0 && total <= 1 {
						r.status = "Step 2 of 2, installing: comparing the game files (this takes a moment)"
					}
				}
			}, stop)
		}
		r.mu.Lock()
		r.installing, r.instMsg = false, ""
		switch {
		case errors.Is(err, iga.ErrCancelled):
			r.status = "Install stopped. Press Install to continue where it was."
		case err != nil:
			r.status = "Install failed: " + err.Error()
		default:
			r.status = fmt.Sprintf("Installed in %s. Both launch buttons now use this copy. %s", time.Since(start).Round(time.Second), note)
		}
		r.mu.Unlock()
		if err == nil {
			finished <- c.InstallDir
		}
	}()
}

func (r *runner) stop() {
	r.mu.Lock()
	cmd := r.cmd
	run := r.running
	r.userStopped = true
	r.mu.Unlock()
	if !run || cmd == nil || cmd.Process == nil {
		return
	}
	pid := cmd.Process.Pid
	killTree(pid, false)
	time.AfterFunc(4*time.Second, func() { killTree(pid, true) })
}

func main() {
	runtime.LockOSThread()
	rootFlag := flag.String("root", "", "recomp folder (the one containing run.sh)")
	dry := flag.Bool("dry-run", false, "write the override and print the launch command, then exit")
	shot := flag.String("screenshot", "", "render one frame to this .bmp and exit (use SDL_VIDEODRIVER=offscreen)")
	shotSel := flag.Int("shot-select", 0, "row to highlight for --screenshot")
	shotMods := flag.Bool("shot-mods", false, "with --screenshot: the Mods page")
	shotPhone := flag.Bool("shot-phone", false, "with --screenshot: the Android phone page")
	mkPatch := flag.String("make-patch", "", "NAME ARCHIVE ENTRY NEWFILE: add NEWFILE as a delta of ENTRY inside ARCHIVE (relative to the game folder) to patches/NAME")
	mkGame := flag.String("patch-game", "retail", "game the new patch is for (retail|demo)")
	mkDesc := flag.String("patch-desc", "", "description for --make-patch")
	export := flag.String("export", "", "old name of --install")
	build := flag.Bool("build", false, "only make the game program from the game folder (the first step of the Install button)")
	buildWin := flag.Bool("windows", runtime.GOOS == "windows", "with --build: the Windows program")
	buildX64 := flag.Bool("x64", false, "with --build --windows: the 64-bit program (bin64)")
	buildAnd := flag.Bool("android", false, "with --build: the Android app, bin/mad2.apk (needs the Android SDK and NDK)")
	buildXbox := flag.Bool("xbox", false, "with --build: the experimental Xbox package (use --game with the finished install folder)")
	xboxBackend := flag.String("xbox-backend", "own", "with --build --xbox: Xbox backend, own (built-in, default) or sdl3 (optional SDL3-UWP)")
	abi := flag.String("abi", "arm64-v8a", "with --android: the processor; x86_64 is for the emulator")
	phone := flag.Bool("phone", false, "install bin/mad2.apk on the phone connected by USB and copy the installed game to it")
	jobs := flag.Int("jobs", 0, "with --build: how many files to compile at once (0 = one per processor)")
	gameFlag := flag.String("game", "", "use this game folder instead of the configured one")
	first := flag.String("first-game", "", "folder of the first Madagascar game: use its animations for the First Game cheats")
	story := flag.String("first-game-level", "", "with the first game's folder: start in this level of it (kingofny, escape, street, ...; off)")
	install := flag.String("install", "", "DIR: write a compact copy of the game (patch packs built in, demo levels included) to DIR; run again to continue or update")
	demo := flag.Bool("demo", false, "with --dry-run/--start: the demo instead of the game")
	startNow := flag.Bool("start", false, "launch without the window and wait for the game to end")
	prepare := flag.Bool("prepare", false, "apply the patch packs (per config) into the override folder and exit")
	mkDemo := flag.String("make-demo-pack", "", "WORK DEMO_DIR: write patches/demo-levels (developers; see tools/demo-levels/build_demo_pack.sh)")
	mkLang := flag.String("make-lang-pack", "", "WORK TAG=DIR...: write patches/languages (developers; see tools/lang/fit_releases.py)")
	mkLangFile := flag.String("make-lang-file", "", "DIR: add the language of a Czech, Polish or Russian copy of the game, or the .lang files in DIR (row Extra languages); DIR is not needed after that. An install needs all three")
	extract := flag.String("extract", "", "OUT ARCHIVE...: write the files inside game archives (relative to the game folder) to OUT (developers)")
	raw := flag.Bool("raw", false, "with --extract: the original files, without the patch packs")
	padTest := flag.Bool("test-controllers", false, "open every controller once and end (the launcher runs this itself, a controller may not answer)")
	flag.Parse()
	if *padTest {
		openAllPads()
		return
	}

	root, err := workRoot(*rootFlag)
	if err != nil {
		fatal(err.Error())
	}
	if err := unpackBundles(root); err != nil {
		fmt.Fprintln(os.Stderr, "mad2launcher:", err)
	}
	cfg := loadConfig()
	if *gameFlag != "" {
		cfg.GameDir = *gameFlag
	}
	if *first != "" {
		cfg.FirstGame = *first
	}
	if *story != "" {
		cfg.Story = *story
		if *story != "off" && cfg.story() == nil {
			fmt.Fprintln(os.Stderr, "mad2launcher: --first-game-level needs the folder of the first game and one of its levels")
			os.Exit(1)
		}
	}
	if *extract != "" {
		if err := extractFiles(root, findGameDir(root, cfg), *extract, !*raw, flag.Args()); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}
	if *mkDemo != "" {
		if err := makeDemoPack(root, findGameDir(root, cfg), flag.Arg(0), *mkDemo); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}
	if *mkLangFile != "" {
		if _, err := addLanguages(root, *mkLangFile); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}
	if *mkLang != "" {
		if err := makeLangPack(root, *mkLang, flag.Args()); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}
	if *build {
		if *buildXbox {
			backend, err := normalizeUwpBackend(*xboxBackend)
			if err != nil {
				fmt.Fprintln(os.Stderr, "mad2launcher:", err)
				os.Exit(1)
			}
			outDir := filepath.Join(root, "bin", "uwp")
			if v := os.Getenv("MAD2_UWP_OUT"); v != "" {
				outDir = v
			}
			progress := printProgress()
			gameDir := findGameDir(root, cfg)
			appx, err := buildUwpGame(root, installSource(root, cfg), gameDir, outDir, *jobs, backend, progress, func() bool { return false })
			if err != nil {
				uwpBuildMessage(err.Error(), true)
				os.Exit(1)
			}
			uwpBuildMessage("Built "+appx+"\n\nXbox: experimental, untested. Follow XBOX-SETUP.md beside the package and install the public mad2recomp-uwp.cer on the console.\nKeep this game package and the private signing key on your own computer.", false)
			return
		}
		target, pc := "", thisPC()
		if *buildWin && *buildX64 {
			pc = pcWin64
		} else if *buildWin {
			pc = pcWin32
		}
		if *buildAnd {
			target = *abi
		}
		if err := cliBuild(root, installSource(root, cfg), pc, target, *jobs); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		if !*phone {
			return
		}
	}
	if *phone {
		if err := cliPatch(root, cfg, "", "", "", true, nil); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		if err := toPhone(root, *abi, cfg, printProgress(), func() bool { return false }); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}
	if *export != "" {
		*install = *export
	}
	if *install != "" {
		if err := cliInstall(root, cfg, *install); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}
	if *mkPatch != "" || *prepare {
		if err := cliPatch(root, cfg, *mkPatch, *mkGame, *mkDesc, *prepare, flag.Args()); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		return
	}

	if *demo {
		if cfg, err = demoConfig(root, cfg); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
	}
	if *startNow {
		r := &runner{}
		err := preparePatches(root, cfg, func(s string) { fmt.Println(s) })
		if err == nil {
			err = r.start(root, cfg)
		}
		if err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		for run := true; run; run, _, _ = r.snapshot() {
			time.Sleep(200 * time.Millisecond)
		}
		_, _, st := r.snapshot()
		fmt.Println(st)
		return
	}

	if *dry {
		env, err := launchEnv(root, cfg)
		if err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher:", err)
			os.Exit(1)
		}
		fmt.Printf("cd %s && %s\n", root, gameCommand(variantRun[cfg.Variant]).String())
		for _, e := range env {
			if strings.HasPrefix(e, "MAD2_") {
				fmt.Println("  " + e)
			}
		}
		return
	}

	if err := loadSDL(); err != nil {
		fatal(err.Error())
	}
	if !sdlInit(initVideo) {
		fatal("SDL_Init: " + sdlErr().Error())
	}
	defer sdlQuit()
	win := sdlCreateWindow(cstr("Madagascar 2 Recomp Launcher"), winW, winH, 0)
	if win == 0 {
		fatal("SDL_CreateWindow: " + sdlErr().Error())
	}
	defer sdlDestroyWindow(win)
	if hz := displayRefresh(win); hz > 0 {
		autoRefresh = hz
	}
	monitors = listMonitors()
	if _, err := os.Stat(configPath()); err != nil && len(monitors) > 0 {
		cfg.Res = fitResolution(monitors[0].W, monitors[0].H)
	}
	rend := sdlCreateRenderer(win, nil)
	if rend == 0 {
		fatal("SDL_CreateRenderer: " + sdlErr().Error())
	}
	defer sdlDestroyRenderer(rend)
	sdlSetRenderScale(rend, scale, scale)

	needs, command := systemNeeds()
	if needs != "" {
		fmt.Fprintf(os.Stderr, "mad2launcher: %s\n%s\n", needs, command)
	}
	u := &ui{g: gfx{rend}, win: win, cfg: cfg, root: root, run: &runner{}, sel: rPlay, hover: -1, folder: make(chan folderPick, 1), done: make(chan string, 1)}
	if *shot != "" {
		u.sel = *shotSel
		u.showPhone = *shotPhone
		if *shotMods {
			u.activate(rMods)
		}
		u.draw()
		if err := screenshot(rend, *shot); err != nil {
			fmt.Fprintln(os.Stderr, "mad2launcher: screenshot:", err)
			os.Exit(1)
		}
		return
	}

	switch {
	case needs != "":
		u.run.status = needs + ". " + needsFile(command)
	case len(missingLanguages(root)) > 0 && exists(filepath.Join(besideAppImage(), langBundle)) && besideAppImage() != "":
		u.run.addLanguage(root, besideAppImage(), false)
	}

	told := make(chan os.Signal, 1)
	signal.Notify(told, syscall.SIGTERM, syscall.SIGINT)
	go func() {
		s := <-told
		fmt.Fprintln(os.Stderr, "mad2launcher: ended by another program, signal", s)
		os.Exit(1)
	}()

	var ev event
	for !u.quit {
		u.run.mu.Lock()
		playing := u.run.running || u.run.busy
		u.run.mu.Unlock()
		if !playing && (runtime.GOOS != "linux" || u.pads.answer(testPads, time.Now())) {
			u.pads.start()
		}
		wait := int32(200)
		if u.pads.dir != 0 {
			wait = 20
		}
		ok := sdlWaitEventTimeout(&ev, wait)
		for ok {
			u.handle(&ev)
			ok = sdlPollEvent(&ev)
		}
		if sc := u.pads.repeat(time.Now()); sc != 0 {
			u.onKey(sc)
		}
		u.answers()
		u.draw()
	}
}
