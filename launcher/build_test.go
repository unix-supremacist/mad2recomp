package main

import (
	"encoding/binary"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// tinyDLL is a PE with .text (one address in it, at RVA 0x1004) and .reloc.
func tinyDLL(base uint32) []byte {
	b := make([]byte, 0x600)
	put, put16 := binary.LittleEndian.PutUint32, binary.LittleEndian.PutUint16
	copy(b, "MZ")
	put(b[0x3c:], 0x80)
	copy(b[0x80:], "PE\x00\x00")
	put16(b[0x86:], 2)
	put16(b[0x94:], 224)
	opt := 0x98
	put16(b[opt:], 0x10b)
	put(b[opt+28:], base)
	put(b[opt+96+40:], 0x2000)
	put(b[opt+100+40:], 12)
	for i, s := range []struct {
		n       string
		va, raw uint32
	}{{".text", 0x1000, 0x200}, {".reloc", 0x2000, 0x400}} {
		h := b[opt+224+40*i:]
		copy(h, s.n)
		put(h[8:], 0x200)
		put(h[12:], s.va)
		put(h[16:], 0x200)
		put(h[20:], s.raw)
	}
	put(b[0x204:], base+0x1000)
	put(b[0x400:], 0x1000)
	put(b[0x404:], 12)
	put16(b[0x408:], 3<<12|4)
	return b
}

func TestRebase(t *testing.T) {
	p, err := parsePE(tinyDLL(0x10000000))
	if err != nil {
		t.Fatal(err)
	}
	if err := p.rebase(0x3c000000); err != nil {
		t.Fatal(err)
	}
	if v := binary.LittleEndian.Uint32(p.b[0x204:]); v != 0x3c001000 {
		t.Errorf("address is %x", v)
	}
	q, _ := parsePE(p.b)
	if q.base != 0x3c000000 {
		t.Errorf("base is %x", q.base)
	}
	if _, err := parsePE([]byte("MZ")); err == nil {
		t.Error("a broken file was accepted")
	}
}

func TestPrepareImages(t *testing.T) {
	root, game := t.TempDir(), t.TempDir()
	os.MkdirAll(filepath.Join(game, "commonPlugins"), 0o755)
	os.MkdirAll(filepath.Join(game, "Content"), 0o755)
	f := filepath.Join(game, "commonPlugins", "IGX.dll")
	os.WriteFile(f, tinyDLL(0x10000000), 0o644)
	p, _ := parsePE(tinyDLL(0x10000000))
	p.rebase(0x3c000000)
	man := dllManifest{Modules: map[string]dllModule{"igx": {File: "igX.dll", Base: 0x3c000000, Sums: p.sums()}}}
	im, err := prepareImages(root, game, man)
	if err != nil {
		t.Fatal(err)
	}
	if b, _ := os.ReadFile(im["igx"]); string(b) != string(p.b) {
		t.Error("the image is wrong")
	}
	b := tinyDLL(0x10000000)
	b[0x210] = 1 // another version of the code
	os.WriteFile(f, b, 0o644)
	if _, err = prepareImages(root, game, man); err == nil || !strings.Contains(err.Error(), "igX.dll is not the version") {
		t.Error("another version was accepted:", err)
	}
	os.Remove(f)
	if _, err = prepareImages(root, game, man); err == nil || !strings.Contains(err.Error(), "igX.dll is missing") {
		t.Error("a missing file was accepted:", err)
	}
}

func TestPatchAndEdit(t *testing.T) {
	d := t.TempDir()
	l := filepath.Join(d, "p.txt")
	os.WriteFile(l, []byte("# note\n1 0203 aabb\n"), 0o644)
	b := []byte{1, 2, 3, 4}
	if err := patchBytes(b, l); err != nil || b[1] != 0xaa || b[2] != 0xbb {
		t.Error(err, b)
	}
	if patchBytes(b, l) == nil {
		t.Error("patched bytes were patched again")
	}
	e, c := filepath.Join(d, "x.edit"), filepath.Join(d, "page.c")
	os.WriteFile(e, []byte("# why\nfile page.c\n<<<<\nb;\n====\nb2;\nb3;\n>>>>\n"), 0o644)
	os.WriteFile(c, []byte("a;\nb;\nc;\n"), 0o644)
	if err := applyEdit(e, d); err != nil {
		t.Fatal(err)
	}
	if s, _ := os.ReadFile(c); string(s) != "a;\nb2;\nb3;\nc;\n" {
		t.Errorf("got %q", s)
	}
	if applyEdit(e, d) == nil {
		t.Error("an edit without its place was accepted")
	}
}

func TestParallelStops(t *testing.T) {
	n, bad := 0, errors.New("bad")
	if err := parallel(1, 10, func(i int) error {
		n++
		if i == 2 {
			return bad
		}
		return nil
	}); err != bad || n != 3 {
		t.Error(err, n)
	}
}
