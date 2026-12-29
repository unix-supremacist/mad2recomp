package main

import (
	"encoding/binary"
	"testing"

	"mad2launcher/etc2"
)

// tinyIGZ builds a minimal IGZ containing one igImage2 with one handle of the
// given format key, dimensions and block data. It follows the layout readLevel
// reads (sections, chunk list, RVTB object, RSTR name, REXT format and RMHN
// handle index).
func tinyIGZ(key uint32, w, h, mips int, data []byte) []byte {
	encNib := func(v int) byte {
		// encode one nibble value list for cumulative virtual address target:
		// target = 4 + n*4 for the first value; only used with n < 8 here.
		n := (v - 4) / 4
		if n < 8 {
			return byte(n)
		}
		// extended: not needed for our offsets
		panic("nibble too large")
	}
	pad := func(b []byte, n int) []byte {
		for len(b) < n {
			b = append(b, 0)
		}
		return b
	}
	type chunk struct {
		typ, count, stride int
		pay                []byte
	}
	// section 0: chunk list; sections 1 (one object) and 2 (texture data)
	sec0Size := 0x400
	sec1Size := 0x40
	sec2Size := len(data)
	base := 0x100
	sec0, sec1, sec2 := base, base+sec0Size, base+sec0Size+sec1Size
	total := base + sec0Size + sec1Size + sec2Size
	d := make([]byte, total)
	copy(d[0:4], "IGZ\x01")
	binary.LittleEndian.PutUint32(d[0x10:], uint32(sec0))
	binary.LittleEndian.PutUint32(d[0x14:], uint32(sec0Size))
	binary.LittleEndian.PutUint32(d[0x20:], uint32(sec1))
	binary.LittleEndian.PutUint32(d[0x24:], uint32(sec1Size))
	binary.LittleEndian.PutUint32(d[0x30:], uint32(sec2))
	binary.LittleEndian.PutUint32(d[0x34:], uint32(sec2Size))
	// chunks
	classes := []byte("igImage2\x00")
	objAddr := 4 // object at section 1 offset 4
	nameAddr := objAddr + 8
	handleOff := 0
	chunks := []chunk{
		{0, 1, 24 + len(classes), classes},
		{13, 1, 28, []byte{0x34, 0, 0, 0}},
		{2, 1, 28, func() []byte { b := make([]byte, 4); binary.LittleEndian.PutUint32(b, key); return b }()},
		{11, 1, 32, func() []byte {
			b := make([]byte, 8)
			binary.LittleEndian.PutUint32(b[0:], uint32(len(data)))
			binary.LittleEndian.PutUint32(b[4:], uint32(1<<24|handleOff))
			return b
		}()},
		{1, 1, 24 + len("tex\x00"), []byte("tex\x00")},
		{5, 1, 28, []byte{encNib(objAddr), 0, 0, 0}},
		{4, 1, 28, []byte{encNib(nameAddr), 0, 0, 0}},
	}
	// section0 header and chunk list
	binary.LittleEndian.PutUint32(d[sec0+0x10:], uint32(len(chunks)))
	binary.LittleEndian.PutUint32(d[sec0+0x14:], 0x18)
	pos := sec0 + 0x18
	for _, c := range chunks {
		binary.LittleEndian.PutUint32(d[pos:], uint32(c.typ))
		binary.LittleEndian.PutUint32(d[pos+12:], uint32(c.count))
		binary.LittleEndian.PutUint32(d[pos+16:], uint32(c.stride))
		copy(d[pos+24:], c.pay)
		pos += c.stride
	}
	_ = pad
	// object
	obj := sec1 + objAddr
	binary.LittleEndian.PutUint32(d[obj+0:], 0) // class igImage2
	binary.LittleEndian.PutUint32(d[obj+8:], 0) // RSTR string 0
	binary.LittleEndian.PutUint32(d[obj+0xC:], uint32(w&0xffff|(h&0xffff)<<16))
	binary.LittleEndian.PutUint32(d[obj+0x10:], uint32(1|(mips&0xffff)<<16))
	binary.LittleEndian.PutUint32(d[obj+0x18:], 0x80000000)
	binary.LittleEndian.PutUint32(d[obj+0x24:], 0)
	copy(d[sec2:], data)
	return d
}

func TestConvertTinyIGZ(t *testing.T) {
	// DXT1: red/blue 4-colour block, all index 2.
	dxt1 := []byte{0x00, 0xf8, 0x1f, 0x00, 0xaa, 0xaa, 0xaa, 0xaa}
	in := tinyIGZ(etc2KeyDXT1, 4, 4, 1, dxt1)
	st, err := convertIGZETC2(in, 2, nil)
	if err != nil {
		t.Fatal(err)
	}
	if st.Textures != 1 || st.Blocks != 1 || st.Bytes != 8 {
		t.Fatalf("stats %+v", st)
	}
	l := readLevel(in)
	a := l.find("igImage2")
	if len(a) != 1 {
		t.Fatalf("images %d", len(a))
	}
	hi := l.word(a[0]+0x24) & 0xffff
	off := l.base[hi]
	got := in[off : off+8]
	dec := etc2.DecodeRGB8A1(got)
	// BC1 red/blue midpoint is (170,0,85), near enough in ETC2 RGB8A1.
	for i := range dec {
		if dec[i][3] != 255 || abs(int(dec[i][0])-170) > 24 || dec[i][1] > 24 || abs(int(dec[i][2])-85) > 24 {
			t.Fatalf("pixel %d %v (block %x)", i, dec[i], got)
		}
	}
	// DXT5: alpha 255, colour block red/blue index 2 (always 4-colour).
	dxt5 := make([]byte, 16)
	dxt5[0], dxt5[1] = 255, 0 // alpha gradient with all indices 0 (a0=255)
	dxt5[8], dxt5[9], dxt5[10], dxt5[11] = 0x00, 0xf8, 0x1f, 0x00
	for i := 12; i < 16; i++ {
		dxt5[i] = 0xaa
	}
	in = tinyIGZ(etc2KeyDXT5, 4, 4, 1, dxt5)
	st, err = convertIGZETC2(in, 1, nil)
	if err != nil || st.Textures != 1 || st.Bytes != 16 {
		t.Fatalf("dxt5: %+v %v", st, err)
	}
	l = readLevel(in)
	a = l.find("igImage2")
	hi = l.word(a[0]+0x24) & 0xffff
	off = l.base[hi]
	dec = etc2.DecodeRGBA8(in[off : off+16])
	for i := range dec {
		if dec[i][3] != 255 || abs(int(dec[i][0])-170) > 24 || dec[i][1] > 24 || abs(int(dec[i][2])-85) > 24 {
			t.Fatalf("dxt5 pixel %d %v", i, dec[i])
		}
	}
	// Non-DXT format is left untouched.
	in = tinyIGZ(0x12345678, 4, 4, 1, dxt1)
	orig := append([]byte(nil), in...)
	st, err = convertIGZETC2(in, 1, nil)
	if err != nil || st.Textures != 0 || st.Other != 1 || string(in) != string(orig) {
		t.Fatalf("non-dxt: %+v %v", st, err)
	}
}

func abs(v int) int {
	if v < 0 {
		return -v
	}
	return v
}

func TestETC2PictureEntries(t *testing.T) {
	for _, name := range []string{
		"c:/x/level.bld", "c:/x/ENGLISH.pak", "C:\\x\\loadscreen.texs",
	} {
		if !etc2IsPictureEntry(name) {
			t.Errorf("%q should be converted", name)
		}
	}
	for _, name := range []string{
		"c:/x/movie.bik", "c:/x/voice.snds", "c:/x/level.bld.pak.bak",
	} {
		if etc2IsPictureEntry(name) {
			t.Errorf("%q should stay untouched", name)
		}
	}
}
