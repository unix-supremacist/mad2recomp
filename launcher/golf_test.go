package main

import (
	"fmt"
	"math"
	"os"
	"path/filepath"
	"testing"
	"time"
)

// With MAD1_GAME (first game) and MAD2_GOLF_DONOR (golf_foosaBall.bld): converts all holes into MAD2_GOLF_OUT.
func TestGolfConvert(t *testing.T) {
	dir, donor, out := os.Getenv("MAD1_GAME"), os.Getenv("MAD2_GOLF_DONOR"), os.Getenv("MAD2_GOLF_OUT")
	if dir == "" || donor == "" {
		t.Skip("no games given")
	}
	if out == "" {
		out = filepath.Join(t.TempDir(), "golf")
	}
	t0 := time.Now()
	if err := makeGolf(mad1File(mad1Levels(dir), "golf.stream"), donor, out, func(s string) { t.Log(s) }); err != nil {
		t.Fatal(err)
	}
	t.Log(time.Since(t0))
	for _, h := range golfHoles {
		if !exists(filepath.Join(out, h.level+".bld")) || !exists(filepath.Join(out, h.level+".golf")) {
			t.Errorf("%s missing", h.level)
		}
	}
}

// Every triangle must be reachable in the search tree exactly once.
func TestMoppTree(t *testing.T) {
	var v []vec3
	var tri [][3]int
	for i := range 700 {
		x, z := float64(i%27)*3, float64(i/27)*2.5
		n := len(v)
		v = append(v, vec3{x, math.Sin(float64(i)), z}, vec3{x + 3, 0, z}, vec3{x, 1, z + 2.5})
		tri = append(tri, [3]int{n, n + 1, n + 2})
	}
	code, _, _ := moppTree(v, tri)
	seen := map[int]int{}
	var walk func(pc int)
	walk = func(pc int) {
		for {
			switch c := int(code[pc]); {
			case c >= 0x26 && c <= 0x28:
				pc += 3
			case c >= 0x10 && c <= 0x12:
				walk(pc + 4 + int(code[pc+3]))
				pc += 4
			case c >= 0x23 && c <= 0x25:
				walk(pc + 7 + int(code[pc+5])<<8 + int(code[pc+6]))
				pc += 7
			case c >= 0x30 && c <= 0x4f:
				seen[c-0x30]++
				return
			case c == 0x51:
				seen[int(code[pc+1])<<8+int(code[pc+2])]++
				return
			default:
				t.Fatalf("code %02x at %d", c, pc)
			}
		}
	}
	walk(0)
	for i := range tri {
		if seen[i] != 1 {
			t.Fatalf("triangle %d found %d times", i, seen[i])
		}
	}
}

func TestGolfBadFiles(t *testing.T) {
	p := filepath.Join(t.TempDir(), "golf.stream")
	os.WriteFile(p, make([]byte, 5000), 0o644)
	if _, err := readGolfSource(p); err == nil {
		t.Fatal("an empty stream was taken")
	}
	if _, _, err := convertGolf(&golfSource{}, make([]byte, 5000), 0); err == nil {
		t.Fatal("an empty level was taken")
	}
}

// The minigames are there with the first game's folder and go away with it; broken files leave the game playable.
func TestGolfSwitch(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	t.Setenv("MAD2_MAD1GOLF", "")
	u := newTestUI(t, "#!/bin/sh\n")
	if u.cfg.miniOn() {
		t.Fatal("on without a first game")
	}
	first := t.TempDir()
	for _, f := range []string{"beach.stream", "lemurs.stream", "golf.stream"} {
		os.WriteFile(filepath.Join(first, f), make([]byte, 5000), 0o644)
	}
	u.cfg.FirstGame, u.cfg.Variant, u.cfg.GameDir = first, 1, t.TempDir()
	if u.cfg.Variant = 1; !u.cfg.miniOn() {
		t.Fatal("not on by itself")
	}
	donor := filepath.Join(u.cfg.GameDir, filepath.FromSlash(golfBase))
	os.MkdirAll(filepath.Dir(donor), 0o755)
	os.WriteFile(donor, []byte("nothing"), 0o644)
	if err := prepareGolf(u.root, u.cfg, func(string) {}); err == nil || exists(filepath.Join(golfDir(), golfStamp)) {
		t.Fatal("broken files were taken")
	}
	if err := prepareShuffle(u.root, u.cfg, func(string) {}); err == nil || exists(filepath.Join(shuffleDir(), golfStamp)) {
		t.Fatal("a missing shuffleboard was taken")
	}
	os.MkdirAll(shuffleDir(), 0o755)
	os.MkdirAll(golfDir(), 0o755)
	u.cfg.FirstGame = ""
	if err := prepareGolf(u.root, u.cfg, func(string) {}); err != nil || exists(golfDir()) {
		t.Fatal("still there after switching it off", err)
	}
	if err := prepareShuffle(u.root, u.cfg, func(string) {}); err != nil || exists(shuffleDir()) {
		t.Fatal("still there after switching it off", err)
	}
}

// The first name is string 8 (the bonus hole of the lobby's list), the other eight are 23 to 30; the ones around them keep their number, and nothing behind the block moves.
func TestGolfNames(t *testing.T) {
	text := []byte{}
	for k := range 36 {
		for _, c := range fmt.Sprintf("text %d ....", k) {
			text = append(text, byte(c), 0)
		}
		text = append(text, 0, 0)
	}
	pak := append(make([]byte, 0xa0), text...)
	pu32(pak, 0x20, 0x40)
	pu32(pak, 0x40+0x1c, 0x40)
	pu32(pak, 0x80+0x18, len(text)|1<<31)
	out := golfNames(append(pak, "tail"...))
	if len(out) != len(pak)+4 || string(out[len(pak):]) != "tail" {
		t.Fatal("size changed")
	}
	var s []string
	b := ""
	for i := 0xa0; i < len(pak); i += 2 {
		if out[i] == 0 {
			s, b = append(s, b), ""
		} else {
			b += string(rune(out[i]))
		}
	}
	if s[7] != "text 7 ...." || s[8] != "Zoo" || s[9] != "text 9 ...." || s[22] != "text 22 ...." || s[23] != "Beacon" || s[27] != "Cargo Ship" || s[30] != "Tsingy" || s[31] != "text 31 ...." || s[35] != "text 35 ...." {
		t.Fatal(s)
	}
}
