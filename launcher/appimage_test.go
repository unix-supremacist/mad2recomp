//go:build !windows

package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func makePayload(t *testing.T, files map[string]string) string {
	t.Helper()
	d, list := t.TempDir(), ""
	for n, c := range files {
		put(t, filepath.Join(d, n), []byte(c))
		m := "644"
		if strings.HasSuffix(n, ".sh") {
			m = "755"
		}
		list += fmt.Sprintf("%s %s %s\n", sumFile(filepath.Join(d, n)), m, n)
	}
	put(t, filepath.Join(d, payloadList), []byte(list))
	return d
}

func TestSyncPayload(t *testing.T) {
	root := filepath.Join(t.TempDir(), "mad2recomp")
	read := func(n string) string { b, _ := os.ReadFile(filepath.Join(root, n)); return string(b) }
	sync := func(p string, want int) {
		t.Helper()
		if n, err := syncPayload(p, root); err != nil || n != want {
			t.Fatalf("changed %d (wanted %d), %v", n, want, err)
		}
	}
	one := map[string]string{"run.sh": "a", "source/x.c": "1", "source/sub/gone.c": "2", "mods/a.lua": "old", "mods/b.lua": "old", "mods/c.lua": "old"}
	p1 := makePayload(t, one)
	sync(p1, 6)
	sync(p1, 0)
	if st, _ := os.Stat(filepath.Join(root, "run.sh")); st.Mode().Perm() != 0o755 {
		t.Error("run.sh cannot be run")
	}
	// the player's things
	put(t, filepath.Join(root, "mods/a.lua"), []byte("mine"))
	put(t, filepath.Join(root, "mods/own.lua"), []byte("own"))
	put(t, filepath.Join(root, "mods/data/enabled_mods.txt"), []byte("a"))
	put(t, filepath.Join(root, "patches/languages/CZECH.lang"), []byte("voices"))
	put(t, recompPath(root, pcLinux), []byte("program"))
	old := time.Now().Add(-time.Hour)
	os.Chtimes(filepath.Join(root, "source/x.c"), old, old)
	if exists(staleFile(root)) {
		t.Error("stale without a new version")
	}
	delete(one, "source/sub/gone.c")
	delete(one, "mods/c.lua")
	one["source/x.c"], one["mods/a.lua"], one["mods/b.lua"] = "3", "new", "new" // (x.c has the same length)
	sync(makePayload(t, one), 4)
	if read("mods/a.lua") != "mine" || read("mods/own.lua") != "own" || read("mods/data/enabled_mods.txt") != "a" || read("patches/languages/CZECH.lang") != "voices" || read("bin/mad2-retail") != "program" {
		t.Error("something of the player's was changed")
	}
	if read("mods/b.lua") != "new" || read("source/x.c") != "3" || exists(filepath.Join(root, "source/sub")) || exists(filepath.Join(root, "mods/c.lua")) {
		t.Error("not up to date")
	}
	if st, _ := os.Stat(filepath.Join(root, "source/x.c")); time.Since(st.ModTime()) > time.Minute {
		t.Error("a changed source file must be newer than what was compiled from the old one")
	}
	if !exists(staleFile(root)) {
		t.Error("the old game program is not marked")
	}
	// a file that was lost or damaged comes back
	os.Remove(filepath.Join(root, "run.sh"))
	sync(makePayload(t, one), 1)
	p := makePayload(t, one)
	put(t, filepath.Join(p, "source/x.c"), []byte("broken download"))
	if _, err := syncPayload(p, root); err == nil || read("source/x.c") != "3" {
		t.Errorf("damaged AppImage: %v", err)
	}
	for _, bad := range []string{"../x", "/etc/x"} {
		p := t.TempDir()
		put(t, filepath.Join(p, payloadList), []byte(strings.Repeat("0", 64)+" 644 "+bad+"\n"))
		if _, err := syncPayload(p, root); err == nil {
			t.Error(bad, "accepted")
		}
	}
}

func TestLibs32(t *testing.T) {
	have := libs32("2 libs found in cache `/etc/ld.so.cache'\n\tlibX11.so.6 (libc6,x86-64) => /usr/lib/libX11.so.6\n\tlibX11.so.6 (libc6) => /usr/lib32/libX11.so.6\n" +
		"\tlibXext.so.6 (libc6,x86-64) => /usr/lib/libXext.so.6\n\tlibvulkan.so.1 (libc6) => /usr/lib32/libvulkan.so.1\n\tlibasound.so.2 (libc6) => /usr/lib32/libasound.so.2\n")
	if m := missing32(have); len(m) != 1 || m[0] != "libXext.so.6" {
		t.Error(m)
	}
	if !strings.Contains(packageHelp("NAME=x\nID=cachyos\nID_LIKE=arch\n"), "pacman") || !strings.Contains(packageHelp("ID=linuxmint\nID_LIKE=\"ubuntu debian\"\n"), "apt install") || packageHelp("ID=other\n") != "" {
		t.Error("wrong command")
	}
}

// TestLanguageBundle: the voices as one zip, in a folder the player chooses, or as an unpacked main folder.
func TestLanguageBundle(t *testing.T) {
	from := makeFakeGame(t)
	files := map[string]string{}
	for _, tag := range []string{"CZECH", "POLISH", "RUSSIAN"} {
		if err := makeLangFile(from.root, addRelease(t, from, tag)); err != nil {
			t.Fatal(err)
		}
		n := "patches/languages/" + tag + langExt
		b, _ := os.ReadFile(filepath.Join(from.root, n))
		files[n] = string(b)
	}
	d := t.TempDir()
	makeBundle(t, filepath.Join(d, langBundle), files)
	for _, dir := range []string{d, filepath.Join(d, langBundle), from.root} {
		root := t.TempDir()
		if _, err := addLanguages(root, dir); err != nil || len(missingLanguages(root)) > 0 {
			t.Errorf("%s: %v, missing %v", dir, err, missingLanguages(root))
		}
		if l, _ := filepath.Glob(filepath.Join(root, "patches", ".new*")); len(l) > 0 {
			t.Error("left behind:", l)
		}
	}
	for name, content := range map[string]string{"patches/new-cheats/patch.json": "x", "patches/languages/CZECH.lang": "half a file"} {
		root, d := t.TempDir(), t.TempDir()
		makeBundle(t, filepath.Join(d, langBundle), map[string]string{name: content})
		if _, err := addLanguages(root, d); err == nil || exists(filepath.Join(root, filepath.FromSlash(name))) {
			t.Error(name, "accepted")
		}
	}
}
