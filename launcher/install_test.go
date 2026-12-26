package main

import (
	"bytes"
	"encoding/json"
	"fmt"
	"hash/crc32"
	"math/rand"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"sync/atomic"
	"testing"
	"time"

	"mad2launcher/iga"
)

func nameHash(s string) uint32 { return crc32.ChecksumIEEE([]byte(strings.ToLower(s))) } // any hash does for the tests

func put(t *testing.T, f string, b []byte) {
	t.Helper()
	os.MkdirAll(filepath.Dir(f), 0o755)
	if err := os.WriteFile(f, b, 0o644); err != nil {
		t.Fatal(err)
	}
}

func text(s string, n int) []byte { return bytes.Repeat([]byte(s+"\n"), n) }

func putArc(t *testing.T, f string, files map[string][]byte) {
	t.Helper()
	var l []iga.StoredEntry
	for n, d := range files {
		l = append(l, iga.StoredEntry{Name: n, CRC: nameHash(n), Size: uint32(len(d)), Data: d})
	}
	os.MkdirAll(filepath.Dir(f), 0o755)
	if err := iga.WriteStored(f, 2, l, nil); err != nil {
		t.Fatal(err)
	}
}

func putBld(t *testing.T, f string, files map[string][]byte) {
	t.Helper()
	var l []iga.RepackEntry
	for n, d := range files {
		l = append(l, iga.RepackEntry{Name: n, CRC: nameHash(n), Data: d})
	}
	os.MkdirAll(filepath.Dir(f), 0o755)
	if err := iga.Repack(f, l, iga.RepackOptions{Version: 2, MemoryPoolIndex: 1}); err != nil {
		t.Fatal(err)
	}
}

// arcFile reads one file of an .arc the way the engine finds it: by hash, no further from its slot than the header allows.
func arcFile(t *testing.T, f, name string) []byte {
	t.Helper()
	a, err := iga.Open(f)
	if err != nil {
		t.Fatal(err)
	}
	defer a.Close()
	h := nameHash(name)
	slot := int64(min(h/(0xFFFFFFFF/a.Header.FileCount), a.Header.FileCount-1))
	for i, e := range a.Entries {
		if e.CRC == h {
			if d := int64(i) - slot; max(d, -d) > int64(a.Header.MemoryPoolIndex) {
				t.Fatalf("%s: %s is outside the search range", f, name)
			}
			var b bytes.Buffer
			if err := a.ExtractFile(i, &b); err != nil {
				t.Fatal(err)
			}
			return b.Bytes()
		}
	}
	return nil
}

type fakeGame struct{ root, src string }

func makeFakeGame(t *testing.T) fakeGame {
	g := fakeGame{root: fakeRoot(t, "#!/bin/sh\n"), src: t.TempDir()}
	win := filepath.Join(g.src, filepath.FromSlash(streamDir))
	levels := append([]string{}, retailLevels...)
	for i := range 11 {
		levels = append(levels, fmt.Sprintf("golf_%d", i))
	}
	for _, l := range levels {
		putBld(t, filepath.Join(win, l+".bld"), map[string][]byte{"c:/x/level.bld": text("level "+l, 3000), "c:/x/ENGLISH.pak": text("words "+l, 50)})
		if l == noArcLevel {
			continue
		}
		f := map[string][]byte{l + "/own.snds": text("voice "+l, 400), l + "/pic.texs": text("pic "+l, 40)}
		switch {
		case strings.HasPrefix(l, "golf_"): // all in Golf_minigame
			f = map[string][]byte{"golf/" + l + ".snds": text("golf "+l, 300)}
		case l == "Golf_minigame":
			for i := range 11 {
				f[fmt.Sprintf("golf/golf_%d.snds", i)] = text(fmt.Sprintf("golf golf_%d", i), 300)
			}
		case l == "Soccer":
			f = map[string][]byte{"IslandFever/own.snds": text("voice IslandFever", 400)}
		case l == "RoP_MusicalChairs": // one file its stand-in lacks
			f = map[string][]byte{"rop/extra.snds": text("extra", 200)}
		case l == "Minigame_HotDurian": // one file that differs: must stay
			f = map[string][]byte{"RitesOfPassage/own.snds": text("another voice", 10)}
		case strings.HasPrefix(l, "DivingLocation_"):
			f = map[string][]byte{"IslandFever/own.snds": text("voice IslandFever", 400)}
		case l == "title" || l == "map" || l == "Credits" || l == "penguins":
			f["chatter.snds"] = text("chatter", 500)
		case l == "Waterhole" || l == "DrMelman":
			f["pair.snds"] = text("pair", 500)
		}
		putArc(t, filepath.Join(win, l+".arc"), f)
	}
	put(t, filepath.Join(win, "title_Demo.bld"), []byte("left over"))
	put(t, filepath.Join(win, "global.arc.orig"), []byte("left over"))
	for _, f := range looseFiles {
		put(t, filepath.Join(g.src, filepath.FromSlash(f)), []byte(f))
	}
	put(t, filepath.Join(g.src, "Mad2.exe"), text("exe", 5000))
	put(t, filepath.Join(g.src, "saves", "save_game0"), []byte("my save"))

	// two packs that both change global.bld, the second on top of the first, plus the install-only extras
	base := text("level global", 3000)
	one := append(text("one", 5), base...)
	two := append(text("two", 5), one...)
	pack := func(name string, p PatchPack, deltas map[string][]byte) {
		dir := filepath.Join(g.root, "patches", name)
		for n, d := range deltas {
			put(t, filepath.Join(dir, n), d)
		}
		p.Name, p.Game = name, "retail"
		b, _ := json.Marshal(p)
		put(t, filepath.Join(dir, "patch.json"), b)
	}
	crc := crc32.ChecksumIEEE
	pack("b-first", PatchPack{Files: []PatchFile{{Archive: streamDir + "global.bld", Entry: "level.bld", SrcCRC32: crc(base), DstCRC32: crc(one), Delta: "g"}},
		Redirects: []PatchRedirect{{From: streamDir + "Soccer.bld", To: streamDir + "IslandFever.bld", Var: "Mode", Value: 1}, {From: streamDir + "Soccer.arc", To: streamDir + "IslandFever.arc"}}},
		map[string][]byte{"g": makeDelta(base, one)})
	tl, tw := text("level title", 3000), text("words title", 50)
	dl, dw := append(text("demo", 9), tl...), text("demo words", 60)
	pic, exe := text("demo pic", 70), text("small exe", 20)
	pack("a-demo", PatchPack{InstallOnly: true,
		Files: []PatchFile{{Archive: streamDir + "global.bld", Entry: "level.bld", SrcCRC32: crc(one), DstCRC32: crc(two), Delta: "g"}},
		Create: []PatchCreate{{Archive: streamDir + "title_Demo.bld", Container: streamDir + "title.bld", Files: []PatchFile{
			{Entry: "level.bld", SrcCRC32: crc(tl), DstCRC32: crc(dl), Delta: "l"}, {Entry: "ENGLISH.pak", SrcCRC32: crc(tw), DstCRC32: crc(dw), Delta: "w"}}}},
		Add: []PatchAdd{{Archive: streamDir + "title.arc", Name: "demo/pic.texs", Hash: nameHash("demo/pic.texs"), DstCRC32: crc(pic), Delta: "p"},
			{Archive: streamDir + "title.arc", Name: "demo/own.snds", Hash: nameHash("demo/own.snds"), SameAs: nameHash("title/own.snds")}},
		Make:      []PatchMake{{Path: "Mad2Demo.exe", DstCRC32: crc(exe), Delta: "e"}},
		Redirects: []PatchRedirect{{From: streamDir + "title_Demo.arc", To: streamDir + "title.arc"}}},
		map[string][]byte{"g": makeDelta(one, two), "l": makeDelta(tl, dl), "w": makeDelta(tw, dw), "p": makeDelta(nil, pic), "e": makeDelta(nil, exe)})
	return g
}

func quiet(int64, int64, string) {}
func never() bool                { return false }

func TestInstall(t *testing.T) {
	g := makeFakeGame(t)
	dst := filepath.Join(t.TempDir(), "new", "game")
	win := filepath.Join(dst, filepath.FromSlash(streamDir))

	// interrupted in the middle, then continued: finished files are not written again
	var calls atomic.Int32
	err := installGame(g.root, g.src, dst, func(done, total int64, _ string) {
		if total > 1 && done > total/2 {
			calls.Store(1)
		}
	}, func() bool { return calls.Load() > 0 })
	if err != iga.ErrCancelled {
		t.Fatalf("cancelled install returned %v", err)
	}
	in := readInstall(dst)
	if in == nil || in.Complete || len(in.Files) == 0 {
		t.Fatalf("state after the interruption: %+v", in)
	}
	if err := useInstall(in, dst, t.TempDir()); err == nil {
		t.Fatal("an unfinished install must not start")
	}
	var one string
	for rel := range in.Files {
		one = rel
	}
	before, _ := os.Stat(filepath.Join(dst, one))
	os.WriteFile(filepath.Join(win, "map.bld.pieces.part"), []byte("half"), 0o644)
	put(t, filepath.Join(dst, "saves", "save_game0"), []byte("newer save"))
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
		t.Fatal(err)
	}
	if after, _ := os.Stat(filepath.Join(dst, one)); !after.ModTime().Equal(before.ModTime()) {
		t.Errorf("%s was written again", one)
	}
	if b, _ := os.ReadFile(filepath.Join(dst, "saves", "save_game0")); string(b) != "newer save" {
		t.Error("a save in the install was replaced")
	}

	in = readInstall(dst)
	if !in.Complete || !in.hasDemo() || in.Source != realPath(g.src) {
		t.Fatalf("finished install: %+v", in)
	}
	gone := func(names ...string) {
		for _, n := range names {
			if _, err := os.Stat(filepath.Join(win, n)); err == nil {
				t.Errorf("%s should not be in the install", n)
			}
		}
	}
	gone("Soccer.bld", "Soccer.arc", "golf_3.arc", "DivingLocation_Waterhole.arc", "RoP_MusicalChairs.arc", "title_Demo.arc", "global.arc.orig", "map.bld", "map.bld.pieces.part")
	if _, err := iga.Stat(filepath.Join(win, "golf_3.bld")); err != nil {
		t.Error("golf_3.bld is needed")
	}
	for what, c := range map[string][2][]byte{
		"patched twice":      {mustEntry(t, filepath.Join(win, "global.bld")), append(text("two", 5), append(text("one", 5), text("level global", 3000)...)...)},
		"demo level":         {mustEntry(t, filepath.Join(win, "title_Demo.bld")), append(text("demo", 9), text("level title", 3000)...)},
		"demo picture":       {arcFile(t, filepath.Join(win, "title.arc"), "demo/pic.texs"), text("demo pic", 70)},
		"shared data":        {arcFile(t, filepath.Join(win, "title.arc"), "demo/own.snds"), text("voice title", 400)},
		"moved voice":        {arcFile(t, filepath.Join(win, "global.arc"), "chatter.snds"), text("chatter", 500)},
		"moved voice, level": {arcFile(t, filepath.Join(win, "map.arc"), "chatter.snds"), nil},
		"pair stays":         {arcFile(t, filepath.Join(win, "DrMelman.arc"), "pair.snds"), text("pair", 500)},
		"file added":         {arcFile(t, filepath.Join(win, "RitesOfPassage.arc"), "rop/extra.snds"), text("extra", 200)},
		"different one kept": {arcFile(t, filepath.Join(win, "Minigame_HotDurian.arc"), "RitesOfPassage/own.snds"), text("another voice", 10)},
	} {
		if !bytes.Equal(c[0], c[1]) {
			t.Errorf("%s: got %d bytes, want %d", what, len(c[0]), len(c[1]))
		}
	}
	if b, _ := os.ReadFile(filepath.Join(dst, "Mad2Demo.exe")); !bytes.Equal(b, text("small exe", 20)) {
		t.Error("Mad2Demo.exe is wrong")
	}

	for _, f := range looseFiles {
		if b, _ := os.ReadFile(filepath.Join(dst, filepath.FromSlash(f))); string(b) != f {
			t.Errorf("%s is missing", f)
		}
	}

	// a second run has nothing to do; a changed pack only rewrites what it touches
	st := func(n string) string { s, _, _ := fileStamp(filepath.Join(win, n)); return s }
	title, water := st("title_Demo.bld.pieces"), st("Waterhole.bld.pieces")
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil || st("title_Demo.bld.pieces") != title {
		t.Fatalf("second run: %v", err)
	}
	if err := os.RemoveAll(filepath.Join(g.root, "patches", "a-demo")); err != nil {
		t.Fatal(err)
	}
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
		t.Fatal(err)
	}
	gone("title_Demo.bld", "title_Demo.bld.pieces")
	if st("Waterhole.bld.pieces") != water || readInstall(dst).hasDemo() {
		t.Error("the update touched the wrong files")
	}
}

// The pool of level data: an install of an older launcher, damage, and what updates leave behind.
func TestInstallPool(t *testing.T) {
	g := makeFakeGame(t)
	r := rand.New(rand.NewSource(1))
	noise := func(n int) []byte { b := make([]byte, n); r.Read(b); return b }
	src := filepath.Join(g.src, filepath.FromSlash(streamDir))
	level := map[string][]byte{}
	set := func(l string, d []byte) {
		level[l] = d
		putBld(t, filepath.Join(src, l+".bld"), map[string][]byte{"c:/x/level.bld": d, "c:/x/ENGLISH.pak": text("words "+l, 50)})
	}
	shared := noise(900 << 10)
	set("map", append(noise(100<<10), shared...))
	set("Credits", append(noise(33333), shared...))
	set("Waterhole", noise(700<<10))
	set("penguins", nil)
	dst := t.TempDir()
	win := filepath.Join(dst, filepath.FromSlash(streamDir))
	run := func() {
		t.Helper()
		if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
			t.Fatal(err)
		}
		for l, d := range level {
			if !bytes.Equal(mustEntry(t, filepath.Join(win, l+".bld")), d) {
				t.Errorf("%s is wrong", l)
			}
		}
		left, _ := filepath.Glob(filepath.Join(win, "*.bld"))
		parts, _ := filepath.Glob(filepath.Join(win, "*.part"))
		if len(left)+len(parts) > 0 {
			t.Errorf("left over: %v %v", left, parts)
		}
	}
	pool := func() (string, int64) {
		t.Helper()
		l, _ := filepath.Glob(filepath.Join(win, "levels-*.pool"))
		if len(l) != 1 {
			t.Fatalf("pools: %v", l)
		}
		st, _ := os.Stat(l[0])
		return l[0], st.Size()
	}

	// an older install: a plain file it knows of and one it does not
	put(t, filepath.Join(win, "map.bld"), []byte("old"))
	put(t, filepath.Join(win, "Credits.bld"), []byte("old"))
	if err := (&installInfo{Complete: true, Files: map[string]installedFile{streamDir + "map.bld": {3, "x"}}}).write(dst); err != nil {
		t.Fatal(err)
	}
	run()
	name, size := pool()
	if size > 2<<20 {
		t.Errorf("shared data is stored twice: %d", size)
	}

	// damage in the middle, then a missing end
	b, _ := os.ReadFile(name)
	b[len(b)/2] ^= 1
	put(t, name, b)
	run()
	name, _ = pool()
	b, _ = os.ReadFile(name)
	put(t, name, b[:len(b)-5000])
	if err := useInstall(readInstall(dst), dst, t.TempDir()); err == nil {
		t.Error("a pool that is too short must not start")
	}
	run()
	name, _ = pool()
	os.Remove(name)
	run()

	// a level that changes leaves pieces behind: a new pool without them
	name, size = pool()
	set("Waterhole", noise(700<<10))
	run()
	if n, s := pool(); n == name || s > size+size/8 {
		t.Errorf("the pool was not tidied: %s %d, was %s %d", n, s, name, size)
	}
	if err := useInstall(readInstall(dst), dst, t.TempDir()); err != nil {
		t.Error(err)
	}
}

// Streamed files: what packs and what two archives have is in the pool, the rest in X.arc.data.
func TestInstallStreams(t *testing.T) {
	g := makeFakeGame(t)
	r := rand.New(rand.NewSource(2))
	noise := func(n int) []byte { b := make([]byte, n); r.Read(b); return b }
	src := filepath.Join(g.src, filepath.FromSlash(streamDir))
	movie := noise(1 << 20)
	want := map[string]map[string][]byte{
		"map":     {"map/a.hkt": text("animation", 40000), "map/a.snds": noise(300001), "both.bik": movie, "map/none.snds": {}},
		"Credits": {"credits/a.snds": noise(70000), "both.bik": movie, "credits/b.hkt": append(noise(1000), text("x", 99999)...)},
	}
	for l, f := range want {
		putArc(t, filepath.Join(src, l+".arc"), f)
	}
	dst := t.TempDir()
	win := filepath.Join(dst, filepath.FromSlash(streamDir))
	size := func(pattern string) (n int64) {
		l, _ := filepath.Glob(filepath.Join(win, pattern))
		for _, f := range l {
			st, _ := os.Stat(f)
			n += st.Size()
		}
		return n
	}
	run := func(what string) {
		t.Helper()
		if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
			t.Fatalf("%s: %v", what, err)
		}
		for l, fs := range want {
			for n, d := range fs {
				if !bytes.Equal(arcFile(t, filepath.Join(win, l+".arc"), n), d) {
					t.Errorf("%s: %s in %s is wrong", what, n, l)
				}
			}
		}
		if a, b := size("*.arc"), size("*.part"); a+b > 0 {
			t.Errorf("%s: left over", what)
		}
		if err := useInstall(readInstall(dst), dst, t.TempDir()); err != nil {
			t.Errorf("%s: %v", what, err)
		}
	}
	broken := func(what string) {
		t.Helper()
		if useInstall(readInstall(dst), dst, t.TempDir()) == nil {
			t.Errorf("%s: must not start", what)
		}
		run(what)
	}
	put(t, filepath.Join(win, "map.arc"), []byte("old"))
	put(t, filepath.Join(win, "Credits.arc"), []byte("old"))
	put(t, filepath.Join(win, "Gone.arc.data"), []byte("old"))
	if err := (&installInfo{Complete: true, Files: map[string]installedFile{streamDir + "map.arc": {3, "x"}}}).write(dst); err != nil {
		t.Fatal(err)
	}
	run("older install")
	if p, d := size("streams-*.pool"), size("map.arc.data")+size("Credits.arc.data"); p > 1200<<10 || d != 370001 || size("Gone.*") > 0 {
		t.Errorf("pool %d, data %d", p, d)
	}
	data := filepath.Join(win, "map.arc.data")
	b, _ := os.ReadFile(data)
	put(t, data, b[:len(b)-1])
	broken("data cut off")
	os.Remove(data)
	broken("data missing")
	l, _ := filepath.Glob(filepath.Join(win, "streams-*.pool"))
	b, _ = os.ReadFile(l[0])
	b[len(b)/2] ^= 1
	put(t, l[0], b)
	run("pool damaged")
	os.Remove(l[0])
	broken("pool missing")
	want["map"]["map/a.snds"] = noise(200000)
	putArc(t, filepath.Join(src, "map.arc"), want["map"])
	run("changed")
	if d := size("map.arc.data"); d != 200000 {
		t.Errorf("data %d after the change", d)
	}
}

func mustEntry(t *testing.T, f string) []byte {
	t.Helper()
	b, err := readEntry(f, "level.bld")
	if err != nil {
		t.Fatal(err)
	}
	return b
}

func TestInstallRefusals(t *testing.T) {
	g := makeFakeGame(t)
	full := t.TempDir()
	put(t, filepath.Join(full, "holiday.jpg"), []byte("x"))
	if got := installTarget(full); got == full || !strings.HasPrefix(got, full) {
		t.Errorf("a folder with other files needs a subfolder, got %s", got)
	}
	link := filepath.Join(t.TempDir(), "link")
	if runtime.GOOS == "windows" || os.Symlink(g.src, link) != nil {
		link = g.src // a link needs special rights there
	}
	for what, dst := range map[string]string{"not empty": full, "the game itself": g.src, "inside the game": filepath.Join(g.src, "sub"), "through a link": filepath.Join(link, "sub"), "around the game": filepath.Dir(g.src), "none": ""} {
		if err := installGame(g.root, g.src, dst, quiet, never); err == nil {
			t.Errorf("%s: no error", what)
		}
	}
	if _, err := os.Stat(filepath.Join(g.src, "sub")); err == nil {
		t.Error("something was created in the original folder")
	}
	// another game version: refused (the patched files are made first), and never taken for a finished install
	putArc(t, filepath.Join(g.src, filepath.FromSlash(streamDir), "global.bld"), map[string][]byte{"level.bld": []byte("other"), "ENGLISH.pak": []byte("words")})
	dst := filepath.Join(t.TempDir(), "x")
	if err := installGame(g.root, g.src, dst, quiet, never); err == nil || !strings.Contains(err.Error(), "game version") {
		t.Errorf("other game version: %v", err)
	}
	if readInstall(dst).Complete {
		t.Error("an install of a version that does not work counts as finished")
	}
	os.Remove(filepath.Join(g.src, filepath.FromSlash(streamDir), "map.arc"))
	if err := installGame(g.root, g.src, dst, quiet, never); err == nil || !strings.Contains(err.Error(), "map.arc") {
		t.Errorf("incomplete copy: %v", err)
	}
}

func TestLaunchInstalled(t *testing.T) {
	g := makeFakeGame(t)
	c := defaultConfig()
	c.GameDir, c.Patch = g.src, true
	if _, err := demoConfig(g.root, c); err == nil {
		t.Error("a retail folder has no demo to launch")
	}
	dst := filepath.Join(t.TempDir(), "game")
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
		t.Fatal(err)
	}
	old := overrideDir(g.root, c)
	c.GameDir = dst
	ov := overrideDir(g.root, c)
	if ov == old {
		t.Fatal("an install must not share the override folder with the original game")
	}
	if err := preparePatches(g.root, c, func(string) {}); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(filepath.Join(ov, redirectsFile))
	for _, want := range []string{"Soccer.bld\t" + streamDir + "IslandFever.bld\tMode\t1\n", "golf_3.arc\t" + streamDir + "Golf_minigame.arc\n", "title_Demo.arc\t" + streamDir + "title.arc\n"} {
		if !strings.Contains(string(b), want) {
			t.Errorf("redirects lack %q:\n%s", want, b)
		}
	}
	if _, err := os.Stat(filepath.Join(ov, "Content")); err == nil {
		t.Error("archives were patched again")
	}
	d, err := demoConfig(g.root, c)
	if err != nil {
		t.Fatal(err)
	}
	os.WriteFile(filepath.Join(g.root, "override-retail", "alchemy.xml"), []byte("<root><Gfx\n/><Tfb\n\tstartLevel = \"title\"\n\tisDemo = \"false\"\n/></root>"), 0o644)
	env, err := launchEnv(g.root, d)
	if err != nil {
		t.Fatal(err)
	}
	j := "\n" + strings.Join(env, "\n") + "\n"
	x, _ := os.ReadFile(filepath.Join(ov, "alchemy.xml"))
	if !strings.Contains(string(x), `startLevel = "title_Demo"`) || !strings.Contains(string(x), `isDemo = "true"`) || !strings.Contains(j, "\nMAD2_EXE_IMAGE="+filepath.Join(dst, "Mad2Demo.exe")+"\n") || !strings.Contains(j, "saves-demo") {
		t.Errorf("demo start: %s\n%s", x, j)
	}
	env, _ = launchEnv(g.root, c)
	x, _ = os.ReadFile(filepath.Join(ov, "alchemy.xml"))
	if !strings.Contains(string(x), `startLevel = "title"`) || !strings.Contains(string(x), `isDemo = "false"`) || strings.Contains(strings.Join(env, "\n"), "saves-demo") {
		t.Error("the normal start still has demo settings")
	}
}

func waitInstall(t *testing.T, r *runner) string {
	t.Helper()
	for range 400 {
		r.mu.Lock()
		on, st := r.installing, r.status
		r.mu.Unlock()
		if !on {
			return st
		}
		time.Sleep(10 * time.Millisecond)
	}
	t.Fatal("the install never ended")
	return ""
}

func TestInstallEditedExe(t *testing.T) {
	g := makeFakeGame(t)
	put(t, filepath.Join(g.src, "Mad2.exe"), []byte("no-CD version"))
	dst := filepath.Join(t.TempDir(), "x")
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
		t.Fatal(err)
	}
	if b, _ := os.ReadFile(filepath.Join(dst, "Mad2Demo.exe")); !bytes.Equal(b, text("small exe", 20)) {
		t.Error("Mad2Demo.exe is wrong")
	}
}
