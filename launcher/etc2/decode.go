// Package etc2 encodes and decodes ETC2 texture blocks (RGB8, RGB8A1 punchthrough
// alpha and RGBA8/EAC), and decodes BC1 (DXT1) and BC3 (DXT5) blocks.
//
// Blocks use the memory layout of Vulkan's VK_FORMAT_ETC2_* formats: RGB8 and
// RGB8A1 are 8 bytes per 4x4 block, RGBA8 is 16 bytes (EAC alpha first, then
// ETC2 RGB8). Pixels in a BlockPixels are in ETC bit order: index = x*4 + y,
// i.e. a..d down the first column (the order of the selector bits), not the
// row-major order of BC blocks.
package etc2

import "encoding/binary"

// RGBA is one pixel. Alpha is 255 for RGB8.
type RGBA [4]uint8

// BlockPixels are 16 pixels of a 4x4 block in ETC bit order (index x*4+y).
type BlockPixels [16]RGBA

var (
	// intensity modifier tables for ETC1/ETC2 differential and individual modes:
	// selector value 0=00 (+a), 1=01 (+b), 2=10 (-a), 3=11 (-b).
	etc2Mods = [8][4]int{
		{2, 8, -2, -8}, {5, 17, -5, -17}, {9, 29, -9, -29}, {13, 42, -13, -42},
		{18, 60, -18, -60}, {24, 80, -24, -80}, {33, 106, -33, -106}, {47, 183, -47, -183},
	}
	thDistances = [8]int{3, 6, 11, 16, 23, 32, 41, 64}
	eacMods     = [16][8]int{
		{-3, -6, -9, -15, 2, 5, 8, 14}, {-3, -7, -10, -13, 2, 6, 9, 12},
		{-2, -5, -8, -13, 1, 4, 7, 12}, {-2, -4, -6, -13, 1, 3, 5, 12},
		{-3, -6, -8, -12, 2, 5, 7, 11}, {-3, -7, -9, -11, 2, 6, 8, 10},
		{-4, -7, -8, -11, 3, 6, 7, 10}, {-3, -5, -8, -11, 2, 4, 7, 10},
		{-2, -6, -8, -10, 1, 5, 7, 9}, {-2, -5, -8, -10, 1, 4, 7, 9},
		{-2, -4, -8, -10, 1, 3, 7, 9}, {-2, -5, -7, -10, 1, 4, 6, 9},
		{-3, -4, -7, -10, 2, 3, 6, 9}, {-1, -2, -3, -10, 0, 1, 2, 9},
		{-4, -6, -8, -9, 3, 5, 7, 8}, {-3, -5, -7, -9, 2, 4, 6, 8},
	}
)

func clamp8(v int) uint8 {
	if v < 0 {
		return 0
	}
	if v > 255 {
		return 255
	}
	return uint8(v)
}

func ext4(v int) int { return v<<4 | v }
func ext5(v int) int { return v<<3 | v>>2 }
func ext6(v int) int { return v<<2 | v>>4 }
func ext7(v int) int { return v<<1 | v>>6 }
func sign3(v int) int {
	v &= 7
	if v >= 4 {
		return v - 8
	}
	return v
}

// selector returns the two-bit selector of pixel i (letter order) from the
// low 32 bits of the canonical 64-bit block word.
func selectorWord(d uint64) uint64 { return d & 0xffffffff }

func selAt(sel uint64, i int) int {
	return int((sel>>(16+uint(i)))&1)<<1 | int((sel>>uint(i))&1)
}

func decodeModifiers(p *BlockPixels, base1, base2 [3]int, t1, t2, flip int, sel uint64, opaque bool) {
	for i := 0; i < 16; i++ {
		x, y := i/4, i%4
		sub := 0
		if flip == 0 {
			if x >= 2 {
				sub = 1
			}
		} else if y >= 2 {
			sub = 1
		}
		base, tab := base1, t1
		if sub == 1 {
			base, tab = base2, t2
		}
		s := selAt(sel, i)
		mod := etc2Mods[tab][s]
		if !opaque && s == 2 {
			// Punchthrough alpha, transparent: the decoder outputs RGBA 0.
			p[i] = RGBA{}
			continue
		}
		if !opaque {
			// Table 138: selector 00 and 10 are zero, 01 is +b, 11 is -b.
			switch s {
			case 0, 2:
				mod = 0
			case 1:
				mod = etc2Mods[tab][1]
			case 3:
				mod = etc2Mods[tab][3]
			}
		}
		p[i] = RGBA{
			clamp8(base[0] + mod),
			clamp8(base[1] + mod),
			clamp8(base[2] + mod),
			255,
		}
	}
}

func decodePlanar(d uint64) BlockPixels {
	originGreen1 := int((d >> 56) & 1)
	originRed := int((d >> 57) & 63)
	originBlue1 := int((d >> 48) & 1)
	originGreen2 := int((d >> 49) & 63)
	originBlue3 := int((d >> 40) & 3)
	originBlue2 := int((d >> 43) & 3)
	horizRed2 := int((d >> 32) & 1)
	horizRed1 := int((d >> 34) & 31)
	originBlue4 := int((d >> 39) & 1)
	horizBlue1 := int((d >> 24) & 1)
	horizGreen := int((d >> 25) & 127)
	vertRed1 := int((d >> 16) & 7)
	horizBlue2 := int((d >> 19) & 31)
	vertGreen1 := int((d >> 8) & 31)
	vertRed2 := int((d >> 13) & 7)
	vertBlue := int(d & 63)
	vertGreen2 := int((d >> 6) & 3)

	originGreen := originGreen1<<6 | originGreen2
	originBlue := originBlue1<<5 | originBlue2<<3 | originBlue3<<1 | originBlue4
	horizRed := horizRed1<<1 | horizRed2
	horizBlue := horizBlue1<<5 | horizBlue2
	vertRed := vertRed1<<3 | vertRed2
	vertGreen := vertGreen1<<2 | vertGreen2

	r0, g0, b0 := ext6(originRed), ext7(originGreen), ext6(originBlue)
	rh, gh, bh := ext6(horizRed), ext7(horizGreen), ext6(horizBlue)
	rv, gv, bv := ext6(vertRed), ext7(vertGreen), ext6(vertBlue)

	var p BlockPixels
	for i := 0; i < 16; i++ {
		x, y := i/4, i%4
		r := (x*(rh-r0) + y*(rv-r0) + 4*r0 + 2) >> 2
		g := (x*(gh-g0) + y*(gv-g0) + 4*g0 + 2) >> 2
		b := (x*(bh-b0) + y*(bv-b0) + 4*b0 + 2) >> 2
		p[i] = RGBA{clamp8(r), clamp8(g), clamp8(b), 255}
	}
	return p
}

func decodeH(d uint64, opaque bool) BlockPixels {
	green1a := int((d >> 56) & 7)
	red1 := int((d >> 59) & 15)
	blue1b := int((d >> 48) & 3)
	blue1a := int((d >> 51) & 1)
	green1b := int((d >> 52) & 1)
	green2a := int((d >> 40) & 7)
	red2 := int((d >> 43) & 15)
	blue1c := int((d >> 47) & 1)
	da := int((d >> 34) & 1)
	blue2 := int((d >> 35) & 15)
	green2b := int((d >> 39) & 1)
	db := int((d >> 32) & 1)
	green1 := green1a<<1 | green1b
	blue1 := blue1a<<3 | blue1b<<1 | blue1c
	green2 := green2a<<1 | green2b
	c1 := [3]int{red1, green1, blue1}
	c2 := [3]int{red2, green2, blue2}
	v1 := red1<<16 | green1<<8 | blue1
	v2 := red2<<16 | green2<<8 | blue2
	lsb := 0
	if v1 >= v2 {
		lsb = 1
	}
	dist := thDistances[da<<2|db<<1|lsb]
	a, b := ext4(red1), ext4(red2)
	ga, gb := ext4(green1), ext4(green2)
	ba, bb := ext4(blue1), ext4(blue2)
	_ = c1
	_ = c2
	pal := [4][3]int{
		{clamp8Int(a + dist), clamp8Int(ga + dist), clamp8Int(ba + dist)},
		{clamp8Int(a - dist), clamp8Int(ga - dist), clamp8Int(ba - dist)},
		{clamp8Int(b + dist), clamp8Int(gb + dist), clamp8Int(bb + dist)},
		{clamp8Int(b - dist), clamp8Int(gb - dist), clamp8Int(bb - dist)},
	}
	sel := selectorWord(d)
	var p BlockPixels
	for i := 0; i < 16; i++ {
		s := selAt(sel, i)
		if !opaque && s == 2 {
			p[i] = RGBA{}
			continue
		}
		c := pal[s]
		p[i] = RGBA{uint8(c[0]), uint8(c[1]), uint8(c[2]), 255}
	}
	return p
}

func clamp8Int(v int) int {
	if v < 0 {
		return 0
	}
	if v > 255 {
		return 255
	}
	return v
}

func decodeT(d uint64, opaque bool) BlockPixels {
	red1b := int((d >> 56) & 3)
	red1a := int((d >> 59) & 3)
	blue1 := int((d >> 48) & 15)
	green1 := int((d >> 52) & 15)
	green2 := int((d >> 40) & 15)
	red2 := int((d >> 44) & 15)
	db := int((d >> 32) & 1)
	da := int((d >> 34) & 3)
	blue2 := int((d >> 36) & 15)
	red1 := red1a<<2 | red1b
	dist := thDistances[da<<1|db]
	c0 := [3]int{ext4(red1), ext4(green1), ext4(blue1)}
	c1 := [3]int{ext4(red2), ext4(green2), ext4(blue2)}
	pal := [4][3]int{
		c0,
		{clamp8Int(c1[0] + dist), clamp8Int(c1[1] + dist), clamp8Int(c1[2] + dist)},
		c1,
		{clamp8Int(c1[0] - dist), clamp8Int(c1[1] - dist), clamp8Int(c1[2] - dist)},
	}
	sel := selectorWord(d)
	var p BlockPixels
	for i := 0; i < 16; i++ {
		s := selAt(sel, i)
		if !opaque && s == 2 {
			p[i] = RGBA{}
			continue
		}
		c := pal[s]
		p[i] = RGBA{uint8(c[0]), uint8(c[1]), uint8(c[2]), 255}
	}
	return p
}

func decodeRGBPart(d uint64, allowIndividual, alpha1 bool) BlockPixels {
	diff := (d>>33)&1 != 0
	if allowIndividual && !alpha1 && !diff {
		red1 := int((d >> 60) & 15)
		red2 := int((d >> 56) & 15)
		green1 := int((d >> 52) & 15)
		green2 := int((d >> 48) & 15)
		blue1 := int((d >> 44) & 15)
		blue2 := int((d >> 40) & 15)
		cw1 := int((d >> 37) & 7)
		cw2 := int((d >> 34) & 7)
		flip := int((d >> 32) & 1)
		b1 := [3]int{ext4(red1), ext4(green1), ext4(blue1)}
		b2 := [3]int{ext4(red2), ext4(green2), ext4(blue2)}
		var p BlockPixels
		decodeModifiers(&p, b1, b2, cw1, cw2, flip, selectorWord(d), true)
		return p
	}
	r1 := int((d >> 59) & 31)
	rd := sign3(int((d >> 56) & 7))
	g1 := int((d >> 51) & 31)
	gd := sign3(int((d >> 48) & 7))
	b1 := int((d >> 43) & 31)
	bd := sign3(int((d >> 40) & 7))
	r2, g2, b2 := r1+rd, g1+gd, b1+bd
	opaque := diff // for RGB8A1 bit 33 is the opaque flag; for RGB8 it is D=1 here
	if r2 < 0 || r2 > 31 {
		return decodeT(d, opaque || !alpha1)
	}
	if g2 < 0 || g2 > 31 {
		return decodeH(d, opaque || !alpha1)
	}
	if b2 < 0 || b2 > 31 {
		return decodePlanar(d)
	}
	cw1 := int((d >> 37) & 7)
	cw2 := int((d >> 34) & 7)
	flip := int((d >> 32) & 1)
	base1 := [3]int{ext5(r1), ext5(g1), ext5(b1)}
	base2 := [3]int{ext5(r2), ext5(g2), ext5(b2)}
	var p BlockPixels
	decodeModifiers(&p, base1, base2, cw1, cw2, flip, selectorWord(d), opaque || !alpha1)
	return p
}

// DecodeRGB8 decodes a VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK block.
func DecodeRGB8(block []byte) BlockPixels {
	return decodeRGBPart(binary.BigEndian.Uint64(block), true, false)
}

// DecodeRGB8A1 decodes a VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK block.
func DecodeRGB8A1(block []byte) BlockPixels {
	d := binary.BigEndian.Uint64(block)
	p := decodeRGBPart(d, false, true)
	// decodeRGBPart passes opaque = diff for RGB8A1; fix up planar (spec: opaque there).
	// Its branch already decodes differential/T/H with the opaque bit.
	if (d>>33)&1 == 0 {
		// For the differential path the decoder above used opaque=false via alpha1? It
		// selected opaque = diff = 0, so selectors 2 are transparent; planar never has
		// selectors and must stay opaque.
		for i := range p {
			if p[i][3] == 0 {
				p[i] = RGBA{}
			}
		}
	}
	return p
}

// DecodeRGBA8 decodes a VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK block (EAC alpha
// bytes 0..7, ETC2 RGB8 bytes 8..15).
func DecodeRGBA8(block []byte) BlockPixels {
	p := DecodeRGB8(block[8:16])
	base := int(block[0])
	mult := int(block[1] >> 4)
	tab := int(block[1] & 15)
	var idx uint64
	for i := 2; i < 8; i++ {
		idx = idx<<8 | uint64(block[i])
	}
	for i := 0; i < 16; i++ {
		v := int((idx >> uint(45-3*i)) & 7)
		a := clamp8Int(base + eacMods[tab][v]*mult)
		p[i][3] = uint8(a)
	}
	return p
}
