package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"

	"mad2launcher/etc2"
)

// Files that are not the game's make no icon file, and the game then gets no path to one; a finished file is used and left alone.
func TestIconFile(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	t.Setenv("MAD2_ICONS_FILE", "")
	u := newTestUI(t, "#!/bin/sh\n")
	u.cfg.Variant, u.cfg.GameDir = 1, t.TempDir()
	env := func() string {
		e, err := launchEnv(u.root, u.cfg)
		if err != nil {
			t.Fatal(err)
		}
		return strings.Join(e, "\n")
	}
	quiet := func(string) {}
	if err := prepareIcons(u.root, u.cfg, quiet); err == nil {
		t.Fatal("made from nothing")
	}
	for _, f := range []string{"global.bld", "RitesOfPassage.bld"} {
		p := filepath.Join(u.cfg.GameDir, filepath.FromSlash(streamDir+f))
		os.MkdirAll(filepath.Dir(p), 0o755)
		os.WriteFile(p, make([]byte, 5000), 0o644)
	}
	if err := prepareIcons(u.root, u.cfg, quiet); err == nil || exists(iconsPath()) {
		t.Fatal("made from broken files")
	}
	if strings.Contains(env(), "MAD2_ICONS_FILE="+iconsPath()) {
		t.Fatal("path to a missing file")
	}
	os.MkdirAll(stateDir(), 0o755)
	os.WriteFile(iconsPath(), []byte("M2IC"), 0o644)
	if err := prepareIcons(u.root, u.cfg, quiet); err != nil || !strings.Contains(env(), "MAD2_ICONS_FILE="+iconsPath()) {
		t.Fatal("finished file not used", err)
	}
	// a first game without the pictures changes nothing, and its file is used only while a first game is set
	u.cfg.FirstGame = t.TempDir()
	if err := prepareIcons(u.root, u.cfg, quiet); err != nil || exists(iconsFirstPath(u.root)) || !strings.Contains(env(), "MAD2_ICONS_FILE="+iconsPath()) {
		t.Fatal("broken first game", err)
	}
	os.WriteFile(iconsFirstPath(u.root), []byte("M2IC"), 0o644)
	if err := prepareIcons(u.root, u.cfg, quiet); err != nil || !strings.Contains(env(), "MAD2_ICONS_FILE="+iconsFirstPath(u.root)) {
		t.Fatal("file with the first game not used", err)
	}
	if u.cfg.FirstGame = ""; !strings.Contains(env(), "MAD2_ICONS_FILE="+iconsPath()) {
		t.Fatal("first game's file without a first game")
	}
}

// With a copy of the game (MAD2_TEST_ICONS=GAME_DIR, MAD2_TEST_ICONS_OUT=file to write).
func TestIconsReal(t *testing.T) {
	d := os.Getenv("MAD2_TEST_ICONS")
	if d == "" {
		t.Skip("no game")
	}
	s := filepath.Join(d, filepath.FromSlash(streamDir))
	var first *[4]map[byte]*rgba
	if f := os.Getenv("MAD2_TEST_ICONS_FIRST"); f != "" {
		var err error
		if first, err = firstFaces(f, os.Getenv("MAD2_TEST_ICONS_NINTENDO")); err != nil {
			t.Fatal(err)
		}
	}
	b, err := makeIcons("../icons/kenney", first, filepath.Join(s, "global.bld"), filepath.Join(s, "RitesOfPassage.bld"))
	if err != nil {
		t.Fatal(err)
	}
	if f := os.Getenv("MAD2_TEST_ICONS_OUT"); f != "" {
		os.WriteFile(f, b, 0o644)
	}
}

// Packing and unpacking keeps a plain picture, scaling keeps an even color, and a hole gets the dark back.
func TestIconPictures(t *testing.T) {
	m := &rgba{32, 32, make([]uint8, 4*32*32)}
	for i := range 32 * 32 {
		x, y := i%32, i/32
		if x >= 4 && x < 28 && y >= 4 && y < 28 && !(x >= 10 && x < 22 && y >= 10 && y < 22) {
			copy(m.p[4*i:], []uint8{248, 0, 0, 255})
		}
	}
	b := m.backed(3)
	if b.w != 30 || b.h != 30 || b.p[4*(15*30+15)+3] != 255 || b.p[4*(15*30+15)] != 30 || b.p[4*(5*30+5)] != 248 || b.p[3] != 0 {
		t.Fatal("back", b.w, b.h)
	}
	s := m.resize(64, 64).resize(16, 16)
	if s.p[4*(3*16+8)] < 240 || s.p[4*(3*16+8)+3] < 200 || s.p[3] > 20 {
		t.Fatal("size", s.p[4*(3*16+8):][:4])
	}
	u := undxt(m.dxt5(), 32, 32)
	for i := range 32 * 32 {
		if u.p[4*i+3] != m.p[4*i+3] || m.p[4*i+3] > 0 && (u.p[4*i] < 240 || u.p[4*i+1] > 8) {
			t.Fatal("pack", i, u.p[4*i:][:4], m.p[4*i:][:4])
		}
	}
	eb := m.etc2RGBA8()
	if len(eb) != 32*32 {
		t.Fatalf("ETC2 icon picture size %d", len(eb))
	}
	for by := 0; by < 8; by++ {
		for bx := 0; bx < 8; bx++ {
			p := etc2.DecodeRGBA8(eb[(by*8+bx)*16:])
			for i := range p {
				x, y := bx*4+i/4, by*4+i%4
				src := m.p[4*(y*32+x):][:4]
				if p[i][3] != src[3] || src[3] > 200 && (int(p[i][0])-int(src[0]) > 12 || int(src[0])-int(p[i][0]) > 12 || p[i][3] < 200) {
					t.Fatalf("ETC2 icon pixel %d,%d = %v want %v", x, y, p[i], src)
				}
			}
		}
	}
}
