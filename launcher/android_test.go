package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestPhoneSettings(t *testing.T) {
	golf := filepath.Join(t.TempDir(), "first-game-golf")
	text, push := phoneSettings([]string{"PATH=/bin", "MAD2_WINDOW_SIZE=3840x2160", "MAD2_LANGUAGE=de", "MAD2_MAD1GOLF=" + golf, "MAD2_FPS_LIMIT=165", "MAD2_SAVE_DIR=/x"})
	if want := "MAD2_LANGUAGE=de\nMAD2_MAD1GOLF=extra/first-game-golf\n"; !strings.HasSuffix(text, "\n"+want) || strings.Contains(text, "/x") {
		t.Errorf("settings: %q", text)
	}
	if len(push) != 1 || push[0] != [2]string{golf, "extra/first-game-golf"} {
		t.Errorf("push: %v", push)
	}
}

func TestNewest(t *testing.T) {
	d := t.TempDir()
	for _, n := range []string{"9.0.0", "36.1.0", "36.0.0", "35.0.1"} {
		if err := writeIfChanged(filepath.Join(d, n, "aapt2"), []byte("x")); err != nil {
			t.Fatal(err)
		}
	}
	if got := filepath.Base(newest(filepath.Join(d, "*"))); got != "36.1.0" {
		t.Error(got)
	}
}

func TestListFiles(t *testing.T) {
	d := t.TempDir()
	for _, n := range []string{"real.arc", "game/top.exe", "game/Content/a.bld"} {
		if err := writeIfChanged(filepath.Join(d, filepath.FromSlash(n)), []byte("x")); err != nil {
			t.Fatal(err)
		}
	}
	link := filepath.Join(d, "game", "Content", "b.arc")
	if err := os.Symlink(filepath.Join(d, "real.arc"), link); err != nil {
		t.Skip(err)
	}
	got := map[string][]string{}
	if err := listFiles(filepath.Join(d, "game"), "game", got); err != nil {
		t.Fatal(err)
	}
	if len(got["game"]) != 1 || len(got["game/Content"]) != 2 || got["game/Content"][1] != link {
		t.Error(got)
	}
}
