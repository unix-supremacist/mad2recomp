package main

import (
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
	"time"
)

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
