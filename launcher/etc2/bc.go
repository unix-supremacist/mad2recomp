package etc2

// BC1 (DXT1) and BC3 (DXT5) block decoding, matching the reference BC1/BC3
// colour conversion (bit-exact enough for transcoding; the 1-bit alpha of
// BC1 is kept as alpha 0/255 so RGB8A1 blocks can be made).
//
// BC blocks are 8 or 16 bytes; pixels are stored row-major in the BC block
// (index y*4+x) and returned in ETC letter order (index x*4+y).

func expand5(v int) int { return (v*527 + 23) >> 6 }
func expand6(v int) int { return (v*259 + 33) >> 6 }

func rgb565(v int) [3]int {
	return [3]int{expand5((v >> 11) & 31), expand6((v >> 5) & 63), expand5(v & 31)}
}

// decodeColorBlock decodes the 8-byte BC1 colour part. onlyOpaque forces the
// 4-colour mode, as BC2/BC3 color blocks do.
func decodeColorBlock(block []byte, onlyOpaque bool) ([4][3]int, [16]bool) {
	c0 := int(block[0]) | int(block[1])<<8
	c1 := int(block[2]) | int(block[3])<<8
	idx := uint32(block[4]) | uint32(block[5])<<8 | uint32(block[6])<<16 | uint32(block[7])<<24
	p0 := rgb565(c0)
	p1 := rgb565(c1)
	var pal [4][3]int
	pal[0], pal[1] = p0, p1
	four := c0 > c1 || onlyOpaque
	if four {
		for c := 0; c < 3; c++ {
			pal[2][c] = (2*p0[c] + p1[c] + 1) / 3
			pal[3][c] = (p0[c] + 2*p1[c] + 1) / 3
		}
	} else {
		for c := 0; c < 3; c++ {
			pal[2][c] = (p0[c] + p1[c] + 1) >> 1
			pal[3][c] = 0
		}
	}
	var trans [16]bool
	for p := 0; p < 16; p++ {
		s := int(idx >> uint(2*p) & 3)
		if !four && s == 3 {
			trans[p] = true
		}
	}
	return pal, trans
}

// DecodeBC1 decodes an 8-byte BC1 block. Transparent pixels (3-colour mode
// index 3) have alpha 0 and RGB 0.
func DecodeBC1(block []byte) BlockPixels {
	pal, trans := decodeColorBlock(block, false)
	idx := uint32(block[4]) | uint32(block[5])<<8 | uint32(block[6])<<16 | uint32(block[7])<<24
	var out BlockPixels
	for y := 0; y < 4; y++ {
		for x := 0; x < 4; x++ {
			p := y*4 + x
			s := int(idx >> uint(2*p) & 3)
			i := x*4 + y
			if trans[p] {
				out[i] = RGBA{}
			} else {
				c := pal[s]
				out[i] = RGBA{uint8(c[0]), uint8(c[1]), uint8(c[2]), 255}
			}
		}
	}
	return out
}

// DecodeBC3 decodes a 16-byte BC3 (DXT5) block: 8-byte interpolated alpha
// block then 8-byte colour block (always 4-colour mode).
func DecodeBC3(block []byte) BlockPixels {
	a0, a1 := int(block[0]), int(block[1])
	var ah [8]int
	ah[0], ah[1] = a0, a1
	if a0 > a1 {
		for i := 1; i <= 6; i++ {
			ah[i+1] = ((7-i)*a0 + i*a1 + 1) / 7
		}
	} else {
		for i := 1; i <= 4; i++ {
			ah[i+1] = ((5-i)*a0 + i*a1 + 1) / 5
		}
		ah[6], ah[7] = 0, 255
	}
	var aidx uint64
	for i := 0; i < 6; i++ {
		aidx |= uint64(block[2+i]) << uint(8*i)
	}
	pal, _ := decodeColorBlock(block[8:16], true)
	idx := uint32(block[12]) | uint32(block[13])<<8 | uint32(block[14])<<16 | uint32(block[15])<<24
	var out BlockPixels
	for y := 0; y < 4; y++ {
		for x := 0; x < 4; x++ {
			p := y*4 + x
			s := int(idx >> uint(2*p) & 3)
			a := ah[(aidx>>uint(3*p))&7]
			c := pal[s]
			out[x*4+y] = RGBA{uint8(c[0]), uint8(c[1]), uint8(c[2]), uint8(a)}
		}
	}
	return out
}

// DecodeBC2 decodes a 16-byte BC2 (DXT3) block: 8 bytes of explicit 4-bit
// alpha then an 8-byte colour block (always 4-colour mode).
func DecodeBC2(block []byte) BlockPixels {
	pal, _ := decodeColorBlock(block[8:16], true)
	idx := uint32(block[12]) | uint32(block[13])<<8 | uint32(block[14])<<16 | uint32(block[15])<<24
	var out BlockPixels
	for y := 0; y < 4; y++ {
		for x := 0; x < 4; x++ {
			p := y*4 + x
			s := int(idx >> uint(2*p) & 3)
			ai := int(block[p/2] >> uint(4*(p&1)) & 15)
			c := pal[s]
			out[x*4+y] = RGBA{uint8(c[0]), uint8(c[1]), uint8(c[2]), uint8(ai * 17)}
		}
	}
	return out
}
