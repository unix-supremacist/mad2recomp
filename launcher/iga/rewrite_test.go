package iga

import (
	"bytes"
	"math/rand"
	"os"
	"path/filepath"
	"testing"
)

func TestRewriteArcPiecesKeepsData(t *testing.T) {
	dir := t.TempDir()
	tex := bytes.Repeat([]byte("texture pattern "), 300)
	noise := make([]byte, 70000)
	rng := rand.New(rand.NewSource(1))
	rng.Read(noise)
	entries := []StoredEntry{
		{Name: "c:/game/pic.texs", CRC: 0x11111111, Size: uint32(len(tex)), Data: tex},
		{Name: "c:/game/voice.snds", CRC: 0x22222222, Size: uint32(len(noise)), Data: noise},
	}
	srcPool, err := NewPool(dir, "streams-1.pool")
	if err != nil {
		t.Fatal(err)
	}
	if err := srcPool.WriteArc(filepath.Join(dir, "foo.arc.pieces"), 2, entries, nil); err != nil {
		t.Fatal(err)
	}
	if err := srcPool.Close(); err != nil {
		t.Fatal(err)
	}
	// The rewritten list lives under another archive name so it can point at
	// streams-2.pool and still find foo.arc.data in the same folder.
	dstPool, err := NewPool(dir, "streams-2.pool")
	if err != nil {
		t.Fatal(err)
	}
	repl := bytes.Repeat([]byte("TEXTURE PATTERN "), 300)
	seen := 0
	err = RewriteArcPieces(filepath.Join(dir, "foo.arc"), filepath.Join(dir, "bar.arc.pieces"), dstPool,
		func(name string) bool { return filepath.Ext(name) == ".texs" },
		func(name string, data []byte) ([]byte, error) {
			seen++
			if string(data) != string(tex) {
				t.Fatalf("convert saw %d bytes of wrong data", len(data))
			}
			return repl, nil
		}, nil)
	if err != nil {
		t.Fatal(err)
	}
	if err := dstPool.Close(); err != nil {
		t.Fatal(err)
	}
	if seen != 1 {
		t.Fatalf("converted %d entries", seen)
	}
	a, err := Open(filepath.Join(dir, "bar.arc"))
	if err != nil {
		t.Fatal(err)
	}
	defer a.Close()
	if len(a.Entries) != 2 {
		t.Fatalf("entries %d", len(a.Entries))
	}
	for i := range a.Entries {
		var b bytes.Buffer
		if err := a.ExtractFile(i, &b); err != nil {
			t.Fatal(err)
		}
		want := tex
		if filepath.Ext(a.Entries[i].Name) == ".snds" {
			want = noise
		} else {
			want = repl
		}
		if !bytes.Equal(b.Bytes(), want) {
			t.Fatalf("%s: got %d bytes, want %d", a.Entries[i].Name, b.Len(), len(want))
		}
	}
	if err := CheckPieces(filepath.Join(dir, "bar.arc.pieces")); err != nil {
		t.Fatal(err)
	}
	// The original data file must still be the one used (not rewritten).
	if st, err := os.Stat(filepath.Join(dir, "foo.arc.data")); err != nil || st.Size() == 0 {
		t.Fatalf("data file: %v %v", st, err)
	}
}
