//go:build !windows

package main

import (
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"testing"
	"time"
)

// The way a player does it: Install to, Install, stop, continue, then both launch buttons.
func TestInstallButtons(t *testing.T) {
	g := makeFakeGame(t)
	put(t, filepath.Join(g.root, variantRun[1]), []byte("#!/bin/sh\necho dir=$MAD2_GAME_DIR save=$MAD2_SAVE_DIR\nsleep 30\n"))
	os.Chmod(filepath.Join(g.root, variantRun[1]), 0o755)
	put(t, recompPath(g.root, runtime.GOOS == "windows"), []byte("program")) // made already
	u := &ui{cfg: defaultConfig(), root: g.root, run: &runner{}, folder: make(chan folderPick, 1), done: make(chan string, 1)}
	u.folder <- folderPick{rDir, g.src}
	u.answers()
	u.folder <- folderPick{rDest, ""} // dialog closed without a choice
	u.answers()
	if u.cfg.InstallDir != "" || u.value(rInstall) != "[Choose folder]" {
		t.Fatalf("after a cancelled dialog: %q %q", u.cfg.InstallDir, u.value(rInstall))
	}
	full := t.TempDir()
	put(t, filepath.Join(full, "holiday.jpg"), []byte("x"))
	u.folder <- folderPick{rDest, full}
	u.answers()
	dst := u.cfg.InstallDir
	if filepath.Dir(dst) != full || u.value(rInstall) != "[Install]" {
		t.Fatalf("install goes to %q, button %q", dst, u.value(rInstall))
	}

	u.activate(rDemo)
	if _, _, st := u.run.snapshot(); !strings.Contains(st, "Install") {
		t.Errorf("demo without an install: %q", st)
	}
	u.activate(rInstall)
	if st := waitInstall(t, u.run); !strings.Contains(st, "Czech, Polish, Russian are missing") {
		t.Errorf("install without the languages: %q", st)
	}
	ask := needLanguages
	needLanguages = func(string) error { return nil }
	defer func() { needLanguages = ask }()
	hold := filepath.Join(g.src, filepath.FromSlash(streamDir), "map.arc") // the installer waits here until the test has looked around
	data, _ := os.ReadFile(hold)
	os.Remove(hold)
	if err := syscall.Mkfifo(hold, 0o644); err != nil {
		t.Skip(err)
	}
	u.activate(rInstall)
	for _, row := range []int{rPlay, rDir, rDest} {
		u.run.setStatus("")
		u.activate(row)
		if _, _, st := u.run.snapshot(); !strings.Contains(st, "install is still running") {
			t.Errorf("row %d during an install: %q", row, st)
		}
	}
	u.activate(rInstall) // stop
	w, err := os.OpenFile(hold, os.O_WRONLY, 0)
	if err != nil {
		t.Fatal(err)
	}
	w.Close()
	waitInstall(t, u.run)
	os.Remove(hold)
	put(t, hold, data)
	u.answers()
	if u.cfg.GameDir != g.src {
		t.Fatal("a stopped install must not become the game folder")
	}

	u.activate(rInstall)
	if st := waitInstall(t, u.run); !strings.HasPrefix(st, "Installed") {
		t.Fatalf("status %q", st)
	}
	u.answers()
	if u.cfg.GameDir != dst || loadConfig().GameDir != dst || loadConfig().InstallDir != dst {
		t.Fatalf("game folder %q, saved %+v", u.cfg.GameDir, loadConfig())
	}
	u.instAt = time.Time{}
	put(t, staleFile(u.root), nil) // a newer AppImage came
	if v := u.value(rInstall); v != "Out of date [Update]" {
		t.Errorf("after a newer AppImage: %q", v)
	}
	os.Remove(staleFile(u.root))
	if u.value(rInstall) != "Installed [Update]" || u.value(rPatch) != "Built in" {
		t.Errorf("rows: %q %q", u.value(rInstall), u.value(rPatch))
	}
	if in := readInstall(dst); in == nil {
		t.Error("no install")
	} else if old, err := installOutdated(u.root, in); old || err != nil {
		t.Errorf("a new install is out of date: %v %v", old, err)
	} else {
		for rel, f := range in.Files { // one file made from an older patch
			in.Files[rel] = installedFile{f.Size, "older"}
			break
		}
		if err := in.write(dst); err != nil {
			t.Fatal(err)
		}
		for i := 0; i < 100 && u.value(rInstall) != "Out of date [Update]"; i++ {
			u.instAt = time.Time{}
			time.Sleep(20 * time.Millisecond)
		}
		if v := u.value(rInstall); v != "Out of date [Update]" {
			t.Errorf("an old install shows %q", v)
		}
	}
	for row, save := range map[int]string{rPlay: "save=\n", rDemo: "save=" + filepath.Join(dst, "saves-demo")} {
		u.activate(row)
		waitFor(t, u.run, true)
		time.Sleep(100 * time.Millisecond)
		if b, _ := os.ReadFile(filepath.Join(stateDir(), "last-run.log")); !strings.Contains(string(b), "dir="+dst) || !strings.Contains(string(b), save) {
			t.Errorf("row %d started with %q", row, b)
		}
		u.activate(rPlay) // stop
		waitFor(t, u.run, false)
		for range 100 {
			u.run.mu.Lock()
			busy := u.run.busy
			u.run.mu.Unlock()
			if !busy {
				break
			}
			time.Sleep(10 * time.Millisecond)
		}
	}
	u.activate(rInstall) // update with nothing to do
	if st := waitInstall(t, u.run); !strings.HasPrefix(st, "Installed") {
		t.Errorf("update: %q", st)
	}
}
