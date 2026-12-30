package main

import (
	"bytes"
	"hash/crc32"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"mad2launcher/etc2"
	"mad2launcher/iga"
)

func makeTestIGA(t *testing.T, path string, entries map[string][]byte) {
	t.Helper()
	var list []iga.RepackEntry
	for name, data := range entries {
		list = append(list, iga.RepackEntry{Name: name, CRC: crc32.ChecksumIEEE([]byte(strings.ToLower(name))), Data: data})
	}
	if err := iga.Repack(path, list, iga.RepackOptions{Version: 2, MemoryPoolIndex: 1}); err != nil {
		t.Fatal(err)
	}
}

func readIGAFile(t *testing.T, path, name string) []byte {
	t.Helper()
	a, err := iga.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer a.Close()
	for i := range a.Entries {
		if a.Entries[i].Name == name {
			var b bytes.Buffer
			if err := a.ExtractFile(i, &b); err != nil {
				t.Fatal(err)
			}
			return b.Bytes()
		}
	}
	t.Fatalf("%s: no entry %s", path, name)
	return nil
}

func TestETC2FirstGameDir(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	srcBase := filepath.Join(t.TempDir(), "first-game-shuffle")
	if err := os.MkdirAll(srcBase, 0o755); err != nil {
		t.Fatal(err)
	}
	dxt5 := make([]byte, 16)
	dxt5[0], dxt5[1] = 255, 0
	dxt5[8], dxt5[9], dxt5[10], dxt5[11] = 0x00, 0xf8, 0x1f, 0x00
	for i := 12; i < 16; i++ {
		dxt5[i] = 0xaa
	}
	level := tinyIGZ(etc2KeyDXT5, 4, 4, 1, dxt5)
	// Keep a second text entry and companion files to check that they survive unchanged.
	makeTestIGA(t, filepath.Join(srcBase, "Waterhole.bld"), map[string][]byte{
		"level.bld":   level,
		"ENGLISH.pak": tinyIGZ(0x12345678, 4, 4, 1, make([]byte, 8)),
	})
	companion := []byte("companion data\n")
	if err := os.WriteFile(filepath.Join(srcBase, "Waterhole.area"), companion, 0o644); err != nil {
		t.Fatal(err)
	}

	conv, err := prepareETC2FirstGameDir(srcBase, 1, nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	if filepath.Base(conv) != "first-game-shuffle" {
		t.Fatalf("converted dir base = %s", filepath.Base(conv))
	}
	if got, err := os.ReadFile(filepath.Join(conv, "Waterhole.area")); err != nil || !bytes.Equal(got, companion) {
		t.Fatalf("companion changed: %v %q", err, got)
	}
	cv := readIGAFile(t, filepath.Join(conv, "Waterhole.bld"), "level.bld")
	if len(cv) != len(level) {
		t.Fatalf("level size %d -> %d", len(level), len(cv))
	}
	orig := readLevel(level)
	now := readLevel(cv)
	hi := now.word(now.find("igImage2")[0]+0x24) & 0xffff
	off := now.base[hi]
	dec := etc2BlockForTest(cv[off : off+16])
	for i := range dec {
		if dec[i][3] != 255 || abs(int(dec[i][0])-170) > 24 || dec[i][1] > 24 || abs(int(dec[i][2])-85) > 24 {
			t.Fatalf("converted pixel %d = %v", i, dec[i])
		}
	}
	_ = orig
	if got := readIGAFile(t, filepath.Join(conv, "Waterhole.bld"), "ENGLISH.pak"); !bytes.Equal(got, readIGAFile(t, filepath.Join(srcBase, "Waterhole.bld"), "ENGLISH.pak")) {
		t.Fatalf("non-picture entry changed")
	}

	// A second call reuses the cached directory.
	conv2, err := prepareETC2FirstGameDir(srcBase, 1, nil, nil)
	if err != nil || conv2 != conv {
		t.Fatalf("cache reuse: %q vs %q, %v", conv2, conv, err)
	}

	// env rewrite keeps the base name so phoneSettings writes the same remote path.
	env, err := rewriteFirstGameEnvETC2([]string{"PATH=/bin", "MAD2_MAD1GOLF=" + srcBase, "MAD2_MAD1SHUFFLE=relative"}, 1, nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	if got := env[1]; got != "MAD2_MAD1GOLF="+conv {
		t.Fatalf("env rewrite: %q", got)
	}
	if env[0] != "PATH=/bin" || env[2] != "MAD2_MAD1SHUFFLE=relative" {
		t.Fatalf("env changed other lines: %v", env)
	}
	text, push := phoneSettings(env)
	if !strings.Contains(text, "MAD2_MAD1GOLF=extra/first-game-shuffle\n") {
		t.Fatalf("settings: %q", text)
	}
	if len(push) == 0 || push[0][1] != "extra/first-game-shuffle" || push[0][0] != conv {
		t.Fatalf("push: %v", push)
	}
}

func etc2BlockForTest(b []byte) (out etc2.BlockPixels) {
	return etc2.DecodeRGBA8(b)
}
