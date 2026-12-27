package main

import (
	"bytes"
	"encoding/json"
	"hash/crc32"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"mad2launcher/iga"
)

// addRelease makes a second fake copy with one more language (its own texts and voices) and the languages pack for it.
func addRelease(t *testing.T, g fakeGame, tag string) string {
	dir := t.TempDir()
	win, retail := filepath.Join(dir, filepath.FromSlash(streamDir)), filepath.Join(g.src, filepath.FromSlash(streamDir))
	files, err := sourceFiles(g.src)
	if err != nil {
		t.Fatal(err)
	}
	for rel := range files {
		l := strings.TrimSuffix(filepath.Base(rel), filepath.Ext(rel))
		if strings.HasSuffix(rel, ".bld") {
			putBld(t, filepath.Join(win, l+".bld"), map[string][]byte{"c:/x/level.bld": text("other build "+l, 10), "c:/x/ENGLISH.pak": text("words "+l, 9), "c:/x/" + tag + ".pak": text(tag+" words "+l, 90)})
			continue
		}
		f := map[string][]byte{l + "/pic.texs": text("other pic", 3), l + "/" + strings.ToLower(tag) + "/own.snds": text(tag+" voice "+l, 20)}
		if l == "title" || l == "map" || l == "Credits" || l == "penguins" {
			f["x/"+strings.ToLower(tag)+"/chatter.snds"] = text(tag+" chatter", 30)
		}
		putArc(t, filepath.Join(win, l+".arc"), f)
	}
	_ = retail
	return dir
}

func langPack(t *testing.T, g fakeGame, tag string, builtOn uint32) {
	crc := crc32.ChecksumIEEE
	p := PatchPack{Name: langPackName, Game: "retail", InstallOnly: true, BuiltOn: map[string]uint32{streamDir + "global.bld/level.bld": builtOn}}
	dir := filepath.Join(g.root, "patches", langPackName)
	for _, l := range []string{"title", "title_Demo", "global"} {
		src := text(tag+" words "+strings.TrimSuffix(l, "_Demo"), 90)
		dst := append(text("fitted "+l, 4), src...)
		put(t, filepath.Join(dir, l+".d"), makeDelta(src, dst))
		p.Files = append(p.Files, PatchFile{Archive: streamDir + l + ".bld", Entry: tag + ".pak", SrcCRC32: crc(src), DstCRC32: crc(dst), Delta: l + ".d"})
	}
	b, _ := json.Marshal(p)
	put(t, filepath.Join(dir, "patch.json"), b)
}

func TestInstallLanguages(t *testing.T) {
	g := makeFakeGame(t)
	dst := filepath.Join(t.TempDir(), "game")
	win := filepath.Join(dst, filepath.FromSlash(streamDir))
	langs := filepath.Join(g.root, "patches", langPackName)
	ru := filepath.Join(langs, "RUSSIAN"+langExt)

	if err := makeLangFile(g.root, g.src); err == nil {
		t.Fatal("a retail copy was accepted as a new language")
	}
	if err := makeLangFile(g.root, filepath.Join(addRelease(t, g, "RUSSIAN"), "Content", "Streams", "win")); err != nil { // the inner folder works too
		t.Fatal(err)
	}
	if err := installGame(g.root, g.src, dst, quiet, never); err == nil || !strings.Contains(err.Error(), "no patch.json") {
		t.Fatalf("install without the texts that fit: %v", err)
	}
	langPack(t, g, "RUSSIAN", 1)
	if err := installGame(g.root, g.src, dst, quiet, never); err == nil || !strings.Contains(err.Error(), "does not fit") {
		t.Fatalf("languages pack for other packs: %v", err)
	}
	two := crc32.ChecksumIEEE(append(text("two", 5), append(text("one", 5), text("level global", 3000)...)...))
	langPack(t, g, "RUSSIAN", two)
	whole, _ := os.ReadFile(ru)
	put(t, ru, whole[:len(whole)-40])
	if err := installGame(g.root, g.src, dst, quiet, never); err == nil || !strings.Contains(err.Error(), "not complete") {
		t.Fatalf("half a .lang file: %v", err)
	}
	put(t, ru, whole)
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
		t.Fatal(err)
	}
	in := readInstall(dst)
	if len(in.Languages) != 1 || in.Languages[0] != "RUSSIAN" {
		t.Fatalf("languages: %v", in.Languages)
	}
	words := func(level string) []byte {
		b, _ := readEntry(filepath.Join(win, level+".bld"), "RUSSIAN.pak")
		return b
	}
	for what, c := range map[string][2][]byte{
		"texts as they are":   {words("map"), text("RUSSIAN words map", 90)},
		"fitted texts":        {words("global"), append(text("fitted global", 4), text("RUSSIAN words global", 90)...)},
		"demo texts":          {words("title_Demo"), append(text("fitted title_Demo", 4), text("RUSSIAN words title", 90)...)},
		"level is retail's":   {mustEntry(t, filepath.Join(win, "map.bld")), text("level map", 3000)},
		"voice":               {arcFile(t, filepath.Join(win, "map.arc"), "map/russian/own.snds"), text("RUSSIAN voice map", 20)},
		"shared voice":        {arcFile(t, filepath.Join(win, "global.arc"), "x/russian/chatter.snds"), text("RUSSIAN chatter", 30)},
		"picture is retail's": {arcFile(t, filepath.Join(win, "map.arc"), "map/pic.texs"), text("pic map", 40)},
		"folded level's":      {arcFile(t, filepath.Join(win, "IslandFever.arc"), "Soccer/russian/own.snds"), text("RUSSIAN voice Soccer", 20)},
	} {
		if !bytes.Equal(c[0], c[1]) {
			t.Errorf("%s: got %d bytes, want %d", what, len(c[0]), len(c[1]))
		}
	}
	// every name must be inside the search range of its archive
	a, err := iga.Open(filepath.Join(win, "map.bld"))
	if err != nil {
		t.Fatal(err)
	}
	var hashes []uint32
	for _, e := range a.Entries {
		hashes = append(hashes, e.CRC)
	}
	if len(hashes) != 3 || a.Header.MemoryPoolIndex < iga.HashRange(hashes) {
		t.Errorf("map.bld: %d files, range %d", len(hashes), a.Header.MemoryPoolIndex)
	}
	a.Close()

	// a second run does nothing, without the .lang file the update restores the files
	s := func(n string) string { s, _, _ := fileStamp(filepath.Join(win, n)); return s }
	was := s("map.bld.pieces")
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil || s("map.bld.pieces") != was {
		t.Fatalf("second run: %v", err)
	}
	c := Config{GameDir: dst, Language: "ru"}
	if l := chosenLanguage(c, readInstall(dst)); l.code != "ru" {
		t.Errorf("language %q", l.code)
	}
	os.Remove(ru)
	if err := installGame(g.root, g.src, dst, quiet, never); err != nil {
		t.Fatal(err)
	}
	if words("map") != nil || len(readInstall(dst).Languages) != 0 {
		t.Error("the language is still there")
	}
	if l := chosenLanguage(c, readInstall(dst)); l.code != "" {
		t.Errorf("a language that is not there was chosen: %q", l.code)
	}

	os.RemoveAll(dst)
}

func TestGraphicsEnv(t *testing.T) {
	u := newTestUI(t, "#!/bin/sh\n")
	get := func(key string) string {
		env, err := launchEnv(u.root, u.cfg)
		if err != nil {
			t.Fatal(err)
		}
		for _, e := range env {
			if v, ok := strings.CutPrefix(e, key+"="); ok {
				return v
			}
		}
		return ""
	}
	u.cfg = defaultConfig()
	if get("MAD2_AA") != "msaa8" || get("MAD2_RENDER_SCALE") != "2.00" || get("MAD2_LOOK") != "1" || get("MAD2_ICONS") != "modern" || get("MAD2_SHADOW_RES") != "4096" || get("MAD2_NOVSYNC") != "1" || get("MAD2_FPS_LIMIT") != "" {
		t.Error("the defaults changed")
	}
	u.cfg.AA, u.cfg.Scale, u.cfg.Shaders, u.cfg.Icons, u.cfg.Quality = "", 100, false, "", 1
	if get("MAD2_AA")+get("MAD2_RENDER_SCALE")+get("MAD2_LOOK")+get("MAD2_ICONS") != "" {
		t.Error("graphics options do not switch off")
	}
	u.adjust(rAA, -1)
	u.adjust(rScale, 1)
	u.adjust(rShaders, 1)
	if get("MAD2_AA") != "msaa8" || get("MAD2_RENDER_SCALE") != "0.77" || get("MAD2_LOOK") != "" {
		t.Errorf("got %q %q %q", get("MAD2_AA"), get("MAD2_RENDER_SCALE"), get("MAD2_LOOK"))
	}
	u.adjust(rIcons, 1)
	if get("MAD2_ICONS") != "modern" {
		t.Errorf("icons %q", get("MAD2_ICONS"))
	}
	u.cfg.Quality = 2
	if get("MAD2_LOOK") != "1" {
		t.Error("shaders with quality High")
	}
}

func TestMods(t *testing.T) {
	u := newTestUI(t, "#!/bin/sh\n")
	t.Setenv("MAD2_MODS_DIR", "")
	put(t, filepath.Join(u.root, "mods", "a.lua"), []byte("-- id = \"no\nlocal mod = { id = \"first_mod\", name = \"First Mod\" }\n"))
	put(t, filepath.Join(u.root, "mods", "b.lua"), []byte("local x = { grid = \"q\" }\nlocal mod = { id='second' }"))
	if m := listMods(u.root); len(m) != 2 || m[0] != (luaMod{"first_mod", "First Mod", false}) || m[1] != (luaMod{"second", "second", false}) {
		t.Fatalf("%+v", m)
	}
	u.activate(rMods)
	if !u.showMods {
		t.Fatal("the page did not open")
	}
	u.onKey(scDown)
	u.onKey(scReturn)
	if on := enabledMods(modsDir(u.root)); len(on) != 1 || on[0] != "second" || !strings.HasPrefix(u.value(rMods), "1 of 2") {
		t.Fatalf("%v %q", on, u.value(rMods))
	}
	u.onClick(200, rowY0+rowH+3) // the same one with the mouse: off again
	if on := enabledMods(modsDir(u.root)); len(on) != 0 {
		t.Fatal(on)
	}
	u.onKey(scEscape)
	if u.showMods || u.quit {
		t.Error("Esc closes the page, not the launcher")
	}
}

func TestFitResolution(t *testing.T) {
	for in, want := range map[[2]int]string{{2560, 1080}: "2560x1080", {1920, 1200}: "1920x1200", {1280, 800}: "1280x800", {2256, 1504}: "1920x1200", {800, 500}: "640x480"} {
		if got := (Config{Res: fitResolution(in[0], in[1])}).resString(); got != want {
			t.Errorf("%v: %s", in, got)
		}
	}
}

// TestStepResolution: the row goes through every resolution once, by size, and the places of older settings files stay what they were.
func TestStepResolution(t *testing.T) {
	last, seen := 0, map[int]bool{}
	for i := 0; i < len(resolutions); i++ {
		next := stepResolution(last, 1)
		if seen[last] || stepResolution(next, -1) != last {
			t.Fatalf("%v comes twice or back does not undo forward", resolutions[last])
		}
		if a, b := resolutions[last], resolutions[next]; i < len(resolutions)-1 && (b[0] < a[0] || b[0] == a[0] && b[1] <= a[1]) {
			t.Errorf("%v after %v", b, a)
		}
		seen[last], last = true, next
	}
	if resolutions[7] != [2]int{1920, 1080} || resolutions[11] != [2]int{2560, 1440} {
		t.Error("the place of an old resolution changed")
	}
}

// TestExtraLanguageRow: the player points the row at a Russian copy; a wrong folder changes nothing.
func TestExtraLanguageRow(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	g := makeFakeGame(t)
	u := &ui{root: g.root, run: &runner{}}
	add := func(dir string) string {
		u.pick(folderPick{rExtra, dir})
		for i := 0; i < 200; i++ {
			time.Sleep(10 * time.Millisecond)
			u.run.mu.Lock()
			busy, st := u.run.adding, u.run.status
			u.run.mu.Unlock()
			if !busy {
				return st
			}
		}
		t.Fatal("never finished")
		return ""
	}
	if st := add(g.src); !strings.HasPrefix(st, "Not added: ") || u.value(rExtra) != "(3 needed)" {
		t.Errorf("international copy: %q, row %q", st, u.value(rExtra))
	}
	if st := add(addRelease(t, g, "RUSSIAN")); !strings.HasPrefix(st, "Russian added") || u.value(rExtra) != "needs Czech, Polish" {
		t.Errorf("Russian copy: %q, row %q", st, u.value(rExtra))
	}
	if err := needLanguages(g.root); err == nil || !strings.Contains(err.Error(), "Czech, Polish are missing") {
		t.Errorf("install with one of three: %v", err)
	}
	other := makeFakeGame(t) // ready-made .lang files from somewhere else
	ready := filepath.Join(other.root, "patches", langPackName)
	for _, tag := range []string{"CZECH", "POLISH"} {
		if err := makeLangFile(other.root, addRelease(t, other, tag)); err != nil {
			t.Fatal(err)
		}
	}
	if st := add(ready); !strings.Contains(st, "press Install") || u.value(rExtra) != "All added" || needLanguages(g.root) != nil {
		t.Errorf("ready-made files: %q, row %q, %v", st, u.value(rExtra), needLanguages(g.root))
	}
	put(t, filepath.Join(ready, "CZECH"+langExt), []byte("half a file"))
	if st := add(ready); !strings.HasPrefix(st, "Not added: ") || needLanguages(g.root) != nil {
		t.Errorf("a broken file: %q", st)
	}
}
