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
	"slices"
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

// ---- UI ------------------------------------------------------------------------

type ui struct {
	g      gfx
	win    uintptr
	cfg    Config
	root   string
	run    *runner
	sel    int
	hover  int
	folder chan folderPick
	done   chan string // folder of an install that just finished
	quit   bool
	pads   gamepads

	instAt  time.Time // see installState
	instDir string
	inst    *installInfo

	old staleCheck // see outdated

	gameAt  time.Time // see gameState
	gameDir string
	game    *installInfo

	mods     []luaMod // the Mods page, open when showMods
	modSel   int
	showMods bool
	modsAt   time.Time
	modsText string

	showPhone bool // the page Android phone (phone.go)
	phoneSel  int
	adb       string
	adbAt     time.Time
}

// folderPick is the answer of a folder dialog and the row it was opened from.
type folderPick struct {
	row int
	dir string
}

// installState is the install in the chosen folder (nil = none yet), read again every second.
func (u *ui) installState() *installInfo {
	if u.cfg.InstallDir != u.instDir || time.Since(u.instAt) > time.Second {
		u.inst, u.instDir, u.instAt = readInstall(u.cfg.InstallDir), u.cfg.InstallDir, time.Now()
	}
	return u.inst
}

// outdated says whether Update has something to do. The comparison takes a few seconds, so it runs beside the window, once per finished install.
func (u *ui) outdated() bool {
	root, dir := u.root, u.cfg.InstallDir
	st, err := os.Stat(filepath.Join(dir, installFile))
	if err != nil {
		return false
	}
	return u.old.ask(dir+st.ModTime().String()+extraLanguages(root), func() (bool, error) { return installOutdated(root, readInstall(dir)) }, func() {
		u.run.mu.Lock()
		defer u.run.mu.Unlock()
		if !u.run.installing && u.run.status == "" {
			u.run.status = "New level files are ready. Press Out of date [Update] before you play."
		}
	})
}

// gameState is the install in the game folder that is in use (nil = an original copy), read again every second.
func (u *ui) gameState() *installInfo {
	if u.cfg.GameDir != u.gameDir || time.Since(u.gameAt) > time.Second {
		u.game, u.gameDir, u.gameAt = readInstall(u.cfg.GameDir), u.cfg.GameDir, time.Now()
	}
	return u.game
}

func onoff(b bool) string {
	if b {
		return "On"
	}
	return "Off"
}

func (u *ui) value(row int) string {
	c := u.cfg
	switch row {
	case rRes:
		if s := c.pictureSize(); s != c.resString() {
			return s + " (monitor's shape)"
		}
		return c.resString()
	case rWindow:
		return windowModes[c.windowIndex()][1]
	case rMonitor:
		if c.Monitor <= 0 || c.Monitor > len(monitors) {
			return "Auto (window manager)"
		}
		mi := monitors[c.Monitor-1]
		if mi.W > 0 {
			return shorten(fmt.Sprintf("%d: %s %dx%d", c.Monitor, mi.Name, mi.W, mi.H), 28)
		}
		return shorten(fmt.Sprintf("%d: %s", c.Monitor, mi.Name), 28)
	case rQuality:
		return qualityNames[c.Quality]
	case rAA:
		if s := u.missingUpscaler(rAA); s != nil {
			return s.name + " (download)"
		}
		return aaModes[c.aaIndex()][1]
	case rScale:
		if n, ok := strings.CutPrefix(renderScales[c.scaleIndex()].name, "FSR "); ok && findUpscaler(aaModes[c.aaIndex()][0]) != nil {
			return n
		}
		return renderScales[c.scaleIndex()].name
	case rShaders:
		if c.Shaders && c.Quality != len(qualityNames)-1 {
			return "On (needs High)"
		}
		return onoff(c.Shaders)
	case rCaves:
		return map[bool]string{false: "PC light", true: "Wii light"}[c.WiiCaves]
	case rShadows:
		return shadowSizes[c.shadowIndex()].name
	case rShadowDist:
		return distName(c.ShadowDist)
	case rDrawDist:
		return distName(c.DrawDist)
	case rLodDist:
		return distName(c.LodDist)
	case rIcons:
		return iconModes[c.iconIndex()][1]
	case rVSync:
		return onoff(c.VSync)
	case rCap:
		if !c.VSync {
			return "(vsync off)"
		}
		if c.FPSCap == 0 {
			return fmt.Sprintf("Auto (%d Hz)", autoRefresh)
		}
		return capNames[c.FPSCap] + " fps"
	case rTick:
		if c.Logic == 0 {
			return "every frame"
		}
		return fmt.Sprintf("%d a second", c.Logic)
	case rAudio:
		return onoff(c.Audio)
	case rLang:
		return chosenLanguage(c, u.gameState()).name
	case rPad:
		if c.KeysAsPad {
			return "As a controller"
		}
		return "Game's own keys"
	case rGPU:
		if runtime.GOOS == "windows" {
			return winRenderers[c.winIndex()][1]
		}
		if c.GPU && c.D3D11 {
			return "DX11 + DXVK"
		}
		if c.GPU && c.Sarek {
			return "DX9 + DXVK-Sarek"
		}
		if c.GPU {
			return "DX9 + DXVK"
		}
		return "Software (slow)"
	case rHud:
		if c.HudWide {
			return "Unstretched"
		}
		return "Stretched"
	case rPatch:
		if lite != "" {
			return "off (disabled)"
		}
		if readInstall(c.GameDir) != nil {
			return "Built in"
		}
		return fmt.Sprintf("%s (%d packs)", onoff(c.Patch), len(activePacks(u.root, c)))
	case rPhone:
		return "[Make and send the app]"
	case rMods:
		return u.modsValue()
	case rProfile:
		if runtime.GOOS != "windows" {
			return "(Windows only)"
		}
		if c.Profile {
			return "On (10 s)"
		}
		return "Off"
	case rDir:
		return shorten(map[bool]string{true: "[Choose folder]", false: findGameDir(u.root, c)}[findGameDir(u.root, c) == ""], 20)
	case rFirst: // Madagascar (2005), for its animations
		return shorten(map[bool]string{true: "(optional)", false: c.FirstGame}[c.FirstGame == ""], 20)
	case rStory:
		if lv := c.story(); lv != nil {
			return lv.name
		}
		return "Off"
	case rExtra: // Czech, Polish, Russian: from the player's copy of that release
		return extraLanguages(u.root)
	case rDest:
		return shorten(map[bool]string{true: "(not chosen)", false: c.InstallDir}[c.InstallDir == ""], 20)
	case rInstall:
		if lite != "" {
			return "disabled"
		}
		u.run.mu.Lock()
		on, msg := u.run.installing, u.run.instMsg
		u.run.mu.Unlock()
		in := u.installState()
		switch {
		case on:
			return msg + " [Stop]"
		case c.InstallDir == "":
			return "[Choose folder]"
		case in == nil:
			return "[Install]"
		case !in.Complete:
			return "[Continue]"
		}
		if exists(staleFile(u.root)) || canBuild(u.root) && !recompBuilt(u.root) || u.outdated() {
			return "Out of date [Update]"
		}
		return "Installed [Update]"
	}
	return ""
}

func shorten(s string, n int) string {
	if len(s) <= n {
		return s
	}
	return ".." + s[len(s)-(n-2):]
}

func (u *ui) adjust(row, dir int) {
	c := &u.cfg
	wrap := func(v, n int) int { return ((v+dir)%n + n) % n }
	switch row {
	case rRes:
		c.Res = stepResolution(c.Res, dir)
	case rWindow:
		c.Window = windowModes[wrap(c.windowIndex(), len(windowModes))][0]
	case rMonitor:
		c.Monitor = wrap(c.Monitor, len(monitors)+1)
	case rQuality:
		c.Quality = wrap(c.Quality, len(qualityNames))
	case rAA:
		c.AA = aaModes[wrap(c.aaIndex(), len(aaModes))][0]
		u.run.setStatus("")
		if s := findUpscaler(c.AA); s != nil {
			u.run.setStatus(s.hint(u.root, *c))
		}
	case rScale:
		c.Scale = renderScales[wrap(c.scaleIndex(), len(renderScales))].percent
	case rShaders:
		c.Shaders = !c.Shaders
	case rCaves:
		c.WiiCaves = !c.WiiCaves
	case rShadows:
		c.Shadows = shadowSizes[wrap(c.shadowIndex(), len(shadowSizes))].size
	case rShadowDist:
		c.ShadowDist = wrap(distIndex(c.ShadowDist)-1, 4) + 1
	case rDrawDist:
		c.DrawDist = wrap(distIndex(c.DrawDist)-1, 4) + 1
	case rLodDist:
		c.LodDist = wrap(distIndex(c.LodDist)-1, 4) + 1
	case rIcons:
		n := c.iconChoices(u.root)
		c.Icons = iconModes[wrap(min(c.iconIndex(), n-1), n)][0]
	case rVSync:
		c.VSync = !c.VSync
	case rCap:
		c.FPSCap = wrap(c.FPSCap, len(capNames))
	case rTick:
		c.Logic = logicRates[wrap(slices.IndexFunc(append(logicRates, 1<<30), func(n int) bool { return n >= c.Logic }), len(logicRates))]
	case rAudio:
		c.Audio = !c.Audio
	case rLang:
		l := languageChoices(u.gameState())
		c.Language = l[wrap(slices.Index(l, chosenLanguage(*c, u.gameState())), len(l))].code
	case rPad:
		c.KeysAsPad = !c.KeysAsPad
	case rProfile:
		if runtime.GOOS == "windows" {
			c.Profile = !c.Profile
		}
	case rGPU:
		if runtime.GOOS != "windows" {
			// DX9 + DXVK (default), DX11 + DXVK, software, DX9 + DXVK-Sarek
			i := 0
			if !c.GPU {
				i = 2
			} else if c.D3D11 {
				i = 1
			} else if c.Sarek {
				i = 3
			}
			i = wrap(i, 4)
			c.GPU, c.D3D11, c.Sarek = i != 2, i == 1, i == 3
			break
		}
		c.WinRenderer = winRenderers[wrap(c.winIndex(), len(winRenderers))][0]
		c.apply()
		if canBuild(u.root) && !recompBuilt(u.root) {
			u.run.setStatus("The 64-bit program is made on this PC once: press Install (a few minutes). It is new; for trying out.")
		} else {
			u.run.setStatus("")
		}
	case rHud:
		c.HudWide = !c.HudWide
	case rStory:
		if c.FirstGame == "" {
			u.run.setStatus("Choose the folder of the first game first (row First game).")
			return
		}
		i := wrap(slices.IndexFunc(storyLevels, func(l storyLevel) bool { return l.key == c.Story })+1, len(storyLevels)-1) // without the last two, Lemur Rave and the shuffleboard: they are in the minigame menu
		if c.Story = ""; i > 0 {
			c.Story = storyLevels[i-1].key
			if storyLevels[i-1].play() {
				u.run.setStatus("Launch plays this level's story, driven by the first game's own scripts. A test, not finished; made at the next launch (about 130 MB).")
			} else {
				u.run.setStatus("Launch starts in this level of the first game, to walk around in. Made at the next launch (about 80 MB); saves of its own.")
			}
		} else {
			u.run.setStatus("Launch starts the game as usual.")
		}
	case rPatch:
		if lite != "" {
			return
		}
		if readInstall(c.GameDir) != nil {
			return
		}
		c.Patch = !c.Patch
	default:
		return
	}
	if err := c.save(); err != nil {
		u.run.setStatus("Could not save settings: " + err.Error())
	}
}

func (u *ui) activate(row int) {
	running, _, _ := u.run.snapshot()
	switch row {
	case rPlay, rDemo:
		if running {
			u.run.stop()
			return
		}
		c := u.cfg
		if row == rDemo {
			var err error
			if c, err = demoConfig(u.root, c); err != nil {
				u.run.setStatus("No demo yet: " + err.Error())
				return
			}
		}
		u.run.mu.Lock()
		if why := u.run.occupied(); why != "" {
			u.run.status = why
			u.run.mu.Unlock()
			return
		}
		u.run.busy = true
		u.run.mu.Unlock()
		u.pads.stop() // the game takes the controller
		go func() {
			defer func() { u.run.mu.Lock(); u.run.busy = false; u.run.mu.Unlock() }()
			if err := preparePatches(u.root, c, u.run.setStatus); err != nil {
				u.run.setStatus("Cannot start: " + err.Error())
				return
			}
			if err := u.run.start(u.root, c); err != nil {
				u.run.setStatus("Cannot start: " + startError(err))
			}
		}()
	case rMods:
		u.mods, u.modSel, u.showMods = listMods(u.root), 0, true
	case rPhone:
		if lite == "" {
			u.showPhone, u.phoneSel, u.hover, u.adbAt = true, pMake, -1, time.Time{}
		}
	case rDir, rDest, rFirst, rExtra:
		u.run.mu.Lock()
		why := u.run.occupied()
		u.run.mu.Unlock()
		if why != "" {
			u.run.setStatus(why)
			return
		}
		start := u.cfg.GameDir
		if row == rDest {
			start = u.cfg.InstallDir
		} else if row == rFirst {
			start = u.cfg.FirstGame
		}
		pickFolder(u.win, start, row, u.folder)
	case rInstall:
		if lite != "" {
			return
		}
		if u.cfg.InstallDir == "" {
			u.activate(rDest)
			return
		}
		u.run.install(u.root, u.cfg, u.done)
	}
}

// answers takes in what the folder dialog and the installer reported since the last frame.
func (u *ui) answers() {
	select {
	case p := <-u.folder:
		u.pick(p)
	case d := <-u.done:
		u.cfg.GameDir = d // both launch buttons use the install from now on
		_ = u.cfg.save()
	default:
	}
}

// pick applies the answer of a folder dialog.
func (u *ui) pick(p folderPick) {
	if p.dir == "" {
		return
	}
	if p.row == rDest {
		u.cfg.InstallDir = installTarget(p.dir)
		u.run.setStatus("Press Install to put the game in " + shorten(u.cfg.InstallDir, 60))
	} else if p.row == rPhone {
		u.cfg.AdbDir, u.adbAt = p.dir, time.Time{}
		if findAdb(u.root, u.cfg) == "" {
			u.run.setStatus("There is no adb in that folder.")
		}
	} else if p.row == rExtra {
		u.run.addLanguage(u.root, p.dir, readInstall(u.cfg.InstallDir) != nil)
		return
	} else if p.row == rFirst {
		if err := makeMad1(p.dir); err != nil {
			u.run.setStatus("Not used: " + err.Error())
			return
		}
		u.cfg.FirstGame = p.dir
		u.run.setStatus("First game found: for the First Game cheats, First game level, and its minigames in Africa Arcade > Quick Play (made at the next launch, about 400 MB).")
	} else {
		u.cfg.GameDir = p.dir
	}
	_ = u.cfg.save()
}

// Geometry shared by drawing and hit-testing: the two launch buttons share a line a little below the rows.
// While the game runs the line is one Stop button (rPlay).
const (
	playY = rowY0 + rPlay*rowH + 2
	playH = 24
	demoX = 204
	btnW  = 184
)

func (u *ui) rowAt(x, y float32) int {
	if x < 12 || x > 388 || y < rowY0 {
		return -1
	}
	if y >= playY {
		if y < playY+playH {
			if running, _, _ := u.run.snapshot(); running || x < 12+btnW {
				return rPlay
			}
			if x >= demoX {
				return rDemo
			}
		}
		return -1
	}
	if r := int((y - rowY0) / rowH); r >= 0 && r < rPlay {
		return r
	}
	return -1
}

// ---- the Mods page: takes the place of the settings while it is open ----

func (u *ui) modsValue() string {
	if u.showMods || time.Since(u.modsAt) > time.Second {
		n, on := 0, 0
		for _, m := range listMods(u.root) {
			n++
			if m.on {
				on++
			}
		}
		u.modsText, u.modsAt = fmt.Sprintf("%d of %d on [Choose]", on, n), time.Now()
	}
	return u.modsText
}

func (u *ui) toggleMod(i int) {
	if i == len(u.mods) {
		u.showMods, u.modsAt = false, time.Time{}
		return
	}
	if i < 0 || i > len(u.mods) {
		return
	}
	m := &u.mods[i]
	if err := switchMod(u.root, m.id, !m.on); err != nil {
		u.run.setStatus("Could not save the mod list: " + err.Error())
		return
	}
	m.on = !m.on
	if running, _, _ := u.run.snapshot(); running {
		u.run.setStatus("Takes effect at the next start (or use the Mods page of the game's debug menu).")
	}
}

func (u *ui) modAt(x, y float32) int {
	if r := int((y - rowY0) / rowH); x >= 12 && x <= 388 && y >= rowY0 && r <= len(u.mods) {
		return r
	}
	return -1
}

func (u *ui) modsKey(sc uint32) {
	n := len(u.mods) + 1
	switch sc {
	case scUp:
		u.modSel = (u.modSel + n - 1) % n
	case scDown, scTab:
		u.modSel = (u.modSel + 1) % n
	case scLeft, scRight:
		if u.modSel < len(u.mods) {
			u.toggleMod(u.modSel)
		}
	case scReturn, scKpEnter, scSpace:
		u.toggleMod(u.modSel)
	case scEscape, scHome:
		u.toggleMod(len(u.mods))
	}
}

func (u *ui) drawMods() {
	g := u.g
	for i := 0; i <= len(u.mods); i++ {
		y := float32(rowY0 + i*rowH)
		if i == u.modSel || i == u.hover {
			g.color(44, 52, 70)
			g.fill(12, y, 376, rowH-1)
		}
		if i == u.modSel {
			g.color(240, 200, 90)
			g.outline(12, y, 376, rowH-1)
		}
		g.color(225, 228, 238)
		if i == len(u.mods) {
			g.text(20, y+3, "Back")
			continue
		}
		m := u.mods[i]
		if len(m.name) > 32 {
			m.name = m.name[:32]
		}
		g.text(20, y+3, m.name)
		if m.on {
			g.color(120, 210, 150)
		}
		g.text(valX1-40, y+3, onoff(m.on))
	}
	g.color(150, 155, 170)
	for i, line := range wrapText("Mods change or show things while the game runs. All are off at first. In the game, the key left of 1 opens the menu with each mod's own settings.", 47) {
		g.text(12, float32(rowY0+(len(u.mods)+1)*rowH+12+i*10), line)
	}
}

func (u *ui) onKey(sc uint32) {
	if u.showPhone {
		u.phoneKey(sc)
		return
	}
	if u.showMods {
		u.modsKey(sc)
		return
	}
	running, _, _ := u.run.snapshot()
	switch sc {
	case scUp:
		u.sel = (u.sel + nRows - 1) % nRows
	case scDown, scTab:
		u.sel = (u.sel + 1) % nRows
	case scLeft, scRight:
		if u.sel == rPlay || u.sel == rDemo {
			u.sel = rPlay + rDemo - u.sel
		} else if !running {
			d := 1
			if sc == scLeft {
				d = -1
			}
			u.adjust(u.sel, d)
		}
	case scReturn, scKpEnter, scSpace:
		if isButton(u.sel) {
			u.activate(u.sel)
		} else if s := u.missingUpscaler(u.sel); s != nil && !running {
			u.getUpscaler(s)
		} else if !running {
			u.adjust(u.sel, 1)
		}
	case scHome:
		u.sel = rPlay
	case scEscape:
		u.run.mu.Lock()
		busy := u.run.busy
		u.run.mu.Unlock()
		if busy { // Esc, or View on a controller, while a game is being made ready: the window's own button still closes it
			u.run.setStatus("Not closed: the game is still being made ready")
			return
		}
		fmt.Fprintln(os.Stderr, "mad2launcher: closed with Esc or a controller's View button")
		u.quit = true
	}
}

func isButton(row int) bool { return row == rMods || row >= rDir && row != rStory }

func (u *ui) onClick(x, y float32) {
	if u.showPhone {
		if i := u.phoneAt(x, y); i >= 0 {
			u.phoneSel = i
			u.phoneActivate(i)
		}
		return
	}
	if u.showMods {
		if i := u.modAt(x, y); i >= 0 {
			u.modSel = i
			u.toggleMod(i)
		}
		return
	}
	row := u.rowAt(x, y)
	if row < 0 {
		return
	}
	u.sel = row
	running, _, _ := u.run.snapshot()
	switch {
	case isButton(row):
		u.activate(row)
	case x < valX0 && !running && u.missingUpscaler(row) != nil:
		u.getUpscaler(u.missingUpscaler(row))
	default:
		if !running && x >= valX0 {
			if x < (valX0+valX1)/2 {
				u.adjust(row, -1)
			} else {
				u.adjust(row, 1)
			}
		}
	}
}

func (u *ui) draw() {
	g := u.g
	running, el, status := u.run.snapshot()
	g.color(22, 25, 32)
	sdlRenderClear(g.r)

	// title (drawn at 3x)
	sdlSetRenderScale(g.r, 3, 3)
	g.color(240, 200, 90)
	g.text(12.0/1.5, 10.0/1.5, "MADAGASCAR 2 RECOMP")
	sdlSetRenderScale(g.r, scale, scale)
	g.color(150, 155, 170)
	g.text(12, 25, versionText())

	if u.showPhone {
		u.drawPhone(status)
		return
	}
	if u.showMods {
		u.drawMods()
		sdlRenderPresent(g.r)
		return
	}
	button := func(row int, x, w float32, label string, r, gr, b uint8) {
		g.color(r, gr, b)
		g.fill(x, playY, w, playH)
		g.color(255, 255, 255)
		g.text(x+w/2-float32(len(label)*4), playY+8, label)
		if row == u.sel || row == u.hover {
			g.outline(x, playY, w, playH)
		}
	}
	u.run.mu.Lock()
	busy, blocked := u.run.busy, u.run.installing
	u.run.mu.Unlock()
	switch {
	case running:
		button(rPlay, 12, 376, fmt.Sprintf("STOP  (running %02d:%02d)", int(el.Minutes()), int(el.Seconds())%60), 170, 70, 60)
	case busy:
		button(rPlay, 12, 376, "PREPARING...", 60, 140, 90)
	case blocked:
		button(rPlay, 12, btnW, "LAUNCH", 60, 66, 80)
		button(rDemo, demoX, btnW, "LAUNCH DEMO", 60, 66, 80)
	default:
		button(rPlay, 12, btnW, "LAUNCH", 60, 140, 90)
		button(rDemo, demoX, btnW, "LAUNCH DEMO", 60, 110, 160)
	}

	for i := 0; i < rPlay; i++ {
		y := float32(rowY0 + i*rowH)
		active := i == u.sel || i == u.hover
		if active {
			g.color(44, 52, 70)
			g.fill(12, y, 376, rowH-1)
		}
		if i == u.sel {
			g.color(240, 200, 90)
			g.outline(12, y, 376, rowH-1)
		}
		dim := running
		if dim {
			g.color(110, 114, 126)
		} else {
			g.color(225, 228, 238)
		}
		g.text(20, y+3, rowLabels[i])
		v := u.value(i)
		if i == rDir || i == rDest || i == rFirst || i == rExtra {
			g.text(valX0, y+3, v)
			g.color(150, 155, 170)
			g.text(valX1-float32(len("[Browse]")*8), y+3, "[Browse]")
		} else {
			s := "< " + v + " >"
			if isButton(i) {
				s = v
			}
			g.text((valX0+valX1)/2-float32(len(s)*4), y+3, s)
		}
	}

	if status != "" {
		g.color(235, 220, 150)
		for i, line := range wrapText(status, 47) {
			if i >= 3 {
				break
			}
			g.text(12, float32(playY+30+i*10), line)
		}
	}
	g.color(110, 114, 126)
	hint := "Up/Down, Left/Right, Enter, Esc"
	if n := u.pads.name(); n != "" {
		hint = "D-pad, A: select, View: quit  (" + shorten(n, 16) + ")"
	}
	if u.pads.bad && !u.pads.on {
		hint = "A controller does not answer: switch it off and on again"
	}
	g.text(12, playY+60, hint)
	sdlRenderPresent(g.r)
}

// handle applies one SDL event to the UI state (separate from the loop so tests can feed events).
func (u *ui) handle(ev *event) {
	switch ev.typ() {
	case evQuit, evWindowClose:
		fmt.Fprintf(os.Stderr, "mad2launcher: closed by the desktop (event %#x)\n", ev.typ())
		u.quit = true
	case evKeyDown:
		if ev.keyDown() && !ev.keyRepeat() || ev.scancode() == scLeft || ev.scancode() == scRight {
			u.onKey(ev.scancode())
		}
	case evMouseMotion:
		if u.showPhone {
			u.hover = u.phoneAt(ev.mouseX()/scale, ev.mouseY()/scale)
		} else if u.showMods {
			u.hover = u.modAt(ev.mouseX()/scale, ev.mouseY()/scale)
		} else {
			u.hover = u.rowAt(ev.mouseX()/scale, ev.mouseY()/scale)
		}
	case evMouseDown:
		if ev.button() == 1 {
			u.onClick(ev.mouseX()/scale, ev.mouseY()/scale)
		}
	default:
		if sc := u.pads.handle(ev); sc != 0 {
			u.onKey(sc)
		}
	}
}

// startError: the reason without the long path in front, which left no room for it. Windows has the file's name as "%1" in some of its texts.
func startError(err error) string {
	var p *os.PathError
	if !errors.As(err, &p) {
		return err.Error()
	}
	name, why := filepath.Base(p.Path), p.Err.Error()
	if strings.Contains(why, "%1") {
		return strings.ReplaceAll(why, "%1", name)
	}
	return name + ": " + why
}

func wrapText(s string, n int) []string {
	var lines []string
	cur := ""
	var words []string
	for _, w := range strings.Fields(s) {
		for len(w) > n { // a long path
			words, w = append(words, w[:n]), w[n:]
		}
		words = append(words, w)
	}
	for _, w := range words {
		if cur != "" && len(cur)+1+len(w) > n {
			lines = append(lines, cur)
			cur = w
		} else if cur == "" {
			cur = w
		} else {
			cur += " " + w
		}
	}
	if cur != "" {
		lines = append(lines, cur)
	}
	return lines
}

func screenshot(r uintptr, path string) error {
	surf := sdlRenderReadPixels(r, nil)
	if surf == 0 {
		return sdlErr()
	}
	defer sdlDestroySurface(surf)
	if !sdlSaveBMP(surf, cstr(path)) {
		return sdlErr()
	}
	return nil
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

// whyEnded finds the reason in what the game wrote last.
func whyEnded(path string) string {
	b, _ := os.ReadFile(path)
	lines := strings.Split(string(b[max(0, len(b)-4000):]), "\n")
	for i := len(lines) - 1; i >= 0; i-- {
		l := strings.TrimSpace(lines[i])
		if low := strings.ToLower(l); strings.HasPrefix(l, "mad2") && (strings.Contains(low, "failed") || strings.Contains(low, "cannot") || strings.Contains(low, "fatal")) {
			return l[:min(len(l), 150)]
		}
	}
	return ""
}
