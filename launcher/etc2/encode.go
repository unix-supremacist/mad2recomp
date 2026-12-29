package etc2

import "math"

// putP puts the low n bits of v at little-endian memory bit position p.
// Positions 0..31 are the four header bytes q0..q3; positions 32..63 cover
// q4..q7 (planar uses all 64; other modes put selectors there separately).
func putP(b *[8]byte, p, n int, v uint32) {
	for i := 0; i < n; i++ {
		if (v>>uint(i))&1 != 0 {
			pos := p + i
			b[pos/8] |= 1 << uint(pos%8)
		}
	}
}

func getP(b *[8]byte, p, n int) int {
	v := 0
	for i := 0; i < n; i++ {
		pos := p + i
		if b[pos/8]&(1<<uint(pos%8)) != 0 {
			v |= 1 << uint(i)
		}
	}
	return v
}

// putSelectors writes the 16 two-bit selectors (letter order) as the
// standard ETC2 selector word: MSB plane in q4,q5 and LSB plane in q6,q7
// (each plane big-endian, pixel a at its least significant bit).
func putSelectors(b *[8]byte, sel *[16]uint8) {
	var msb, lsb uint16
	for i := 0; i < 16; i++ {
		if sel[i]&1 != 0 {
			lsb |= 1 << uint(i)
		}
		if sel[i]&2 != 0 {
			msb |= 1 << uint(i)
		}
	}
	b[4] = byte(msb >> 8)
	b[5] = byte(msb)
	b[6] = byte(lsb >> 8)
	b[7] = byte(lsb)
}

// diffFields returns R1/Rd, G1/Gd, B1/Bd and sums as the differential mode
// (or the mode detector) reads the header bytes.
func diffSums(b *[8]byte) (r, g, bl int) {
	r1 := getP(b, 3, 5)
	rd := sign3(getP(b, 0, 3))
	g1 := getP(b, 11, 5)
	gd := sign3(getP(b, 8, 3))
	b1 := getP(b, 19, 5)
	bd := sign3(getP(b, 16, 3))
	return r1 + rd, g1 + gd, b1 + bd
}

func sqErrRGB(c RGBA, p [3]int) int {
	dr := int(c[0]) - p[0]
	dg := int(c[1]) - p[1]
	db := int(c[2]) - p[2]
	return dr*dr + dg*dg + db*db
}

func clampPal(c [3]int, mod int) [3]int {
	return [3]int{
		clamp8Int(c[0] + mod),
		clamp8Int(c[1] + mod),
		clamp8Int(c[2] + mod),
	}
}

// evalPalette picks the best selector for every pixel of a candidate palette.
// punch: block has transparent pixels (RGB8A1 with opaque flag 0); pixels with
// alpha 0 are forced to selector 2 and do not contribute RGB error, and opaque
// pixels may only use selectors 0, 1 and 3.
func evalPalette(src *BlockPixels, pal *[4][3]int, punch bool, sel *[16]uint8) (err int) {
	if !punch {
		p0, p1, p2, p3 := pal[0], pal[1], pal[2], pal[3]
		for i := 0; i < 16; i++ {
			r, g, b := int(src[i][0]), int(src[i][1]), int(src[i][2])
			dr, dg, db := r-p0[0], g-p0[1], b-p0[2]
			be, best := dr*dr+dg*dg+db*db, uint8(0)
			dr, dg, db = r-p1[0], g-p1[1], b-p1[2]
			if e := dr*dr + dg*dg + db*db; e < be {
				be, best = e, 1
			}
			dr, dg, db = r-p2[0], g-p2[1], b-p2[2]
			if e := dr*dr + dg*dg + db*db; e < be {
				be, best = e, 2
			}
			dr, dg, db = r-p3[0], g-p3[1], b-p3[2]
			if e := dr*dr + dg*dg + db*db; e < be {
				be, best = e, 3
			}
			sel[i] = best
			err += be
		}
		return
	}
	for i := 0; i < 16; i++ {
		if src[i][3] < 128 {
			sel[i] = 2
			continue
		}
		r, g, b := int(src[i][0]), int(src[i][1]), int(src[i][2])
		dr, dg, db := r-pal[0][0], g-pal[0][1], b-pal[0][2]
		be, best := dr*dr+dg*dg+db*db, uint8(0)
		dr, dg, db = r-pal[1][0], g-pal[1][1], b-pal[1][2]
		if e := dr*dr + dg*dg + db*db; e < be {
			be, best = e, 1
		}
		dr, dg, db = r-pal[3][0], g-pal[3][1], b-pal[3][2]
		if e := dr*dr + dg*dg + db*db; e < be {
			be, best = e, 3
		}
		sel[i] = best
		err += be
	}
	return
}

// evalPaletteTrunc is evalPalette for palettes that store only 3 channels per
// entry; it avoids copying for speed in the hot path.
func evalPaletteEntry(src *BlockPixels, pal [4][3]int, punch bool, sel *[16]uint8) (err int) {
	return evalPalette(src, &pal, punch, sel)
}

// ---- planar ----

func encodePlanar(src *BlockPixels) (b [8]byte, err int) {
	var sum [3]int
	var sx, sy [3]int
	for i := 0; i < 16; i++ {
		x, y := i/4, i%4
		for c := 0; c < 3; c++ {
			v := int(src[i][c])
			sum[c] += v
			sx[c] += x * v
			sy[c] += y * v
		}
	}
	var q [3][3]int // q[channel][origin/horiz/vert]
	for c := 0; c < 3; c++ {
		s, xx, yy := float64(sum[c]), float64(sx[c]), float64(sy[c])
		a := (23.0/80.0)*s - (3.0/40.0)*(xx+yy)
		h := (-1.0/80.0)*s + (1.0/8.0)*xx - (3.0/40.0)*yy
		v := (-1.0/80.0)*s - (3.0/40.0)*xx + (1.0/8.0)*yy
		maxq := 63.0
		if c == 1 {
			maxq = 127.0
		}
		quant := func(f float64) int {
			q := int(math.Round(f * maxq / 255.0))
			if q < 0 {
				q = 0
			} else if int(maxq) < q {
				q = int(maxq)
			}
			return q
		}
		q[c][0], q[c][1], q[c][2] = quant(a), quant(h), quant(v)
	}
	originRed, originGreen, originBlue := q[0][0], q[1][0], q[2][0]
	horizRed, horizGreen, horizBlue := q[0][1], q[1][1], q[2][1]
	vertRed, vertGreen, vertBlue := q[0][2], q[1][2], q[2][2]

	putP(&b, 0, 1, uint32(originGreen>>6))
	putP(&b, 1, 6, uint32(originRed))
	// detect1: p7
	putP(&b, 8, 1, uint32(originBlue>>5))
	putP(&b, 9, 6, uint32(originGreen))
	// detect2: p15
	putP(&b, 16, 2, uint32((originBlue>>1)&3))
	// detect4: p18
	putP(&b, 19, 2, uint32((originBlue>>3)&3))
	// detect3: p21..23
	putP(&b, 24, 1, uint32(horizRed&1))
	putP(&b, 25, 1, 1) // diff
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

	// Force the mode detector into planar: red and green sums in [0,31],
	// blue sum out of range (same procedure as etc2comp).
	putP(&b, 7, 1, 0)
	putP(&b, 15, 1, 0)
	putP(&b, 18, 1, 0)
	putP(&b, 21, 3, 0)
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

	// Evaluate the quantized plane.
	r0, g0, b0 := ext6(originRed), ext7(originGreen), ext6(originBlue)
	rh, gh, bh := ext6(horizRed), ext7(horizGreen), ext6(horizBlue)
	rv, gv, bv := ext6(vertRed), ext7(vertGreen), ext6(vertBlue)
	for i := 0; i < 16; i++ {
		x, y := i/4, i%4
		rr := clamp8Int((x*(rh-r0) + y*(rv-r0) + 4*r0 + 2) >> 2)
		gg := clamp8Int((x*(gh-g0) + y*(gv-g0) + 4*g0 + 2) >> 2)
		bb := clamp8Int((x*(bh-b0) + y*(bv-b0) + 4*b0 + 2) >> 2)
		err += sqErrRGB(src[i], [3]int{rr, gg, bb})
	}
	return
}

// ---- differential / individual subblock fitting ----

// subIndices returns the 8 pixel indices of subblock sub for flip.
func subIndices(flip, sub int, out *[8]int) {
	j := 0
	for i := 0; i < 16; i++ {
		x, y := i/4, i%4
		// flip=0: two 2x4 subblocks side by side (x/2); flip=1: 4x2 top/bottom (y/2)
		s := 0
		if flip == 0 {
			s = x / 2
		} else {
			s = y / 2
		}
		if s == sub {
			out[j] = i
			j++
		}
	}
}

func quantBits(avg, bits int) int {
	maxq := (1 << uint(bits)) - 1
	q := (avg*maxq + 127) / 255
	if q < 0 {
		q = 0
	} else if q > maxq {
		q = maxq
	}
	return q
}

// evalSubFixed evaluates one subblock for a fixed base (already extended to 8
// bits per channel) and table. Returns selectors for the 8 pixels and error.
func evalSubFixed(src *BlockPixels, idx *[8]int, base [3]int, table int, punch bool) (sel [8]uint8, err int) {
	mods := etc2Mods[table]
	var pal [4][3]int
	if punch {
		bmod := mods[1]
		for c := 0; c < 3; c++ {
			pal[0][c] = base[c]
			pal[1][c] = clamp8Int(base[c] + bmod)
			pal[3][c] = clamp8Int(base[c] - bmod)
		}
	} else {
		for s := 0; s < 4; s++ {
			m := mods[s]
			pal[s][0] = clamp8Int(base[0] + m)
			pal[s][1] = clamp8Int(base[1] + m)
			pal[s][2] = clamp8Int(base[2] + m)
		}
	}
	if !punch {
		p0, p1, p2, p3 := pal[0], pal[1], pal[2], pal[3]
		for j, pi := range idx {
			r, g, b := int(src[pi][0]), int(src[pi][1]), int(src[pi][2])
			dr, dg, db := r-p0[0], g-p0[1], b-p0[2]
			be, best := dr*dr+dg*dg+db*db, uint8(0)
			dr, dg, db = r-p1[0], g-p1[1], b-p1[2]
			if e := dr*dr + dg*dg + db*db; e < be {
				be, best = e, 1
			}
			dr, dg, db = r-p2[0], g-p2[1], b-p2[2]
			if e := dr*dr + dg*dg + db*db; e < be {
				be, best = e, 2
			}
			dr, dg, db = r-p3[0], g-p3[1], b-p3[2]
			if e := dr*dr + dg*dg + db*db; e < be {
				be, best = e, 3
			}
			sel[j] = best
			err += be
		}
		return
	}
	for j, pi := range idx {
		if src[pi][3] < 128 {
			sel[j] = 2
			continue
		}
		r, g, b := int(src[pi][0]), int(src[pi][1]), int(src[pi][2])
		dr, dg, db := r-pal[0][0], g-pal[0][1], b-pal[0][2]
		be, best := dr*dr+dg*dg+db*db, uint8(0)
		dr, dg, db = r-pal[1][0], g-pal[1][1], b-pal[1][2]
		if e := dr*dr + dg*dg + db*db; e < be {
			be, best = e, 1
		}
		dr, dg, db = r-pal[3][0], g-pal[3][1], b-pal[3][2]
		if e := dr*dr + dg*dg + db*db; e < be {
			be, best = e, 3
		}
		sel[j] = best
		err += be
	}
	return
}

// bestTableForBase chooses the best of the modifier tables for a fixed base
// color. The tables are log-spaced, so only the table near the largest pixel
// deviation from the base and its neighbours can be best.
func bestTableForBase(src *BlockPixels, idx *[8]int, base [3]int, punch bool) (int, [8]uint8, int) {
	maxDev := 0
	for _, pi := range idx {
		if punch && src[pi][3] < 128 {
			continue
		}
		for c := 0; c < 3; c++ {
			d := int(src[pi][c]) - base[c]
			if d < 0 {
				d = -d
			}
			if d > maxDev {
				maxDev = d
			}
		}
	}
	t0 := 0
	if punch {
		// modifiers are 0 / +/- b
		bs := [8]int{8, 17, 29, 42, 60, 80, 106, 183}
		for t := 1; t < 8; t++ {
			if absInt(bs[t]-maxDev) < absInt(bs[t0]-maxDev) {
				t0 = t
			}
		}
	} else {
		ms := [8]int{8, 17, 29, 42, 60, 80, 106, 183}
		for t := 1; t < 8; t++ {
			if absInt(ms[t]-maxDev) < absInt(ms[t0]-maxDev) {
				t0 = t
			}
		}
	}
	bestErr := math.MaxInt
	bestTable := 0
	var bestSel [8]uint8
	lo, hi := t0-1, t0+1
	if lo < 0 {
		lo = 0
	}
	if hi > 7 {
		hi = 7
	}
	for t := lo; t <= hi; t++ {
		s, e := evalSubFixed(src, idx, base, t, punch)
		if e < bestErr {
			bestErr, bestTable, bestSel = e, t, s
		}
	}
	return bestTable, bestSel, bestErr
}

// fitSub constrains the base to bits bits per channel and searches tables and
// a small neighbourhood of the average.
func fitSub(src *BlockPixels, idx *[8]int, bits int, punch bool) (q [3]int, table int, sel [8]uint8, err int) {
	var sum [3]int
	n := 0
	for _, pi := range idx {
		if punch && src[pi][3] < 128 {
			continue
		}
		for c := 0; c < 3; c++ {
			sum[c] += int(src[pi][c])
		}
		n++
	}
	if n == 0 {
		return q, 0, [8]uint8{2, 2, 2, 2, 2, 2, 2, 2}, 0
	}
	for c := 0; c < 3; c++ {
		avg := (sum[c] + n/2) / n
		q[c] = quantBits(avg, bits)
	}
	table, sel, err = bestTableForBase(src, idx, extendBase(q, bits), punch)
	return
}

func extendBase(q [3]int, bits int) [3]int {
	if bits == 5 {
		return [3]int{ext5(q[0]), ext5(q[1]), ext5(q[2])}
	}
	return [3]int{ext4(q[0]), ext4(q[1]), ext4(q[2])}
}

// encodeDifferential returns the best differential block and its error, or
// ok=false if the block cannot use differential mode? Differential always has
// a valid encoding if bases are projected into the delta range.
// chooseFlip picks the subblock split (0 = left/right, 1 = top/bottom) whose
// two halves have the smaller total variance around their average colors.
func chooseFlip(src *BlockPixels, punch bool) int {
	var sumLR, sumTB [2][3]int
	var sqLR, sqTB [2]int
	var cntLR, cntTB [2]int
	for i := 0; i < 16; i++ {
		if punch && src[i][3] < 128 {
			continue
		}
		x, y := i/4, i%4
		r, g, b := int(src[i][0]), int(src[i][1]), int(src[i][2])
		sq := r*r + g*g + b*b
		sl := 0
		if x >= 2 {
			sl = 1
		}
		st := 0
		if y >= 2 {
			st = 1
		}
		cntLR[sl]++
		cntTB[st]++
		sumLR[sl][0] += r
		sumLR[sl][1] += g
		sumLR[sl][2] += b
		sumTB[st][0] += r
		sumTB[st][1] += g
		sumTB[st][2] += b
		sqLR[sl] += sq
		sqTB[st] += sq
	}
	varLR := 0
	varTB := 0
	for s := 0; s < 2; s++ {
		if cntLR[s] > 0 {
			varLR += cntLR[s]*sqLR[s] - sumLR[s][0]*sumLR[s][0] - sumLR[s][1]*sumLR[s][1] - sumLR[s][2]*sumLR[s][2]
		}
		if cntTB[s] > 0 {
			varTB += cntTB[s]*sqTB[s] - sumTB[s][0]*sumTB[s][0] - sumTB[s][1]*sumTB[s][1] - sumTB[s][2]*sumTB[s][2]
		}
	}
	if varTB < varLR {
		return 1
	}
	return 0
}

func encodeDifferential(src *BlockPixels, punch bool, opaqueBit int) (best [8]byte, bestErr int, validBest, ok bool) {
	bestErr = math.MaxInt
	flip := chooseFlip(src, punch)
	var ia, ib [8]int
	subIndices(flip, 0, &ia)
	subIndices(flip, 1, &ib)
	qa, ta, sa, ea := fitSub(src, &ia, 5, punch)
	qb, tb, sb, eb := fitSub(src, &ib, 5, punch)
	// Differential demands qb = qa + d, d in [-4,3].
	valid := true
	for c := 0; c < 3; c++ {
		d := qb[c] - qa[c]
		if d < -4 || d > 3 {
			valid = false
		}
	}
	if !valid {
		// Project both bases into the allowed delta range, then refit tables/selectors.
		for c := 0; c < 3; c++ {
			d := qb[c] - qa[c]
			if d > 3 {
				shift := (d - 3 + 1) / 2
				qa[c] += shift
				qb[c] = qa[c] + 3
			} else if d < -4 {
				shift := (d + 4) / 2
				qa[c] += shift
				qb[c] = qa[c] - 4
			}
			if qa[c] < 0 {
				qa[c] = 0
			}
			if qa[c] > 31 {
				qa[c] = 31
			}
			if qb[c] < 0 {
				qb[c] = 0
			}
			if qb[c] > 31 {
				qb[c] = 31
			}
			if qb[c]-qa[c] > 3 {
				qb[c] = qa[c] + 3
			}
			if qb[c]-qa[c] < -4 {
				qb[c] = qa[c] - 4
			}
		}
		ba, bb := extendBase(qa, 5), extendBase(qb, 5)
		ta, sa, ea = bestTableForBase(src, &ia, ba, punch)
		tb, sb, eb = bestTableForBase(src, &ib, bb, punch)
	}
	e := ea + eb
	validBest = valid
	var b [8]byte
	putP(&b, 0, 3, uint32((qb[0]-qa[0])&7))
	putP(&b, 3, 5, uint32(qa[0]))
	putP(&b, 8, 3, uint32((qb[1]-qa[1])&7))
	putP(&b, 11, 5, uint32(qa[1]))
	putP(&b, 16, 3, uint32((qb[2]-qa[2])&7))
	putP(&b, 19, 5, uint32(qa[2]))
	putP(&b, 24, 1, uint32(flip))
	putP(&b, 25, 1, uint32(opaqueBit))
	putP(&b, 26, 3, uint32(tb))
	putP(&b, 29, 3, uint32(ta))
	var all [16]uint8
	for j, pi := range ia {
		all[pi] = sa[j]
	}
	for j, pi := range ib {
		all[pi] = sb[j]
	}
	putSelectors(&b, &all)
	return b, e, validBest, true
}

// encodeIndividual returns the best individual-mode block and its error.
func encodeIndividual(src *BlockPixels) (best [8]byte, bestErr int) {
	flip := chooseFlip(src, false)
	var ia, ib [8]int
	subIndices(flip, 0, &ia)
	subIndices(flip, 1, &ib)
	qa, ta, sa, ea := fitSub(src, &ia, 4, false)
	qb, tb, sb, eb := fitSub(src, &ib, 4, false)
	bestErr = ea + eb
	var b [8]byte
	putP(&b, 0, 4, uint32(qb[0]))
	putP(&b, 4, 4, uint32(qa[0]))
	putP(&b, 8, 4, uint32(qb[1]))
	putP(&b, 12, 4, uint32(qa[1]))
	putP(&b, 16, 4, uint32(qb[2]))
	putP(&b, 20, 4, uint32(qa[2]))
	putP(&b, 24, 1, uint32(flip))
	putP(&b, 25, 1, 0) // diff/individual selector: 0 = individual
	putP(&b, 26, 3, uint32(tb))
	putP(&b, 29, 3, uint32(ta))
	var all [16]uint8
	for j, pi := range ia {
		all[pi] = sa[j]
	}
	for j, pi := range ib {
		all[pi] = sb[j]
	}
	putSelectors(&b, &all)
	return b, bestErr
}

// ---- T / H modes ----

type opaqueLuma struct {
	idx  int
	luma int
}

// thBaseColors splits the opaque pixels into two clusters along luma and
// returns their average colors quantized to 4 bits, their luma ranges and the
// count of opaque pixels.
func thBaseColors(src *BlockPixels, punch bool) (left, right [3]int, nOpaque, lRange, rRange int) {
	var list [16]opaqueLuma
	for i := 0; i < 16; i++ {
		if punch && src[i][3] < 128 {
			continue
		}
		l := 38*int(src[i][0]) + 76*int(src[i][1]) + 14*int(src[i][2])
		list[nOpaque] = opaqueLuma{i, l}
		nOpaque++
	}
	if nOpaque == 0 {
		return
	}
	// insertion sort by luma
	for i := 1; i < nOpaque; i++ {
		for j := i; j > 0 && list[j].luma < list[j-1].luma; j-- {
			list[j], list[j-1] = list[j-1], list[j]
		}
	}
	if nOpaque == 1 {
		e := list[0]
		q := [3]int{quantBits(int(src[e.idx][0]), 4), quantBits(int(src[e.idx][1]), 4), quantBits(int(src[e.idx][2]), 4)}
		return q, q, nOpaque, 0, 0
	}
	bestSplit, bestCost := 1, math.MaxInt
	for s := 1; s < nOpaque; s++ {
		cost := (list[s-1].luma - list[0].luma) + (list[nOpaque-1].luma - list[s].luma)
		// Prefer a balanced split when luma ranges are equal.
		if cost < bestCost || (cost == bestCost && absInt(s-nOpaque/2) < absInt(bestSplit-nOpaque/2)) {
			bestCost, bestSplit = cost, s
		}
	}
	lRange = list[bestSplit-1].luma - list[0].luma
	rRange = list[nOpaque-1].luma - list[bestSplit].luma
	var sl, sr [3]int
	for i := 0; i < nOpaque; i++ {
		e := list[i]
		dst := &sl
		if i >= bestSplit {
			dst = &sr
		}
		for c := 0; c < 3; c++ {
			dst[c] += int(src[e.idx][c])
		}
	}
	for c := 0; c < 3; c++ {
		left[c] = quantBits((sl[c]+bestSplit/2)/bestSplit, 4)
		right[c] = quantBits((sr[c]+(nOpaque-bestSplit)/2)/(nOpaque-bestSplit), 4)
	}
	return
}

func absInt(v int) int {
	if v < 0 {
		return -v
	}
	return v
}

func clamp3(c [3]int) [3]int {
	return [3]int{clamp8Int(c[0]), clamp8Int(c[1]), clamp8Int(c[2])}
}

func add3(c [3]int, d int) [3]int {
	return [3]int{clamp8Int(c[0] + d), clamp8Int(c[1] + d), clamp8Int(c[2] + d)}
}

func encodeT(src *BlockPixels, punch bool, opaqueBit int, q0, q1 [3]int, n int) (best [8]byte, bestErr int) {
	bestErr = math.MaxInt
	if n == 0 {
		// All transparent: any valid block with all selector 2; use T with zero colors.
		var b [8]byte
		putP(&b, 25, 1, 0)
		putP(&b, 5, 3, 0)
		putP(&b, 2, 1, 1)
		var sel [16]uint8
		for i := range sel {
			sel[i] = 2
		}
		putSelectors(&b, &sel)
		return b, 0
	}
	c0, c1 := extendBase(q0, 4), extendBase(q1, 4)
	for dist := 0; dist < 8; dist++ {
		d := thDistances[dist]
		pal := [4][3]int{
			c0,
			add3(c1, d),
			c1,
			add3(c1, -d),
		}
		var sel [16]uint8
		err := evalPalette(src, &pal, punch, &sel)
		if err < bestErr {
			var b [8]byte
			putP(&b, 0, 2, uint32((c0[0]>>4)&3))  // red1b
			putP(&b, 2, 1, 0)                     // detect2
			putP(&b, 3, 2, uint32((c0[0]>>4)>>2)) // red1a
			putP(&b, 5, 3, 0)                     // detect1
			putP(&b, 8, 4, uint32((c0[2]>>4)&15))
			putP(&b, 12, 4, uint32((c0[1]>>4)&15))
			putP(&b, 16, 4, uint32((c1[1]>>4)&15))
			putP(&b, 20, 4, uint32((c1[0]>>4)&15))
			putP(&b, 24, 1, uint32(dist&1))
			putP(&b, 25, 1, uint32(opaqueBit))
			putP(&b, 26, 2, uint32(dist>>1))
			putP(&b, 28, 4, uint32((c1[2]>>4)&15))
			// Force red overflow like etc2comp's SetEncodingBits_T.
			r, _, _ := diffSums(&b)
			if r >= 4 {
				putP(&b, 5, 3, 7)
				putP(&b, 2, 1, 0)
			} else {
				putP(&b, 5, 3, 0)
				putP(&b, 2, 1, 1)
			}
			putSelectors(&b, &sel)
			best, bestErr = b, err
		}
	}
	return
}

func encodeH(src *BlockPixels, punch bool, opaqueBit int, ql, qr [3]int, n int) (best [8]byte, bestErr int) {
	bestErr = math.MaxInt
	if n == 0 {
		return encodeT(src, punch, opaqueBit, ql, qr, n)
	}
	cl, cr := extendBase(ql, 4), extendBase(qr, 4)
	vl := (cl[0]>>4)<<16 | (cl[1]>>4)<<8 | (cl[2] >> 4)
	vr := (cr[0]>>4)<<16 | (cr[1]>>4)<<8 | (cr[2] >> 4)
	for dist := 0; dist < 8; dist++ {
		lsb := dist & 1
		var c1, c2 [3]int
		if vl == vr {
			if lsb == 0 {
				continue
			}
			c1, c2 = cl, cr
		} else if (vl >= vr) == (lsb == 1) {
			c1, c2 = cl, cr
		} else {
			c1, c2 = cr, cl
		}
		d := thDistances[dist]
		pal := [4][3]int{
			add3(c1, d),
			add3(c1, -d),
			add3(c2, d),
			add3(c2, -d),
		}
		var sel [16]uint8
		err := evalPalette(src, &pal, punch, &sel)
		if err < bestErr {
			var b [8]byte
			r1, g1, b1 := (c1[0]>>4)&15, (c1[1]>>4)&15, (c1[2]>>4)&15
			r2, g2, b2 := (c2[0]>>4)&15, (c2[1]>>4)&15, (c2[2]>>4)&15
			putP(&b, 0, 3, uint32(g1>>1))
			putP(&b, 3, 4, uint32(r1))
			putP(&b, 7, 1, 0) // detect1
			putP(&b, 8, 2, uint32((b1>>1)&3))
			putP(&b, 10, 1, 0) // detect3
			putP(&b, 11, 1, uint32((b1>>3)&1))
			putP(&b, 12, 1, uint32(g1&1))
			putP(&b, 13, 3, 0) // detect2
			putP(&b, 16, 3, uint32(g2>>1))
			putP(&b, 19, 4, uint32(r2))
			putP(&b, 23, 1, uint32(b1&1))
			putP(&b, 24, 1, uint32(dist&1)) // db
			putP(&b, 25, 1, uint32(opaqueBit))
			putP(&b, 26, 1, uint32((dist>>2)&1)) // da
			putP(&b, 27, 4, uint32(b2))
			putP(&b, 31, 1, uint32(g2&1))
			// Force red in range and green out of range.
			rs, gs, _ := diffSums(&b)
			if rs < 0 || rs > 31 {
				putP(&b, 7, 1, 1)
			}
			if gs >= 4 {
				putP(&b, 13, 3, 7)
				putP(&b, 10, 1, 0)
			} else {
				putP(&b, 13, 3, 0)
				putP(&b, 10, 1, 1)
			}
			putSelectors(&b, &sel)
			best, bestErr = b, err
		}
	}
	return
}

// encodeColor chooses the best ETC2 RGB block for src. For RGB8A1:
// allowIndividual=false; punch=true when the block has transparent pixels
// (opaque bit clear), otherwise punch=false and opaqueBit=1.
func encodeColor(src *BlockPixels, allowIndividual, punch bool, opaqueBit int) (best [8]byte, bestErr int) {
	bestErr = math.MaxInt
	if !punch {
		b, e := encodePlanar(src)
		if e < bestErr {
			best, bestErr = b, e
		}
	}
	diffValid := false
	if b, e, valid, ok := encodeDifferential(src, punch, opaqueBit); ok {
		if e < bestErr {
			best, bestErr = b, e
			diffValid = valid
		}
	}
	if allowIndividual && !diffValid {
		if b, e := encodeIndividual(src); e < bestErr {
			best, bestErr = b, e
		}
	}
	ql, qr, n, lRange, rRange := thBaseColors(src, punch)
	if n == 0 {
		b, e := encodeT(src, punch, opaqueBit, ql, qr, n)
		return b, e
	}
	tMode := lRange >= rRange && lRange >= 2*rRange || rRange > lRange && rRange >= 2*lRange
	if tMode {
		if lRange <= rRange {
			if b, e := encodeT(src, punch, opaqueBit, ql, qr, n); e < bestErr {
				best, bestErr = b, e
			}
		} else {
			if b, e := encodeT(src, punch, opaqueBit, qr, ql, n); e < bestErr {
				best, bestErr = b, e
			}
		}
	} else {
		if b, e := encodeH(src, punch, opaqueBit, ql, qr, n); e < bestErr {
			best, bestErr = b, e
		}
	}
	return
}

// EncodeRGB8A1 encodes a 4x4 block as VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK.
// Pixels with alpha < 128 become transparent; if none is transparent the block
// is encoded as opaque.
func EncodeRGB8A1(src *BlockPixels) [8]byte {
	punch := false
	for i := 0; i < 16; i++ {
		if src[i][3] < 128 {
			punch = true
			break
		}
	}
	opaqueBit := 1
	if punch {
		opaqueBit = 0
	}
	b, _ := encodeColor(src, false, punch, opaqueBit)
	return b
}

// EncodeRGB8Block encodes a 4x4 block as VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK.
func EncodeRGB8Block(src *BlockPixels) [8]byte {
	b, _ := encodeColor(src, true, false, 1)
	return b
}

// EncodeRGBA8 encodes a 4x4 block as VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
// EAC alpha block (bytes 0..7) followed by ETC2 RGB8 (bytes 8..15).
func EncodeRGBA8(src *BlockPixels) [16]byte {
	var out [16]byte
	ab := encodeAlpha(src)
	copy(out[0:8], ab[:])
	cb, _ := encodeColor(src, true, false, 1)
	copy(out[8:16], cb[:])
	return out
}

func nearestAlpha(v int, pal *[8]int) (int, int) {
	d := v - pal[0]
	be, best := d*d, 0
	d = v - pal[1]
	if e := d * d; e < be {
		be, best = e, 1
	}
	d = v - pal[2]
	if e := d * d; e < be {
		be, best = e, 2
	}
	d = v - pal[3]
	if e := d * d; e < be {
		be, best = e, 3
	}
	d = v - pal[4]
	if e := d * d; e < be {
		be, best = e, 4
	}
	d = v - pal[5]
	if e := d * d; e < be {
		be, best = e, 5
	}
	d = v - pal[6]
	if e := d * d; e < be {
		be, best = e, 6
	}
	d = v - pal[7]
	if e := d * d; e < be {
		be, best = e, 7
	}
	return best, be
}

// ---- EAC alpha ----

var eacRange = func() (r [16]int) {
	for t := 0; t < 16; t++ {
		r[t] = 0x100FF / (1 + eacMods[t][7] - eacMods[t][3])
	}
	return
}()

func encodeAlpha(src *BlockPixels) [8]byte {
	var a [16]int
	minv, maxv := 255, 0
	same := true
	for i := 0; i < 16; i++ {
		v := int(src[i][3])
		a[i] = v
		if v < minv {
			minv = v
		}
		if v > maxv {
			maxv = v
		}
		if v != a[0] {
			same = false
		}
	}
	if same {
		var out [8]byte
		out[0] = uint8(a[0])
		out[1] = 1<<4 | 13 // multiplier 1, table 13, index 4 gives modifier 0
		var idx uint64
		for i := 0; i < 16; i++ {
			idx |= 4 << uint(45-3*i)
		}
		for i := 0; i < 6; i++ {
			out[2+i] = byte(idx >> uint(40-8*i))
		}
		return out
	}
	bestErr := math.MaxInt
	bestBase, bestMul, bestTab := 0, 1, 0
	var bestIdx [16]int
	rng := maxv - minv
	mid := minv + rng/2
	var pal [8]int
	for t := 0; t < 16; t++ {
		mul := ((rng * eacRange[t]) >> 16) + 1
		if mul > 15 {
			mul = 15
		}
		base := mid
		for j := 0; j < 8; j++ {
			pal[j] = clamp8Int(base + eacMods[t][j]*mul)
		}
		err := 0
		var idx [16]int
		for i := 0; i < 16; i++ {
			bs, be := nearestAlpha(a[i], &pal)
			idx[i] = bs
			err += be
		}
		if err < bestErr {
			bestErr, bestBase, bestMul, bestTab, bestIdx = err, base, mul, t, idx
		}
	}
	// Refine the base for the chosen table/multiplier.
	{
		base := bestBase
		for pass := 0; pass < 1; pass++ {
			// pick indices for current base, then move base to the mean residual
			sum := 0
			var palRef [8]int
			for j := 0; j < 8; j++ {
				palRef[j] = clamp8Int(base + eacMods[bestTab][j]*bestMul)
			}
			for i := 0; i < 16; i++ {
				bs, _ := nearestAlpha(a[i], &palRef)
				bestIdx[i] = bs
				sum += a[i] - eacMods[bestTab][bs]*bestMul
			}
			nb := (sum + 8) / 16
			if sum < 0 {
				nb = -((-sum + 8) / 16)
			}
			if nb < 0 {
				nb = 0
			} else if nb > 255 {
				nb = 255
			}
			err := 0
			var idx [16]int
			for j := 0; j < 8; j++ {
				palRef[j] = clamp8Int(nb + eacMods[bestTab][j]*bestMul)
			}
			for i := 0; i < 16; i++ {
				bs, be := nearestAlpha(a[i], &palRef)
				idx[i] = bs
				err += be
			}
			if err < bestErr {
				bestErr, bestBase, bestIdx = err, nb, idx
				base = nb
			} else {
				break
			}
		}
	}
	var out [8]byte
	out[0] = uint8(bestBase)
	out[1] = byte(bestMul<<4 | bestTab)
	var idx uint64
	for i := 0; i < 16; i++ {
		idx |= uint64(bestIdx[i]&7) << uint(45-3*i)
	}
	for i := 0; i < 6; i++ {
		out[2+i] = byte(idx >> uint(40-8*i))
	}
	return out
}
