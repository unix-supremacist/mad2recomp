package main

import (
	"bytes"
	"compress/zlib"
	"io"
	"os"
	"path/filepath"
	"testing"

	"mad2launcher/iga"
)

// Needs a real game folder: MAD2_TEST_ARCHIVE=/path/to/small.bld
func TestRecompressRoundTrip(t *testing.T) {
	src := os.Getenv("MAD2_TEST_ARCHIVE")
	if src == "" {
		t.Skip("set MAD2_TEST_ARCHIVE")
	}
	dst := filepath.Join(t.TempDir(), "out.bld")
	iga.CompressChunk = compressChunk
	defer func() { iga.CompressChunk = nil }()
	pool, err := iga.OpenPool(filepath.Dir(dst), iga.Levels, func() bool { return false })
	if err != nil {
		t.Fatal(err)
	}
	defer pool.Close()
	if err := piecesArchive(src, dst+iga.PiecesExt, nil, nil, pool, func() bool { return false }); err != nil {
		t.Fatal(err)
	}
	a, _ := iga.Open(src)
	b, err := iga.Open(dst)
	if err != nil {
		t.Fatal(err)
	}
	if len(a.Entries) != len(b.Entries) {
		t.Fatal("entry count differs")
	}
	for i := range a.Entries {
		var x, y bytes.Buffer
		if err := a.ExtractFile(i, &x); err != nil {
			t.Fatal(err)
		}
		j := entryIndex(b, filepath.Base(a.Entries[i].Name))
		if err := b.ExtractFile(j, &y); err != nil || !bytes.Equal(x.Bytes(), y.Bytes()) {
			t.Fatalf("entry %s differs after recompress: %v", a.Entries[i].Name, err)
		}
	}
	so, _ := os.Stat(src)
	sn, _ := os.Stat(filepath.Join(filepath.Dir(dst), "levels-1.pool"))
	t.Logf("%s: %d -> %d bytes", filepath.Base(src), so.Size(), sn.Size())
}

func TestCompressChunkOnRealArchive(t *testing.T) {
	src := os.Getenv("MAD2_TEST_ARCHIVE")
	if src == "" {
		t.Skip("set MAD2_TEST_ARCHIVE")
	}
	a, err := iga.Open(src)
	if err != nil {
		t.Fatal(err)
	}
	big := 0
	for i, e := range a.Entries {
		if e.Descriptor.DecompressedSize > a.Entries[big].Descriptor.DecompressedSize {
			big = i
		}
	}
	var raw bytes.Buffer
	if err := a.ExtractFile(big, &raw); err != nil {
		t.Fatal(err)
	}
	data := raw.Bytes()
	var std, mine int
	for off := 0; off < len(data) && off < 300*0x8000; off += 0x8000 {
		c := data[off:min(off+0x8000, len(data))]
		z := compressChunk(c)
		back, err := io.ReadAll(mustZ(z))
		if err != nil || !bytes.Equal(back, c) {
			t.Fatalf("chunk at %d does not round trip: %v", off, err)
		}
		var sb bytes.Buffer
		zw, _ := zlib.NewWriterLevel(&sb, 9)
		zw.Write(c)
		zw.Close()
		std += sb.Len()
		mine += len(z)
	}
	t.Logf("go zlib-9 %d bytes, optimal %d bytes (%.1f%%)", std, mine, 100*float64(mine)/float64(std))
}
