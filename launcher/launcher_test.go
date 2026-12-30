package main

import (
	"encoding/binary"
	"hash/crc32"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
	"unsafe"
)

func TestPatchGfxReplaceAndInsert(t *testing.T) {
	// demo-style: keys present
	in := []byte("<root>\n\t<Gfx\n\t\tScreenWidth = \"1280\"\n\t\tVideoQuality = \"2\"\n\t/>\n</root>")
	out := string(patchGfx(in, [][2]string{{"ScreenWidth", "1024"}, {"VideoQuality", "1"}}))
	if !strings.Contains(out, `ScreenWidth = "1024"`) || !strings.Contains(out, `VideoQuality = "1"`) || strings.Contains(out, "1280") {
		t.Fatalf("replace failed:\n%s", out)
	}
	// retail-style: keys absent, must be inserted inside <Gfx
	in = []byte("<root>\n\t<Gfx\n\t\tsoftwareBlending = \"false\"\n\t/>\n</root>")
	out = string(patchGfx(in, [][2]string{{"ScreenHeight", "768"}, {"VideoSettingsSet", "1"}}))
	gfx := out[strings.Index(out, "<Gfx"):strings.Index(out, "/>")]
	if !strings.Contains(gfx, `ScreenHeight = "768"`) || !strings.Contains(gfx, `VideoSettingsSet = "1"`) || !strings.Contains(gfx, "softwareBlending") {
		t.Fatalf("insert failed:\n%s", out)
	}
	// no <Gfx element: unchanged, no panic
	in = []byte("<root></root>")
	if string(patchGfx(in, [][2]string{{"ScreenWidth", "1"}})) != "<root></root>" {
		t.Fatal("changed a file with no Gfx element")
	}
}

func fakeRoot(t *testing.T, script string) string {
	root := t.TempDir()
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	os.WriteFile(filepath.Join(root, variantRun[1]), []byte(script), 0o755)
	os.MkdirAll(filepath.Join(root, "override-retail"), 0o755)
	os.WriteFile(filepath.Join(root, "override-retail", "alchemy.xml"), []byte("<root><Gfx\n\tScreenWidth = \"1\"\n/></root>"), 0o644)
	return root
}

func TestLaunchEnv(t *testing.T) {
	root := fakeRoot(t, "#!/bin/sh\n")
	t.Setenv("MAD2_NOVSYNC", "1") // inherited value must be cleared when vsync is on
	t.Setenv("MAD2_AUDIO_OFF", "1")
	c := plainConfig()
	c.GameDir = "/some/game"
	env, err := launchEnv(root, c)
	if err != nil {
		t.Fatal(err)
	}
	joined := "\n" + strings.Join(env, "\n") + "\n"
	for _, want := range []string{"\nMAD2_WINDOW_SIZE=1024x768\n", "\nMAD2_GPU=1\n", "\nMAD2_KEYBOARD_PAD=0\n", "\nMAD2_MOUSE_CAPTURE=auto\n", "\nMAD2_GAME_DIR=/some/game\n"} {
		if !strings.Contains(joined, want) {
			t.Errorf("missing %q", want)
		}
	}
	if strings.Contains(joined, "\nMAD2_NOVSYNC=") || strings.Contains(joined, "\nMAD2_AUDIO_OFF=") {
		t.Error("inherited NOVSYNC/AUDIO_OFF not cleared")
	}
	c.VSync, c.Audio, c.GPU, c.KeysAsPad = false, false, false, true
	env, _ = launchEnv(root, c)
	joined = "\n" + strings.Join(env, "\n") + "\n"
	for _, want := range []string{"\nMAD2_NOVSYNC=1\n", "\nMAD2_AUDIO_OFF=1\n", "\nMAD2_GPU=0\n", "\nMAD2_KEYBOARD_PAD=1\n"} {
		if !strings.Contains(joined, want) {
			t.Errorf("missing %q", want)
		}
	}
}

func TestSlowProfileEnv(t *testing.T) {
	root := fakeRoot(t, "#!/bin/sh\n")
	c := plainConfig()
	c.Profile = true
	env, err := launchEnv(root, c)
	if err != nil {
		t.Fatal(err)
	}
	joined := "\n" + strings.Join(env, "\n") + "\n"
	if !strings.Contains(joined, "\nMAD2_WINPROF=1\n") {
		t.Error("MAD2_WINPROF missing when the Slow-PC profile row is on")
	}
	c.Profile = false
	env, _ = launchEnv(root, c)
	joined = "\n" + strings.Join(env, "\n") + "\n"
	if strings.Contains(joined, "\nMAD2_WINPROF=") {
		t.Error("MAD2_WINPROF should be off when the row is off")
	}
}

func waitFor(t *testing.T, r *runner, running bool) string {
	for i := 0; i < 100; i++ {
		if got, _, st := r.snapshot(); got == running {
			return st
		}
		time.Sleep(50 * time.Millisecond)
	}
	t.Fatalf("runner never reached running=%v", running)
	return ""
}

func TestRunnerStartStop(t *testing.T) {
	needsShell(t)
	root := fakeRoot(t, "#!/bin/sh\nsleep 30\n")
	r := &runner{}
	if err := r.start(root, defaultConfig()); err != nil {
		t.Fatal(err)
	}
	waitFor(t, r, true)
	r.stop()
	if st := waitFor(t, r, false); !strings.HasPrefix(st, "Stopped") {
		t.Fatalf("status after stop = %q", st)
	}
}

func TestRunnerEarlyFailureAndExit(t *testing.T) {
	needsShell(t)
	root := fakeRoot(t, "#!/bin/sh\nexit 7\n")
	r := &runner{}
	if err := r.start(root, defaultConfig()); err != nil {
		t.Fatal(err)
	}
	if st := waitFor(t, r, false); !strings.Contains(st, "failed to start (code 7") {
		t.Fatalf("status = %q", st)
	}
	root = fakeRoot(t, "#!/bin/sh\nexit 0\n")
	if err := r.start(root, defaultConfig()); err != nil {
		t.Fatal(err)
	}
	if st := waitFor(t, r, false); !strings.Contains(st, "exited normally") {
		t.Fatalf("status = %q", st)
	}
}

func TestMissingScript(t *testing.T) {
	root := fakeRoot(t, "#!/bin/sh\n")
	c := plainConfig()
	c.Variant = 0 // demo: no run.sh in the fake root
	if err := (&runner{}).start(root, c); err == nil {
		t.Fatal("expected an error for a missing run.sh")
	}
}

// ---- synthetic input -----------------------------------------------------------

func keyEv(sc uint32) *event {
	var e event
	e[0], e[1] = 0x00, 0x03 // SDL_EVENT_KEY_DOWN = 0x300
	e[24] = byte(sc)
	e[36] = 1
	return &e
}

func clickEv(x, y float32) *event { // window pixels; the UI divides by scale
	var e event
	e[0], e[1] = 0x01, 0x04 // SDL_EVENT_MOUSE_BUTTON_DOWN = 0x401
	e[24], e[25] = 1, 1
	*(*float32)(unsafe.Pointer(&e[28])) = x
	*(*float32)(unsafe.Pointer(&e[32])) = y
	return &e
}

// plainConfig is a configuration without any extras.
func plainConfig() Config {
	return Config{Variant: 1, Res: 2, Quality: 1, VSync: true, Audio: true, GPU: true, HudWide: true}
}

func newTestUI(t *testing.T, script string) *ui {
	root := fakeRoot(t, script)
	return &ui{cfg: plainConfig(), root: root, run: &runner{}, sel: rPlay, hover: -1, folder: make(chan folderPick, 1), done: make(chan string, 1)}
}

func TestKeyboardNavigationAndPersistence(t *testing.T) {
	u := newTestUI(t, "#!/bin/sh\n")
	u.handle(keyEv(scRight)) // Launch -> Launch demo
	if u.sel != rDemo {
		t.Fatalf("sel = %d, want the demo button", u.sel)
	}
	u.handle(keyEv(scLeft)) // and back
	for i := 0; i < rPlay-rGPU; i++ {
		u.handle(keyEv(scUp))
	}
	if u.sel != rGPU {
		t.Fatalf("sel = %d, want %d", u.sel, rGPU)
	}
	u.handle(keyEv(scReturn)) // GPU -> GPU, Direct3D 11 -> software
	if !u.cfg.GPU || !u.cfg.D3D11 {
		t.Fatal("Enter on Renderer should have chosen Direct3D 11")
	}
	u.handle(keyEv(scReturn))
	if u.cfg.GPU || u.cfg.D3D11 {
		t.Fatal("Enter on Renderer again should have turned the GPU off")
	}
	u.sel = rQuality
	u.handle(keyEv(scRight))
	u.handle(keyEv(scRight)) // Medium -> High -> wraps to Low
	if u.cfg.Quality != 0 {
		t.Fatalf("quality = %d, want 0 (wrapped)", u.cfg.Quality)
	}
	u.handle(keyEv(scLeft)) // Low -> wraps back to High
	if u.cfg.Quality != 2 {
		t.Fatalf("quality = %d, want 2", u.cfg.Quality)
	}
	if got := loadConfig(); got.Quality != 2 || got.GPU {
		t.Fatalf("settings were not persisted: %+v", got)
	}
	u.handle(keyEv(scEscape))
	if !u.quit {
		t.Fatal("Esc should quit")
	}
}

func TestMouseClicks(t *testing.T) {
	needsShell(t)
	u := newTestUI(t, "#!/bin/sh\nsleep 30\n")
	rowMidY := func(row int) float32 { return (float32(rowY0+row*rowH) + 9) * scale }
	// right half of the Resolution value area = next, left half = previous
	u.handle(clickEv(370*scale, rowMidY(rRes)))
	if u.cfg.Res != 3 {
		t.Fatalf("res = %d, want 3", u.cfg.Res)
	}
	u.handle(clickEv(valX0*scale+4, rowMidY(rRes)))
	if u.cfg.Res != 2 {
		t.Fatalf("res = %d, want 2", u.cfg.Res)
	}
	// clicking the label only selects the row
	u.handle(clickEv(40, rowMidY(rVSync)))
	if u.sel != rVSync || !u.cfg.VSync {
		t.Fatalf("label click: sel=%d vsync=%v", u.sel, u.cfg.VSync)
	}
	// Play starts, settings freeze while running, Play (now Stop) stops
	py := (float32(playY) + playH - 2) * scale // the bottom edge of the button, the part the old grid missed
	u.handle(clickEv(200, py))
	waitFor(t, u.run, true)
	before := u.cfg.Res
	u.handle(clickEv(370*scale, rowMidY(rRes)))
	if u.cfg.Res != before {
		t.Fatal("settings changed while the game was running")
	}
	u.handle(clickEv(200, py))
	waitFor(t, u.run, false)
}

func TestFrameCap(t *testing.T) {
	root := fakeRoot(t, "#!/bin/sh\n")
	c := plainConfig()
	autoRefresh = 75
	env, _ := launchEnv(root, c) // vsync on, Auto
	if j := "\n" + strings.Join(env, "\n") + "\n"; !strings.Contains(j, "\nMAD2_FPS_LIMIT=75\n") {
		t.Errorf("Auto cap should use the display refresh (75): %v", env)
	}
	c.FPSCap = 4 // 144
	env, _ = launchEnv(root, c)
	if j := "\n" + strings.Join(env, "\n") + "\n"; !strings.Contains(j, "\nMAD2_FPS_LIMIT=144\n") {
		t.Errorf("explicit 144 cap missing: %v", env)
	}
	c.VSync = false
	env, _ = launchEnv(root, c)
	if j := "\n" + strings.Join(env, "\n") + "\n"; strings.Contains(j, "MAD2_FPS_LIMIT") {
		t.Error("no cap expected with vsync off")
	}
}

func TestDeltaRoundTrip(t *testing.T) {
	src := make([]byte, 200000)
	for i := range src {
		src[i] = byte(i*7 + i/251)
	}
	dst := append([]byte{}, src[:50000]...)
	dst = append(dst, []byte("INSERTED BYTES THAT ARE NEW, longer than a window of thirty-two")...)
	dst = append(dst, src[50000:120000]...)
	dst[60000] ^= 0xff // a same-size edit
	dst = append(dst, src[130000:]...)
	d := makeDelta(src, dst)
	if len(d) > 2000 {
		t.Fatalf("delta is %d bytes for a tiny edit", len(d))
	}
	got, err := applyDelta(src, d)
	if err != nil || string(got) != string(dst) {
		t.Fatalf("round trip failed: %v", err)
	}
	if _, err := applyDelta(src[:100], d); err == nil {
		t.Fatal("delta applied to the wrong source")
	}
}

// a delta may copy from the same file of another archive too (a level put together from two)
func TestDeltaTwoSources(t *testing.T) {
	game, dir := t.TempDir(), t.TempDir()
	one, two := text("ground", 4000), text("plane", 4000)
	putBld(t, filepath.Join(game, "b.bld"), map[string][]byte{"level.bld": two})
	both := append(append([]byte{}, one...), two...)
	merged := append(append([]byte("new"), two[500:]...), one...)
	put(t, filepath.Join(dir, "d"), makeDelta(both, merged))
	crc := crc32.ChecksumIEEE
	f := PatchFile{Entry: "level.bld", SrcCRC32: crc(one), DstCRC32: crc(merged), Delta: "d", Also: []PatchSource{{Archive: "b.bld", Entry: "level.bld", CRC32: crc(two)}}}
	p := &PatchPack{dir: dir}
	in := append(make([]byte, 0, len(both)+100), one...)
	got, err := p.patch(game, "a", in, f)
	if err != nil || string(got) != string(merged) {
		t.Fatalf("two sources: %v", err)
	}
	// lists with something added to them
	raw := make([]byte, 4+12+8)
	le := binary.LittleEndian
	for i, v := range []float32{1.5, -2, 3} {
		le.PutUint32(raw[4+4*i:], math.Float32bits(v))
	}
	copy(raw[16:], []byte{1, 0, 2, 0, 3, 0, 9, 0})
	l, err := PatchMoved{Off: 4, N: 1, Corners: true, From: [3]float64{10, 0, 1}, To: [3]float64{0, 2, 0.5}}.make(raw)
	if err != nil || math.Float32frombits(le.Uint32(l)) != 11.5 || math.Float32frombits(le.Uint32(l[4:])) != -4 || math.Float32frombits(le.Uint32(l[8:])) != 3.5 {
		t.Errorf("moved corners: %v %v", l, err)
	}
	if l, err = (PatchMoved{Off: 16, N: 1, By: 300}).make(raw); err != nil || string(l) != "\x2d\x01\x2e\x01\x2f\x01\x09\x00" {
		t.Errorf("moved triangles: %v %v", l, err)
	}
	if _, err = (PatchMoved{Off: 17, N: 1}).make(raw); err == nil {
		t.Error("a list past the end must be refused")
	}
	if x := in[:len(in)+1]; x[len(in)] != 0 {
		t.Error("the caller's buffer was written to")
	}
	f.Also[0].CRC32++
	if _, err := p.patch(game, "a", one, f); err == nil || !strings.Contains(err.Error(), "not the game version") {
		t.Errorf("a wrong second source must be refused: %v", err)
	}
	f.Also[0].CRC32--
	if _, err := p.patch(t.TempDir(), "a", one, f); err == nil {
		t.Error("a missing second source must be refused")
	}
}

func TestMonitorEnv(t *testing.T) {
	root := fakeRoot(t, "#!/bin/sh\n")
	t.Setenv("MAD2_MONITOR", "7") // inherited values must not leak through when the row is Auto
	t.Setenv("MAD2_MONITOR_NAME", "stale")
	monitors = []monitorInfo{{"DP-1", 0, 0, 2560, 1440}, {"HDMI-A-1", 5560, 0, 1920, 1080}}
	defer func() { monitors = nil }()
	c := plainConfig()
	env, _ := launchEnv(root, c) // Auto
	if j := "\n" + strings.Join(env, "\n") + "\n"; strings.Contains(j, "\nMAD2_MONITOR") {
		t.Errorf("Auto must not set MAD2_MONITOR*: %v", env)
	}
	c.Monitor = 2 // second display
	env, _ = launchEnv(root, c)
	j := "\n" + strings.Join(env, "\n") + "\n"
	for _, want := range []string{"\nMAD2_MONITOR=1\n", "\nMAD2_MONITOR_NAME=HDMI-A-1\n", "\nMAD2_MONITOR_RECT=5560,0,1920,1080\n"} {
		if !strings.Contains(j, want) {
			t.Errorf("missing %q in %v", want, env)
		}
	}
	u := &ui{cfg: c}
	if v := u.value(rMonitor); !strings.Contains(v, "HDMI-A-1") {
		t.Errorf("row value %q should name the display", v)
	}
	u.adjust(rMonitor, 1) // 2 -> wraps through 3 entries (Auto + 2) back to Auto
	if u.cfg.Monitor != 0 {
		t.Errorf("monitor row should wrap to Auto, got %d", u.cfg.Monitor)
	}
}

func padEv(typ, which uint32, b uint8, val int16) *event {
	var ev event
	binary.LittleEndian.PutUint32(ev[0:], typ)
	binary.LittleEndian.PutUint32(ev[16:], which)
	ev[20] = b
	binary.LittleEndian.PutUint16(ev[24:], uint16(val))
	return &ev
}

func TestGamepad(t *testing.T) {
	u := newTestUI(t, "#!/bin/sh\n")
	press := func(b uint8) { u.handle(padEv(evPadDown, 1, b, 0)); u.handle(padEv(evPadUp, 1, b, 0)) }
	press(padRight)
	if u.sel != rDemo {
		t.Fatalf("D-pad right: sel %d", u.sel)
	}
	press(padEast) // B goes to Launch and never quits
	if u.sel != rPlay || u.quit {
		t.Fatalf("B: sel %d quit %v", u.sel, u.quit)
	}
	u.sel = rVSync
	was := u.cfg.VSync
	press(padSouth)
	if u.cfg.VSync == was {
		t.Error("A did not change the setting")
	}
	// the stick moves once, repeats while held, stops in the middle, and small wobble does nothing
	u.sel = rRes
	u.handle(padEv(evPadAxis, 1, axisLeftY, 9000))
	if u.sel != rRes {
		t.Error("a small tilt moved the selection")
	}
	u.handle(padEv(evPadAxis, 1, axisLeftY, 30000))
	u.handle(padEv(evPadAxis, 1, axisLeftY, 32000))
	if u.sel != rRes+1 {
		t.Errorf("stick down: sel %d", u.sel)
	}
	now := time.Now()
	if u.pads.repeat(now) != 0 || u.pads.repeat(now.Add(repeatFirst+time.Millisecond)) != scDown || u.pads.repeat(now.Add(repeatFirst+2*time.Millisecond)) != 0 {
		t.Error("repeat timing")
	}
	u.handle(padEv(evPadAxis, 1, axisLeftX, 30000)) // the other axis does not take over
	u.handle(padEv(evPadAxis, 1, axisLeftX, 0))
	if u.pads.dir != scDown {
		t.Error("the other axis let the direction go")
	}
	u.handle(padEv(evPadAxis, 1, axisLeftY, -200))
	if u.pads.repeat(now.Add(time.Hour)) != 0 {
		t.Error("still repeating after the stick came back")
	}
	press(padBack)
	if !u.quit {
		t.Error("View does not quit")
	}
}

// Connecting, unplugging and letting go before the game starts, against fake SDL calls.
func TestGamepadLetGoForGame(t *testing.T) {
	open := map[uintptr]bool{}
	running := false
	sdlSetHint = func(_, _ *byte) bool { return true }
	sdlInitSubSystem = func(f uint32) bool { running = f == initGamepad; return true }
	sdlQuitSubSystem = func(uint32) { running = false }
	sdlOpenGamepad = func(id uint32) uintptr { open[uintptr(id)+100] = true; return uintptr(id) + 100 }
	sdlCloseGamepad = func(h uintptr) { delete(open, h) }
	sdlGetGamepadName = func(uintptr) *byte { return nil } // no name: shown as "Controller"
	defer func() { sdlInitSubSystem = nil }()
	u := newTestUI(t, "#!/bin/sh\n")
	u.pads.start()
	u.handle(padEv(evPadAdded, 1, 0, 0))
	u.handle(padEv(evPadAdded, 2, 0, 0))
	u.handle(padEv(evPadRemoved, 1, 0, 0))
	if !running || len(open) != 1 || u.pads.name() != "Controller" {
		t.Fatalf("running %v open %v name %q", running, open, u.pads.name())
	}
	u.activate(rPlay)
	if running || len(open) != 0 || u.pads.on {
		t.Error("the launcher still holds a controller while the game starts")
	}
	deadline := time.Now().Add(5 * time.Second)
	for time.Now().Before(deadline) {
		u.run.mu.Lock()
		b := u.run.busy
		u.run.mu.Unlock()
		if !b {
			break
		}
		time.Sleep(10 * time.Millisecond)
	}
	u.run.stop()
	u.pads.start()
	if !running {
		t.Error("controller not opened again")
	}
	u.handle(padEv(evPadDown, 2, padSouth, 0)) // A still held from "Yes, quit"
	u.run.mu.Lock()
	defer u.run.mu.Unlock()
	if u.run.busy || u.run.running {
		t.Error("a held button started the game again")
	}
}

func TestWindowMode(t *testing.T) {
	old := monitors
	defer func() { monitors = old }()
	monitors = []monitorInfo{{Name: "wide", W: 3440, H: 1440}, {Name: "tv", X: 3440, W: 1920, H: 1080}}
	c := defaultConfig() // 1920x1080
	for _, x := range []struct {
		mode      string
		mon       int
		size, env string
	}{{"", 0, "1920x1080", ""}, {"borderless", 0, "3440x1440", "borderless"}, {"borderless", 2, "1920x1080", "borderless"}, {"fullscreen", 1, "1920x1080", "fullscreen"}} {
		c.Window, c.Monitor = x.mode, x.mon
		env, err := launchEnv(fakeRoot(t, "#!/bin/sh\n"), c)
		if err != nil {
			t.Fatal(err)
		}
		j := "\n" + strings.Join(env, "\n") + "\n"
		mode := "" // the value that arrives, "" = not set
		if _, r, ok := strings.Cut(j, "\nMAD2_WINDOW_MODE="); ok {
			mode, _, _ = strings.Cut(r, "\n")
		}
		if !strings.Contains(j, "\nMAD2_WINDOW_SIZE="+x.size+"\n") || mode != x.env {
			t.Errorf("%+v: %s", x, j)
		}
	}
}

// needsShell skips a test whose stand-in for the game is a shell script.
func needsShell(t *testing.T) {
	if runtime.GOOS == "windows" {
		t.Skip("the stand-in for the game is a shell script")
	}
}
