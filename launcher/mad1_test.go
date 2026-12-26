package main

import (
	"encoding/binary"
	"math"
	"os"
	"testing"
)

// With MAD1_DIR (a copy of the first game) and MAD1_REF (the prototype's file, tools/mad1/moves/mkclips.py): both must agree.
func TestMad1Moves(t *testing.T) {
	if os.Getenv("MAD1_DIR") == "" {
		t.Skip("MAD1_DIR not set")
	}
	l := mad1Levels(os.Getenv("MAD1_DIR"))
	b, err := mad1Moves(l)
	if err != nil {
		t.Fatal(err)
	}
	ref, err := os.ReadFile(os.Getenv("MAD1_REF"))
	if err != nil {
		t.Skip("no reference, made", len(b), "bytes")
	}
	if len(ref) != len(b) {
		t.Fatalf("%d bytes, want %d", len(b), len(ref))
	}
	worst := 0.
	for i := 0; i < len(b); i += 4 {
		x, y := binary.LittleEndian.Uint32(b[i:]), binary.LittleEndian.Uint32(ref[i:])
		if x == y {
			continue
		}
		d := math.Abs(float64(math.Float32frombits(x)) - float64(math.Float32frombits(y)))
		if !(d < 3e-3) {
			t.Fatalf("offset %#x: %v, want %v", i, math.Float32frombits(x), math.Float32frombits(y))
		}
		worst = max(worst, d)
	}
	t.Logf("%s: %d bytes, largest difference %.2g", l, len(b), worst)
}

// Damaged files give an error, never a crash.
func TestMad1Damaged(t *testing.T) {
	for _, b := range [][]byte{nil, make([]byte, 100), make([]byte, 4000)} {
		if len(b) > 300 {
			b[200], b[224], b[150] = 0xe, 200, 0x1b
			b[160], b[161] = 2, 0x1c
		}
		if _, err := mad1Skeleton(b); err == nil {
			t.Error("skeleton accepted")
		}
		if _, _, err := mad1Tracks(b, 54); err == nil {
			t.Error("animation accepted")
		}
	}
	if mad1Levels(t.TempDir()) != "" {
		t.Error("found a game in an empty folder")
	}
}

// The folder of the first game: a wrong one is refused and changes nothing, a right one gives the clip file and the setting for the game.
func TestMad1Folder(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	t.Setenv("AppData", os.Getenv("XDG_CONFIG_HOME"))
	t.Setenv("MAD2_M1CLIPS", "")
	u := &ui{cfg: defaultConfig(), root: t.TempDir(), run: &runner{}}
	u.pick(folderPick{rFirst, t.TempDir()})
	if u.cfg.FirstGame != "" || exists(mad1Path()) {
		t.Fatal("a folder without the game was accepted")
	}
	if os.Getenv("MAD1_DIR") == "" {
		t.Skip("MAD1_DIR not set")
	}
	u.pick(folderPick{rFirst, os.Getenv("MAD1_DIR")})
	if u.cfg.FirstGame == "" || loadConfig().FirstGame != u.cfg.FirstGame || !exists(mad1Path()) {
		t.Fatalf("not taken: %+v", u.cfg.FirstGame)
	}
}
