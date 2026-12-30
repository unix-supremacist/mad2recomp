package main

import (
	"bytes"
	"compress/flate"
	"encoding/binary"
	"errors"
	"io"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestUwpStreamPackage(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	k, err := loadUwpKey()
	if err != nil {
		t.Fatal(err)
	}
	pe := fakeUwpPE()
	if err := patchUwpPE(pe); err != nil {
		t.Fatal(err)
	}
	src := t.TempDir()
	bigText := bytes.Repeat([]byte("Madagascar 2 recomp UWP package streaming test line\n"), 3000) // > 2 blocks, deflates
	random := make([]byte, 200000)
	for i := range random {
		random[i] = byte((i*131 + i/7*17) ^ (i >> 3))
	}
	write := func(name string, data []byte) string {
		p := filepath.Join(src, name)
		if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(p, data, 0o644); err != nil {
			t.Fatal(err)
		}
		return p
	}
	fromFile := func(name string, compress bool) uwpStreamInput {
		p := filepath.Join(src, name)
		st, err := os.Stat(p)
		if err != nil {
			t.Fatal(err)
		}
		return uwpStreamInput{Name: name, Size: st.Size(), Compress: compress,
			Open: func() (io.ReadCloser, error) { return os.Open(p) }}
	}
	write("big.txt", bigText)
	write("random.bin", random)
	write("empty.bin", nil)
	manifest := uwpTestManifest()
	// manifest in the test names Test.exe; give the package one
	bf := fromFile("big.txt", true)
	rf := fromFile("random.bin", true)
	inputs := []uwpStreamInput{
		{Name: "AppxManifest.xml", Data: manifest},
		{Name: "Test.exe", Data: pe, Compress: true},
		{Name: "big.txt", Open: bf.Open, Size: bf.Size, Compress: true},
		{Name: "random.bin", Open: rf.Open, Size: rf.Size, Compress: true},
		{Name: "empty.bin", Data: nil, Compress: true},
	}
	out := filepath.Join(t.TempDir(), "stream.appx")
	n, err := writeUwpPackageStream(out, inputs, k)
	if err != nil {
		t.Fatal(err)
	}
	st, err := os.Stat(out)
	if err != nil || st.Size() != n {
		t.Fatalf("size %d vs %d (%v)", n, st.Size(), err)
	}
	c, err := checkUwpPackageFile(out)
	if err != nil {
		t.Fatal(err)
	}
	if c.Files != len(inputs) || !c.Zip64End || !c.SignatureIsLast || !c.AppContainerBit {
		t.Fatalf("check summary %+v", c)
	}
	if c.CompressedFiles == 0 {
		t.Fatal("expected compressed entries")
	}
	if c.Manifest.Identity.Name != "Mad2Recomp.Test" {
		t.Fatal("manifest not read back")
	}
	// Generator should still work: inspect the block map directly.
	raw, err := os.ReadFile(out)
	if err != nil {
		t.Fatal(err)
	}
	if binary.LittleEndian.Uint32(raw) != 0x04034b50 || binary.LittleEndian.Uint32(raw[len(raw)-22:]) != 0x06054b50 {
		t.Fatal("not a zip with classic EOCD")
	}
	if bytes.Contains(raw, []byte("PRIVATE KEY")) || bytes.Contains(raw, []byte("BEGIN CERTIFICATE")) {
		t.Fatal("private key or certificate text packed")
	}
	i := bytes.Index(raw, []byte("AppxBlockMap.xml"))
	if i < 0 {
		t.Fatal("no block map in archive")
	}
	bmStart := bytes.Index(raw[i:], []byte("<BlockMap"))
	if bmStart < 0 {
		t.Fatal("no blockmap xml")
	}
	bm := raw[i+bmStart:]
	if !strings.Contains(string(bm), "<Block Hash=\"") || !strings.Contains(string(bm), " Size=\"") {
		t.Fatal("compressed block sizes missing from block map")
	}
}

func TestUwpStreamDeflateBlocks(t *testing.T) {
	// Three full 64 KiB blocks and a short final block: every block must flush
	// independently at a byte boundary (00 00 00 ff ff), the two-byte empty
	// final block belongs to no Block/@Size, and each Slice inflates alone to
	// exactly its plain 64 KiB block.  This mirrors OpenAppx's deflate_blocks.
	var data []byte
	for i := 0; i < 3*65536+137; i++ {
		data = append(data, byte((i*37+i/19*11)%251))
	}
	// A repeating pattern for most of the payload makes it actually compress.
	for i := 65536; i < len(data); i++ {
		data[i] = data[i%65536]
	}
	stream, sizes, err := uwpDeflateBlocks(data)
	if err != nil {
		t.Fatal(err)
	}
	if len(sizes) != 4 {
		t.Fatalf("got %d block sizes, want 4", len(sizes))
	}
	if len(stream) < 2 || stream[len(stream)-2] != 0x03 || stream[len(stream)-1] != 0x00 {
		t.Fatal("stream has no 2-byte final empty block")
	}
	sum := 0
	for _, s := range sizes {
		sum += int(s)
	}
	if sum+2 != len(stream) {
		t.Fatalf("block sizes sum to %d, stream is %d (want sum = len - 2)", sum, len(stream))
	}
	fullFlush := []byte{0x00, 0x00, 0xff, 0xff}
	pos := 0
	for i, s := range sizes {
		part := stream[pos : pos+int(s)]
		if !bytes.HasSuffix(part, fullFlush) {
			t.Fatalf("block %d does not end in a full-flush marker", i)
		}
		fr := flate.NewReader(bytes.NewReader(append(append([]byte(nil), part...), 0x03, 0x00)))
		plain, derr := io.ReadAll(fr)
		fr.Close()
		if derr != nil {
			t.Fatalf("block %d does not inflate independently: %v", i, derr)
		}
		want := data[i*65536:]
		if len(want) > 65536 {
			want = want[:65536]
		}
		if !bytes.Equal(plain, want) {
			t.Fatalf("block %d inflates to %d bytes, want %d", i, len(plain), len(want))
		}
		pos += int(s)
	}
	fr := flate.NewReader(bytes.NewReader(stream))
	plain, derr := io.ReadAll(fr)
	fr.Close()
	if derr != nil || !bytes.Equal(plain, data) {
		t.Fatalf("whole stream did not inflate to the input (%v, %d bytes)", derr, len(plain))
	}
}

func TestUwpStreamRecord32Limit(t *testing.T) {
	for _, tc := range []struct {
		v  int64
		ok bool
	}{
		{0, true}, {uwpZip32Max, true}, {uwpZip32Max + 1, false}, {1 << 32, false}, {-1, false},
	} {
		got, err := uwpStreamRecord32(tc.v, "size", "x")
		if tc.ok != (err == nil) || (tc.ok && uint64(got) != uint64(tc.v)) {
			t.Fatalf("record32(%d) = %d, %v (want ok=%v)", tc.v, got, err, tc.ok)
		}
	}
}

func TestUwpStreamUnsignedEndLimit(t *testing.T) {
	// Synthetic sizes and offsets: no 4 GiB fixture on disk is needed.
	if _, err := uwpStreamUnsignedEnd([]*uwpStreamPrepared{{name: "huge", size: uwpZip32Max + 1, payload: 10, lfhSize: 30}}, 100, 100); err == nil {
		t.Fatal("accepted an uncompressed record above the 32-bit sentinel")
	}
	if _, err := uwpStreamUnsignedEnd([]*uwpStreamPrepared{{name: "huge", size: 10, payload: uwpZip32Max + 1, lfhSize: 30}}, 100, 100); err == nil {
		t.Fatal("accepted a compressed record above the 32-bit sentinel")
	}
	// First record fits, but the next record's offset would cross 0xffffffff.
	if _, err := uwpStreamUnsignedEnd([]*uwpStreamPrepared{{name: "a", size: 100, payload: uwpZip32Max - 10, lfhSize: 30}}, 100, 100); err == nil {
		t.Fatal("accepted a record offset past the 32-bit limit")
	}
	// A normally fitting record still works right up to the edge.
	end, err := uwpStreamUnsignedEnd([]*uwpStreamPrepared{{name: "a", size: 100, payload: 1000, lfhSize: 30}}, 100, 100)
	if err != nil {
		t.Fatal(err)
	}
	want := uint64(30 + 1000 + 30 + len("[Content_Types].xml") + 100 + 30 + len("AppxBlockMap.xml") + 100)
	if end != want {
		t.Fatalf("unsigned end %d, want %d", end, want)
	}
}

func TestUwpStreamRejectsOversizedInputsBeforeOpening(t *testing.T) {
	k, err := newUwpKey()
	if err != nil {
		t.Fatal(err)
	}
	doNotOpen := func() (io.ReadCloser, error) {
		t.Fatal("oversized inputs should be rejected before reading them")
		return nil, nil
	}
	for _, files := range [][]uwpStreamInput{
		{{Name: "huge.pieces", Open: doNotOpen, Size: 1 << 32}},
		{{Name: "first.pieces", Open: doNotOpen, Size: 1 << 31}, {Name: "second.pieces", Open: doNotOpen, Size: 1 << 31}},
	} {
		if _, err := writeUwpPackageStream(filepath.Join(t.TempDir(), "big.appx"), files, k); !errors.Is(err, errUwpSize) {
			t.Fatalf("expected a size limit error, got %v", err)
		}
	}
}

func TestUwpStreamZip64OffsetArithmetic(t *testing.T) {
	// start + cdSize must stay uint64 and not wrap through 32 bits.
	const start = uint64(0xfffffff0)
	const cdSize = uint64(123)
	tr := uwpStreamZip64Trailer(7, start, cdSize)
	if len(tr) != 56+20+22 {
		t.Fatalf("trailer length %d", len(tr))
	}
	if got := binary.LittleEndian.Uint64(tr[48:]); got != start {
		t.Fatalf("ZIP64 EOCD start %#x, want %#x", got, start)
	}
	z64off := binary.LittleEndian.Uint64(tr[56+8:])
	if z64off != 0x10000006b {
		t.Fatalf("ZIP64 locator offset %#x, want 0x10000006b", z64off)
	}
}
