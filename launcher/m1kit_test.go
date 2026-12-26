package main

import (
	"os"
	"path/filepath"
	"testing"
)

// With MAD1_GAME (first game): the kits of the levels in MAD1_KITS (names, one after the other) into MAD2_STORY_OUT/<level>.
func TestKit(t *testing.T) {
	dir, out := os.Getenv("MAD1_GAME"), os.Getenv("MAD2_STORY_OUT")
	if dir == "" || os.Getenv("MAD1_KITS") == "" {
		t.Skip("no game given")
	}
	if out == "" {
		out = t.TempDir()
	}
	for _, l := range filepath.SplitList(os.Getenv("MAD1_KITS")) {
		stream := mad1File(mad1Levels(dir), l+".stream")
		raw, err := os.ReadFile(stream)
		if err != nil {
			t.Fatal(err)
		}
		os.MkdirAll(filepath.Join(out, l), 0o755)
		notes, err := writeKit(raw, stream, filepath.Join(out, l))
		if err != nil {
			t.Fatal(l, err)
		}
		t.Logf("%s:\n%s", l, notes)
	}
}
