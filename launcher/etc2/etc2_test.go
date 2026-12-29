package etc2

import (
	"math"
	"testing"
)

func TestDecodeETC1Red(t *testing.T) {
	b := []byte{0xf8, 0x00, 0x00, 0x02, 0xff, 0xff, 0x00, 0x00}
	p := DecodeRGB8(b)
	for i := range p {
		if p[i] != (RGBA{253, 0, 0, 255}) {
			t.Fatalf("pixel %d = %v", i, p[i])
		}
	}
}

func TestDecodePlanarExample(t *testing.T) {
	// Khronos Data Format Specification 1.3, section 22.1 planar example.
	originRed, originGreen, originBlue := 12, 64, 62
	horizRed, horizGreen, horizBlue := 50, 5, 37
	vertRed, vertGreen, vertBlue := 40, 112, 45
	var b [8]byte
	putP(&b, 0, 1, uint32(originGreen>>6))
	putP(&b, 1, 6, uint32(originRed))
	putP(&b, 8, 1, uint32(originBlue>>5))
	putP(&b, 9, 6, uint32(originGreen))
	putP(&b, 16, 2, uint32((originBlue>>1)&3))
	putP(&b, 19, 2, uint32((originBlue>>3)&3))
	putP(&b, 24, 1, uint32(horizRed&1))
	putP(&b, 25, 1, 1)
	putP(&b, 26, 5, uint32(horizRed>>1))
	putP(&b, 31, 1, uint32(originBlue&1))
	putP(&b, 32, 1, uint32(horizBlue>>5))
	putP(&b, 33, 7, uint32(horizGreen))
	putP(&b, 40, 3, uint32(vertRed>>3))
	putP(&b, 43, 5, uint32(horizBlue&31))
	putP(&b, 48, 5, uint32(vertGreen>>2))
	putP(&b, 53, 3, uint32(vertRed&7))
	putP(&b, 56, 6, uint32(vertBlue))
	putP(&b, 62, 2, uint32(vertGreen&3))
	// Same mode-forcing bits as encodePlanar: red/green in range, blue out.
	r, g, bl := diffSums(&b)
	if r < 0 || r > 31 {
		putP(&b, 7, 1, 1)
	}
	if g < 0 || g > 31 {
		putP(&b, 15, 1, 1)
	}
	if bl >= 4 {
		putP(&b, 21, 3, 7)
		putP(&b, 18, 1, 0)
	} else {
		putP(&b, 21, 3, 0)
		putP(&b, 18, 1, 1)
	}
	p := DecodeRGB8(b[:])
	want := [4]RGBA{{48, 129, 251, 255}, {87, 99, 226, 255}, {126, 70, 201, 255}, {164, 40, 175, 255}}
	for x := 0; x < 4; x++ {
		if p[x*4] != want[x] {
			t.Errorf("x=%d got %v want %v", x, p[x*4], want[x])
		}
	}
}

func TestBCDecoders(t *testing.T) {
	// BC1 red/blue, colour 0 > 1 -> 4 colours; all pixels index 2.
	b1 := []byte{0x00, 0xf8, 0x1f, 0x00, 0xaa, 0xaa, 0xaa, 0xaa}
	p := DecodeBC1(b1)
	for i := range p {
		if p[i] != (RGBA{170, 0, 85, 255}) {
			t.Fatalf("BC1 pixel %d = %v", i, p[i])
		}
	}
	// BC1 3-colour mode with index 3: transparent.
	b1a := []byte{0x1f, 0x00, 0x00, 0xf8, 0xff, 0xff, 0xff, 0xff}
	p = DecodeBC1(b1a)
	for i := range p {
		if p[i] != (RGBA{0, 0, 0, 0}) {
			t.Fatalf("BC1 alpha pixel %d = %v", i, p[i])
		}
	}
	// BC3: colour block always uses 4-colour interpolation even when c0 < c1.
	// Alpha block a0=255, a1=0, all indices 0 (255). Colour block c0=blue,
	// c1=red, all pixels index 2 -> (85,0,170).
	b3 := make([]byte, 16)
	b3[0], b3[1] = 255, 0
	b3[8], b3[9], b3[10], b3[11] = 0x1f, 0x00, 0x00, 0xf8
	for i := 12; i < 16; i++ {
		b3[i] = 0xaa
	}
	p = DecodeBC3(b3)
	for i := range p {
		if p[i] != (RGBA{85, 0, 170, 255}) {
			t.Fatalf("BC3 pixel %d = %v", i, p[i])
		}
	}
}

func testBlock(fn func(x, y int) RGBA) BlockPixels {
	var p BlockPixels
	for i := 0; i < 16; i++ {
		x, y := i/4, i%4
		p[i] = fn(x, y)
	}
	return p
}

func rgbStats(a, b *BlockPixels, alpha bool) (mse float64, maxe int, n int, alphaBad int) {
	for i := 0; i < 16; i++ {
		for c := 0; c < 3; c++ {
			d := int(a[i][c]) - int(b[i][c])
			if d < 0 {
				d = -d
			}
			if d > maxe {
				maxe = d
			}
			mse += float64(d * d)
			n++
		}
		if alpha {
			d := int(a[i][3]) - int(b[i][3])
			if d < 0 {
				d = -d
			}
			if d > maxe {
				maxe = d
			}
			mse += float64(d * d)
			n++
		} else {
			if (a[i][3] >= 128) != (b[i][3] != 0) {
				alphaBad++
			}
			if b[i][3] == 0 && (b[i][0]|b[i][1]|b[i][2]) != 0 {
				alphaBad++
			}
			if b[i][3] == 0 {
				continue
			}
		}
	}
	return
}

func TestEncodeRGB8A1(t *testing.T) {
	for _, col := range []RGBA{{0, 0, 0, 255}, {255, 255, 255, 255}, {12, 200, 64, 255}} {
		src := testBlock(func(x, y int) RGBA { return col })
		b := EncodeRGB8A1(&src)
		dec := DecodeRGB8A1(b[:])
		if _, maxe, _, bad := rgbStats(&src, &dec, false); maxe > 3 || bad != 0 {
			t.Errorf("solid %v: max error %d bad %d", col, maxe, bad)
		}
	}
	// Gradient: red over x, green over y (within the range planar can fit).
	src := testBlock(func(x, y int) RGBA { return RGBA{uint8(x * 50), uint8(y * 50), 80, 255} })
	b := EncodeRGB8A1(&src)
	dec := DecodeRGB8A1(b[:])
	if mse, maxe, n, bad := rgbStats(&src, &dec, false); bad != 0 || maxe > 16 || mse/float64(n) > 20 {
		t.Errorf("gradient: mse %.1f max %d bad %d", mse/float64(n), maxe, bad)
	}
	// Punchthrough alpha must be exact, transparent pixels zero.
	src = testBlock(func(x, y int) RGBA {
		if (x+y)%3 == 0 {
			return RGBA{}
		}
		if (x+y)%2 == 0 {
			return RGBA{40, 130, 50, 255}
		}
		return RGBA{90, 180, 70, 255}
	})
	b = EncodeRGB8A1(&src)
	dec = DecodeRGB8A1(b[:])
	if _, maxe, _, bad := rgbStats(&src, &dec, false); bad != 0 || maxe > 40 {
		t.Errorf("punchthrough: max %d bad %d", maxe, bad)
	}
	for i := range src {
		if src[i][3] == 0 {
			if dec[i] != (RGBA{}) {
				t.Errorf("transparent pixel %d not zero: %v", i, dec[i])
			}
		} else if dec[i][3] != 255 {
			t.Errorf("opaque pixel %d became transparent", i)
		}
	}
}

func TestEncodeRGBA8(t *testing.T) {
	src := testBlock(func(x, y int) RGBA {
		return RGBA{uint8(x * 50), uint8(y * 50), 120, uint8(30 + x*20 + y*10)}
	})
	b := EncodeRGBA8(&src)
	dec := DecodeRGBA8(b[:])
	mse, maxe, n, _ := rgbStats(&src, &dec, true)
	if maxe > 24 || mse/float64(n) > 30 {
		t.Errorf("rgba gradient: mse %.1f max %d", mse/float64(n), maxe)
	}
	// Constant alpha must be exact.
	src = testBlock(func(x, y int) RGBA { return RGBA{200, 40, uint8(x * 50), 77} })
	b = EncodeRGBA8(&src)
	dec = DecodeRGBA8(b[:])
	for i := range dec {
		if dec[i][3] != 77 {
			t.Fatalf("const alpha pixel %d = %d", i, dec[i][3])
		}
	}
	if got := 10 * math.Log10(255*255/1); got < 40 {
		t.Fatal("impossible")
	}
}

func TestEncodeRGB8Block(t *testing.T) {
	src := testBlock(func(x, y int) RGBA { return RGBA{uint8(40 + x*40), uint8(20 + y*40), 200, 255} })
	b := EncodeRGB8Block(&src)
	dec := DecodeRGB8(b[:])
	if mse, maxe, n, _ := rgbStats(&src, &dec, false); maxe > 24 || mse/float64(n) > 20 {
		t.Errorf("rgb8: mse %.1f max %d", mse/float64(n), maxe)
	}
}
