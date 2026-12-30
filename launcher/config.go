package main

import (
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"runtime"
	"slices"
	"sort"
	"strings"
)

var (
	variantNames = []string{"Demo", "Retail"}
	variantBase  = []string{"override", "override-retail"} // shipped override dirs, left untouched
	// the settings file holds the place in this list: new ones only at the end (the row goes through them by size, see stepResolution)
	resolutions = [][2]int{{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 1024}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1080}, {3440, 1440}, {3840, 1080}, {2560, 1440},
		{1280, 800}, {1440, 900}, {1680, 1050}, {1920, 1200}, {2560, 1600}}
	qualityNames = []string{"Low", "Medium", "High"}
	logicRates   = []int{0, 30, 45, 60, 75, 90, 120, 144, 165, 180, 240}
	capNames     = []string{"Auto", "60", "75", "120", "144", "165", "240"}
	capValues    = []int{0, 60, 75, 120, 144, 165, 240} // 0 = the display's refresh rate
	autoRefresh  = 60                                   // set from the launcher window's display
	monitors     []monitorInfo                          // connected displays, filled once SDL is up
)

type Config struct {
	Variant int    `json:"variant"`     // index into variantNames
	Res     int    `json:"res"`         // index into resolutions
	Window  string `json:"window_mode"` // MAD2_WINDOW_MODE: "" = window, borderless, fullscreen
	Quality int    `json:"quality"`     // 0 low, 1 medium, 2 high (VideoQuality)
	VSync   bool   `json:"vsync"`
	Audio   bool   `json:"audio"`
	// Keyboard acts as a controller instead of the game's own keyboard and mouse controls. A new name on purpose: "keyboard_pad" of older
	// versions was on by default and switching it off did nothing.
	KeysAsPad   bool   `json:"keys_as_controller"`
	GPU         bool   `json:"gpu"`              // false = software (lavapipe) Vulkan
	WinRenderer string `json:"windows_renderer"` // Windows: winRenderers
	D3D11       bool   `json:"d3d11"`            // Linux: draw with Direct3D 11 (GPU only)
	Sarek       bool   `json:"dxvk_sarek"`       // Linux: Direct3D 9 through DXVK-Sarek (Vulkan 1.1, old graphics cards; never the default)
	FPSCap      int    `json:"fps_cap"`          // index into capNames; only applies with VSync on
	Logic       int    `json:"logic_rate"`       // MAD2_TICK60: steps of the game's logic a second, with pictures in between (to compare); 0 = one for every picture
	Tick60      bool   `json:"tick60"`           // up to rc5: 60 of them
	Profile     bool   `json:"slow_profile"`     // Windows: MAD2_WINPROF=1, sample the game thread for the slow-PC log
	Patch       bool   `json:"patch"`            // apply the patch packs in <root>/patches into the private override dir
	HudWide     bool   `json:"hud_wide"`         // widescreen HUD: true = widen the 2D canvas, false = stretch it (vanilla)
	AA          string `json:"anti_aliasing"`    // MAD2_AA: "", fxaa, taa, msaa2, msaa4, msaa8; Windows also fsr, xess, dlss (upscalers.go)
	Scale       int    `json:"render_scale"`     // percent of the resolution the world is drawn at; 0 = 100
	Shaders     bool   `json:"shaders"`          // the recomp's own look; only with quality High
	Shadows     int    `json:"shadow_map"`       // MAD2_SHADOW_RES: size of the characters' shadow map
	ShadowDist  int    `json:"shadow_distance"`  // MAD2_SHADOW_DIST: how many times as far as the game (15 m) moving things throw shadows
	DrawDist    int    `json:"draw_distance"`    // MAD2_DRAW_DIST: how many times as far as the level says things are drawn
	LodDist     int    `json:"detail_distance"`  // MAD2_LOD_DIST: how many times as far away animals keep their fine model
	WiiCaves    bool   `json:"wii_caves"`        // MAD2_WII_CAVES=1: light and fog of the Wii version in Water Caves
	Icons       string `json:"button_icons"`     // MAD2_ICONS: "" = auto
	Monitor     int    `json:"monitor"`          // 0 = automatic (window manager decides), N = the Nth display SDL lists
	GameDir     string `json:"game_dir"`         // "" = let the run script auto-detect

	FirstGame  string `json:"first_game_dir"`   // Madagascar (2005), "" = none: its animations for the cheat First Game Moves
	Story      string `json:"first_game_level"` // start in this level of it (storyLevels), "" = off
	AdbDir     string `json:"adb_dir"`          // folder of Google's platform-tools
	InstallDir string `json:"install_dir"`      // where Install puts the game
	Language   string `json:"language"`         // MAD2_LANGUAGE, "" = English
	demo       bool   // start in the demo's title screen (installed copies)
}

func defaultConfig() Config {
	return Config{Variant: 1, Res: 7, Quality: 2, FPSCap: 1, Audio: true, GPU: true, Patch: true, HudWide: true, AA: "msaa8", Scale: 200, Shaders: true, Shadows: 4096, WiiCaves: true, Icons: "modern"}
}

// stepResolution is the next (dir 1) or previous (dir -1) resolution by width, then height.
func stepResolution(res, dir int) int {
	order := make([]int, len(resolutions))
	for i := range order {
		order[i] = i
	}
	sort.Slice(order, func(a, b int) bool {
		p, q := resolutions[order[a]], resolutions[order[b]]
		return p[0] < q[0] || p[0] == q[0] && p[1] < q[1]
	})
	for i, r := range order {
		if r == res {
			return order[((i+dir)%len(order)+len(order))%len(order)]
		}
	}
	return 0
}

// fitResolution is the first choice for a display: its own resolution, or the biggest one in the list that fits.
func fitResolution(w, h int) int {
	best := defaultConfig().Res
	size := 0
	for i, r := range resolutions {
		if r[0] == w && r[1] == h {
			return i
		}
		if r[0] <= w && r[1] <= h && r[0]*r[1] > size {
			best, size = i, r[0]*r[1]
		}
	}
	return best
}

var windowModes = [][2]string{{"", "In a window"}, {"borderless", "Borderless fullscreen"}, {"fullscreen", "Fullscreen"}}

func (c Config) windowIndex() int {
	for i, m := range windowModes {
		if m[0] == c.Window {
			return i
		}
	}
	return 0
}

// picture is the resolution the game gets. Borderless stretches the picture over the monitor, so one of another shape
// (1920x1080 on an ultrawide) would look distorted: then it is the monitor's own size.
func (c Config) picture() [2]int {
	r := resolutions[c.Res]
	if c.Window == "borderless" && len(monitors) > 0 {
		m := monitors[clamp(c.Monitor-1, 0, len(monitors)-1)]
		if a, b := float64(r[0]*m.H), float64(r[1]*m.W); m.W > 0 && m.H > 0 && (a > b*1.02 || a < b*0.98) {
			return [2]int{m.W, m.H}
		}
	}
	return r
}

func (c Config) pictureSize() string { r := c.picture(); return fmt.Sprintf("%dx%d", r[0], r[1]) }

var shadowSizes = []struct {
	size int
	name string
}{{1024, "Original"}, {2048, "Fine (2x)"}, {4096, "Very fine (4x)"}}

// the two distances: 1 (or nothing) = as in the game, up to 4 times
func distIndex(n int) int { return min(max(n, 1), 4) }
func distName(n int) string {
	return []string{"Original", "2x", "3x", "4x"}[distIndex(n)-1]
}

func (c Config) shadowIndex() int {
	for i, s := range shadowSizes {
		if s.size == c.Shadows {
			return i
		}
	}
	return 0
}

func stateDir() string {
	d, err := os.UserConfigDir()
	if x := os.Getenv("XDG_CONFIG_HOME"); x != "" { // also on Windows: tests must never touch the real settings
		d, err = x, nil
	}
	if err != nil {
		d = os.TempDir()
	}
	return filepath.Join(d, "mad2recomp-launcher")
}

func configPath() string { return filepath.Join(stateDir(), "config.json") }

func loadConfig() Config {
	c := defaultConfig()
	if b, err := os.ReadFile(configPath()); err == nil {
		_ = json.Unmarshal(b, &c)
	}
	if lite != "" {
		c.Patch = false
	}
	c.Variant = 1 // which game starts is chosen with the launch buttons (older versions had a setting)
	c.Res = clamp(c.Res, 0, len(resolutions)-1)
	if c.Monitor < 0 {
		c.Monitor = 0
	}
	c.Quality = clamp(c.Quality, 0, len(qualityNames)-1)
	c.FPSCap = clamp(c.FPSCap, 0, len(capNames)-1)
	if c.Tick60 && c.Logic == 0 {
		c.Logic = 60
	}
	if c.Tick60 = false; c.Logic != 0 {
		c.Logic = clamp(c.Logic, 10, 1000) // the file may hold any number
	}
	c.apply()
	return c
}

func (c Config) save() error {
	if err := os.MkdirAll(stateDir(), 0o755); err != nil {
		return err
	}
	b, _ := json.MarshalIndent(c, "", "  ")
	return os.WriteFile(configPath(), b, 0o644)
}

func clamp(v, lo, hi int) int {
	if v < lo {
		return lo
	}
	if v > hi {
		return hi
	}
	return v
}

func (c Config) resString() string {
	r := resolutions[c.Res]
	return fmt.Sprintf("%dx%d", r[0], r[1])
}

// patchGfx sets keys inside the <Gfx .../> element of an alchemy.xml: replaces an existing
// `Key = "..."`, or inserts it right after the "<Gfx" tag when the key is absent.
func patchGfx(xml []byte, kv [][2]string) []byte {
	for _, p := range kv {
		k, v := p[0], p[1]
		re := regexp.MustCompile(`(\b` + regexp.QuoteMeta(k) + `\s*=\s*")[^"]*(")`)
		if re.Match(xml) {
			xml = re.ReplaceAll(xml, []byte("${1}"+v+"${2}"))
			continue
		}
		if i := strings.Index(string(xml), "<Gfx"); i >= 0 {
			ins := fmt.Sprintf("\n\t\t%s = \"%s\"", k, v)
			xml = append(xml[:i+4], append([]byte(ins), xml[i+4:]...)...)
		}
	}
	return xml
}

// engineSettings is the engine's settings file for the full game (its own copy starts in a debug menu). Developers can put a file of
// their own at override-retail/alchemy.xml.
func engineSettings() string {
	groups := []struct {
		name string
		keys [][2]string
	}{
		{"Anim", [][2]string{{"enableJointGraphSupport", "false"}, {"enableBone0MvmWrite", "true"}, {"enableInNodeActorUpdate", "true"}}},
		{"Core", [][2]string{{"blindObjects", "true"}, {"enableCycleFrequencyScaling", "false"}}},
		{"Gfx", [][2]string{{"softwareBlending", "false"}, {"dynamicVertexBufferSize", "2500000"}, {"presentationInterval", "2147483648"}}}, // no wait of its own; the runtime paces
		{"Sg", [][2]string{{"geometryAttrListSize", "15000"}}},
		{"Tfb", [][2]string{{"startLevel", "title"}, {"useGameCamera", "true"}, {"menuAtStart", "false"}, {"debug", "false"}, {"isDemo", "false"}}},
	}
	var b strings.Builder
	b.WriteString("<root>\n")
	for _, g := range groups {
		fmt.Fprintf(&b, "\t<%s", g.name)
		for _, k := range g.keys {
			fmt.Fprintf(&b, "\n\t\t%s = \"%s\"", k[0], k[1])
		}
		b.WriteString("\n\t/>\n")
	}
	b.WriteString("</root>\n")
	return b.String()
}

// writeOverride writes a private copy of the shipped override dir with the chosen video settings
// and returns its path. The shipped files are never modified.
func writeOverride(root string, c Config) (string, error) {
	base := filepath.Join(root, variantBase[c.Variant])
	src, err := os.ReadFile(filepath.Join(base, "alchemy.xml"))
	if os.IsNotExist(err) && c.Variant == 1 {
		src, err = []byte(engineSettings()), nil
	}
	if err != nil {
		return "", fmt.Errorf("reading %s: %w", filepath.Join(base, "alchemy.xml"), err)
	}
	r := c.picture()
	kv := [][2]string{
		{"ScreenWidth", fmt.Sprint(r[0])},
		{"ScreenHeight", fmt.Sprint(r[1])},
		{"VideoQuality", fmt.Sprint(c.Quality)},
		{"VideoSettingsSet", "1"},
	}
	if c.demo {
		// isDemo gives the demo its own pause menu (Options, Continue, Quit) and logo
		kv = append(kv, [2]string{"startLevel", "title_Demo"}, [2]string{"isDemo", "true"})
	} else if c.storyReady() {
		kv = append(kv, [2]string{"startLevel", "Waterhole"})
	}
	out := patchGfx(src, kv)
	dst := overrideDir(root, c)
	if err := os.MkdirAll(dst, 0o755); err != nil {
		return "", err
	}
	if err := os.WriteFile(filepath.Join(dst, "alchemy.xml"), out, 0o644); err != nil {
		return "", err
	}
	return dst, nil
}

// button pictures; the automatic ones follow the controller in use
var iconModes = [][2]string{{"", "Auto (game's own)"}, {"modern", "Auto (modern)"}, {"xbox", "Xbox"}, {"playstation", "PlayStation"}, {"nintendo", "Nintendo"},
	{"modern-xbox", "Xbox (modern)"}, {"modern-playstation", "PlayStation (modern)"}, {"modern-nintendo", "Nintendo (modern)"},
	{"first", "Auto (first game)"}, {"first-xbox", "Xbox (first game)"}, {"first-pc", "PC (first game)"}, {"first-nintendo", "Nintendo (first game)"}}

// iconChoices is how many of these there are: the first game's need the first game, the last one also its picture.
func (c Config) iconChoices(root string) int {
	n := len(iconModes)
	if c.FirstGame == "" {
		return n - 4
	}
	if !exists(firstNintendo(root)) {
		return n - 1
	}
	return n
}

func (c Config) iconIndex() int {
	return max(0, slices.IndexFunc(iconModes, func(m [2]string) bool { return m[0] == c.Icons }))
}

var aaModes = [][2]string{{"", "Off"}, {"fxaa", "FXAA"}, {"taa", "TAA"}, {"msaa2", "MSAA 2x"}, {"msaa4", "MSAA 4x"}, {"msaa8", "MSAA 8x"}}

// The Windows program and what draws: Direct3D 9 or our Direct3D 11 backend (d3d11/, source/d3d9on11), Windows' own or DXVK's (dxvk/), each with the 32-bit or the 64-bit program.
var winRenderers = [][2]string{{"", "Direct3D 9"}, {"dxvk", "DXVK (Vulkan)"}, {"d3d11", "Direct3D 11"}, {"d3d11dxvk", "Direct3D 11, DXVK"},
	{"d3d9-64", "Direct3D 9, 64-bit"}, {"dxvk-64", "DXVK, 64-bit"}, {"d3d11-64", "Direct3D 11, 64-bit"}, {"d3d11dxvk-64", "Direct3D 11, DXVK, 64-bit"}}

func (c Config) winIndex() int {
	return max(0, slices.IndexFunc(winRenderers, func(m [2]string) bool { return m[0] == c.WinRenderer }))
}

// apply tells the parts that do not see the settings which program is meant.
func (c Config) apply() { use64 = strings.HasSuffix(winRenderers[c.winIndex()][0], "-64") }

// winLibs are the files for the chosen Windows program, relative to the program's folder: what the game takes as Direct3D 9, and the Direct3D 11 below it; "" = Windows' own.
func (c Config) winLibs() (d3d9, d3d11 string) {
	r, x64 := strings.CutSuffix(winRenderers[c.winIndex()][0], "-64")
	arch := map[bool]string{false: "x86", true: "x64"}[x64]
	switch r {
	case "dxvk":
		return `dxvk\` + arch + `\d3d9.dll`, ""
	case "d3d11":
		return `d3d11\` + arch + `\d3d9.dll`, ""
	case "d3d11dxvk":
		return `d3d11\` + arch + `\d3d9.dll`, `dxvk\` + arch + `\d3d11.dll`
	}
	return "", ""
}

// render scales: below 100 the picture is upscaled with FSR 1 (its four quality modes), above it is supersampled
var renderScales = []struct {
	percent int
	name    string
}{{100, "100%"}, {77, "FSR Ultra Quality"}, {67, "FSR Quality"}, {59, "FSR Balanced"}, {50, "FSR Performance"}, {150, "150%"}, {200, "200%"}}

func init() {
	if runtime.GOOS == "windows" { // upscalers.go
		for _, s := range upscalers {
			aaModes = append(aaModes, [2]string{s.key, s.name})
		}
	}
}

func (c Config) aaIndex() int {
	return max(0, slices.IndexFunc(aaModes, func(m [2]string) bool { return m[0] == c.AA }))
}

func (c Config) scaleIndex() int {
	for i, s := range renderScales {
		if s.percent == c.Scale {
			return i
		}
	}
	return 0
}

// setEnv returns env with key set to val (val == nil removes it).
func setEnv(env []string, key string, val *string) []string {
	out := env[:0:0]
	for _, e := range env {
		if !strings.HasPrefix(e, key+"=") {
			out = append(out, e)
		}
	}
	if val != nil {
		out = append(out, key+"="+*val)
	}
	return out
}

func sp(s string) *string { return &s }

// launchEnv builds the game's environment from the inherited one plus the chosen settings.
func launchEnv(root string, c Config) ([]string, error) {
	ov, err := writeOverride(root, c)
	if err != nil {
		return nil, err
	}
	env := os.Environ()
	env = setEnv(env, "MAD2_OVERRIDE_DIR", sp(ov))
	env = setEnv(env, "MAD2_WINDOW_SIZE", sp(c.pictureSize()))
	env = setEnv(env, "MAD2_GPU", sp(map[bool]string{true: "1", false: "0"}[c.GPU]))
	opt := func(key, val string) { // "" = unset
		if val == "" {
			env = setEnv(env, key, nil)
		} else {
			env = setEnv(env, key, sp(val))
		}
	}
	if runtime.GOOS == "windows" && os.Getenv("MAD2_DXVK_LIB") == "" {
		d3d9, d3d11 := c.winLibs()
		opt("MAD2_DXVK_LIB", d3d9)
		opt("MAD2_D3D11_LIB", d3d11)
		opt("MAD2_D3D11_CACHE", map[bool]string{true: `.cache\d3d11`}[strings.HasPrefix(d3d9, "d3d11")])
	}
	if runtime.GOOS != "windows" {
		opt("MAD2_D3D11", map[bool]string{true: "1"}[c.D3D11 && c.GPU])
		opt("MAD2_DXVK_SAREK", map[bool]string{true: "1"}[c.Sarek && c.GPU && !c.D3D11])
	}
	opt("MAD2_WINDOW_MODE", windowModes[c.windowIndex()][0])
	opt("MAD2_ICONS", iconModes[c.iconIndex()][0])
	aa, up := aaModes[c.aaIndex()][0], ""
	if s := findUpscaler(aa); s != nil { // TAA is what the game falls back to
		if aa = "taa"; c.canUpscale() && s.there(root) {
			up = s.key
		}
	}
	opt("MAD2_AA", aa)
	opt("MAD2_UPSCALER", up)
	opt("MAD2_UPSCALER_DIR", map[bool]string{true: upscalerDir(root)}[up != ""])
	opt("MAD2_RENDER_SCALE", map[bool]string{true: "", false: fmt.Sprintf("%.2f", float64(renderScales[c.scaleIndex()].percent)/100)}[c.scaleIndex() == 0])
	opt("MAD2_SHADOW_RES", map[bool]string{false: fmt.Sprint(shadowSizes[c.shadowIndex()].size)}[c.shadowIndex() == 0])
	opt("MAD2_SHADOW_DIST", map[bool]string{false: fmt.Sprint(distIndex(c.ShadowDist))}[distIndex(c.ShadowDist) == 1])
	opt("MAD2_DRAW_DIST", map[bool]string{false: fmt.Sprint(distIndex(c.DrawDist))}[distIndex(c.DrawDist) == 1])
	opt("MAD2_LOD_DIST", map[bool]string{false: fmt.Sprint(distIndex(c.LodDist))}[distIndex(c.LodDist) == 1])
	opt("MAD2_TICK60", map[bool]string{true: fmt.Sprint(c.Logic)}[c.Logic > 0])
	opt("MAD2_WII_CAVES", map[bool]string{true: "1"}[c.WiiCaves])
	opt("MAD2_LOOK", map[bool]string{true: "1"}[c.Shaders && c.Quality == len(qualityNames)-1])
	env = setEnv(env, "MAD2_WS_HUD", sp(map[bool]string{true: "1", false: "0"}[c.HudWide]))
	opt("MAD2_WINPROF", map[bool]string{true: "1"}[c.Profile])
	env = setEnv(env, "MAD2_KEYBOARD_PAD", sp(map[bool]string{true: "1", false: "0"}[c.KeysAsPad]))
	if !c.KeysAsPad && os.Getenv("MAD2_MOUSE_CAPTURE") == "" { // the mouse turns the camera: hold it while the game hides the pointer
		env = setEnv(env, "MAD2_MOUSE_CAPTURE", sp("auto"))
	}
	if c.VSync {
		env = setEnv(env, "MAD2_NOVSYNC", nil)
		// The recomp's own limiter: XWayland does not pace the frames, and DXVK's limiter loses 5-10 % of them.
		if hz := c.capHz(); hz > 0 {
			env = setEnv(env, "MAD2_FPS_LIMIT", sp(fmt.Sprint(hz)))
		}
	} else {
		env = setEnv(env, "MAD2_NOVSYNC", sp("1"))
		env = setEnv(env, "MAD2_FPS_LIMIT", nil)
	}
	if c.Audio {
		env = setEnv(env, "MAD2_AUDIO_OFF", nil)
	} else {
		env = setEnv(env, "MAD2_AUDIO_OFF", sp("1"))
	}
	mon := c.Monitor
	if mon == 0 && c.Window != "" && len(monitors) > 0 { // fullscreen without a choice: the first (main) monitor, whose shape pictureSize looked at
		mon = 1
	}
	if mon > 0 {
		// Index and name: the game's SDL may enumerate in another order (X11 vs Wayland), the name wins when it matches.
		env = setEnv(env, "MAD2_MONITOR", sp(fmt.Sprint(mon-1)))
		if mon-1 < len(monitors) {
			mi := monitors[mon-1]
			env = setEnv(env, "MAD2_MONITOR_NAME", sp(mi.Name))
			if mi.W > 0 && mi.H > 0 { // fallback when the game's own SDL lists fewer displays than the launcher's
				env = setEnv(env, "MAD2_MONITOR_RECT", sp(fmt.Sprintf("%d,%d,%d,%d", mi.X, mi.Y, mi.W, mi.H)))
			}
		}
	} else {
		env = setEnv(env, "MAD2_MONITOR_RECT", nil)
		env = setEnv(env, "MAD2_MONITOR", nil)
		env = setEnv(env, "MAD2_MONITOR_NAME", nil)
	}
	if c.GameDir != "" {
		env = setEnv(env, "MAD2_GAME_DIR", sp(c.GameDir))
	}
	gd := findGameDir(root, c)
	if exe := filepath.Join(gd, "Mad2Demo.exe"); gd != "" && os.Getenv("MAD2_EXE_IMAGE") == "" {
		if _, err := os.Stat(exe); err == nil { // the program file the recomp reads; an install carries it
			env = setEnv(env, "MAD2_EXE_IMAGE", sp(exe))
		}
	}
	if os.Getenv("MAD2_ICONS_FILE") == "" && exists(c.iconsFile(root)) {
		env = setEnv(env, "MAD2_ICONS_FILE", sp(c.iconsFile(root)))
	}
	if os.Getenv("MAD2_M1CLIPS") == "" && c.FirstGame != "" && exists(mad1Path()) {
		env = setEnv(env, "MAD2_M1CLIPS", sp(mad1Path()))
	}
	if os.Getenv("MAD2_MAD1GOLF") == "" {
		env = setEnv(env, "MAD2_MAD1GOLF", map[bool]*string{true: sp(golfDir())}[c.miniOn() && exists(filepath.Join(golfDir(), golfStamp))])
	}
	if os.Getenv("MAD2_MAD1RAVE") == "" {
		env = setEnv(env, "MAD2_MAD1RAVE", map[bool]*string{true: sp(raveDir())}[c.miniOn() && exists(filepath.Join(raveDir(), golfStamp))])
	}
	if os.Getenv("MAD2_MAD1SHUFFLE") == "" {
		env = setEnv(env, "MAD2_MAD1SHUFFLE", map[bool]*string{true: sp(shuffleDir())}[c.miniOn() && exists(filepath.Join(shuffleDir(), golfStamp))])
	}
	if os.Getenv("MAD2_MAD1LEVEL") == "" {
		env = setEnv(env, "MAD2_MAD1LEVEL", nil)
		if c.storyReady() { // its coins are not the ones of the real Waterhole: saves of its own
			env = setEnv(env, "MAD2_MAD1LEVEL", sp(storyLevelDir(c.Story)))
			if os.Getenv("MAD2_MAD1MOVES") == "" { // its levels are built for them, and without a saved game the cheat cannot be unlocked
				env = setEnv(env, "MAD2_MAD1MOVES", sp("1"))
			}
			if os.Getenv("MAD2_SAVE_DIR") == "" {
				dir := filepath.Join(stateDir(), "first-game-saves", c.Story)
				if err := os.MkdirAll(dir, 0o755); err != nil {
					return nil, err
				}
				env = setEnv(env, "MAD2_SAVE_DIR", sp(dir))
				if os.Getenv("MAD2_ACH_FILE") == "" { // one list of achievements for everything
					env = setEnv(env, "MAD2_ACH_FILE", sp(filepath.Join(gd, "saves", "achievements.txt")))
				}
			}
		}
	}
	if code := chosenLanguage(c, readInstall(gd)).code; code != "" {
		env = setEnv(env, "MAD2_LANGUAGE", sp(code))
	} else {
		env = setEnv(env, "MAD2_LANGUAGE", nil)
	}
	if c.demo && os.Getenv("MAD2_SAVE_DIR") == "" { // the demo writes save_game0 as soon as it starts: keep it away from the real saves
		env = setEnv(env, "MAD2_SAVE_DIR", sp(filepath.Join(gd, "saves-demo")))
	}
	return env, nil
}

// findRoot locates the recomp tree (the folder holding run-retail.sh): --root, $MAD2_RECOMP_ROOT, the
// executable's folder and its parents, then the working directory and its parents.
func findRoot(flagRoot string) (string, error) {
	var cands []string
	if flagRoot != "" {
		cands = append(cands, flagRoot) // asked for: never fall back to another tree
	} else {
		if e := os.Getenv("MAD2_RECOMP_ROOT"); e != "" {
			cands = append(cands, e)
		}
		if exe, err := os.Executable(); err == nil {
			cands = append(cands, filepath.Dir(exe))
		}
		if wd, err := os.Getwd(); err == nil {
			cands = append(cands, wd)
		}
	}
	for _, c := range cands {
		for d := c; ; d = filepath.Dir(d) {
			for _, rs := range append([]string{filepath.Join("source", "metadata", "dlls.json")}, variantRun...) { // (a fresh download has no program yet)
				if st, err := os.Stat(filepath.Join(d, rs)); err == nil && !st.IsDir() {
					return d, nil
				}
			}
			if d == filepath.Dir(d) {
				break
			}
		}
	}
	return "", errors.New("this is not the recomp's folder: keep the launcher where it was unpacked, or pass --root DIR")
}

// capHz is the frame cap in Hz that VSync implies (0 = none).
func (c Config) capHz() int {
	if v := capValues[clamp(c.FPSCap, 0, len(capValues)-1)]; v > 0 {
		return v
	}
	return autoRefresh
}
