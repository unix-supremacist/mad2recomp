package main

// A small optimal-parsing deflate encoder ("zopfli-lite"): hash-chain match finder, shortest-path parse over
// the bit costs of the previous pass, one dynamic-Huffman block per input. Used to re-compress the 32 KiB chunks
// of the game's IGA archives; the result is always verified and never larger than Go's own zlib output.

import (
	"bytes"
	"compress/flate"
	"compress/zlib"
	"hash/adler32"
	"io"
	"math"
	"sort"

	"mad2launcher/iga"
)

var (
	lenBase   = [29]int{3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}
	lenExtra  = [29]int{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0}
	distBase  = [30]int{1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577}
	distExtra = [30]int{0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13}
	lenSym    [259]uint8
	distSym   [32769]uint8
	clOrder   = [19]int{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15}
)

func init() {
	for s := 0; s < 29; s++ {
		for l := lenBase[s]; l <= 258 && (s == 28 || l < lenBase[s+1]); l++ {
			lenSym[l] = uint8(s)
		}
	}
	lenSym[258] = 28
	for s := 0; s < 30; s++ {
		for d := distBase[s]; d <= 32768 && (s == 29 || d < distBase[s+1]); d++ {
			distSym[d] = uint8(s)
		}
	}
}

// buildLens returns length-limited Huffman code lengths for freq (0 = unused).
func buildLens(freq []int, maxBits int) []uint8 {
	out := make([]uint8, len(freq))
	var syms []int
	for s, f := range freq {
		if f > 0 {
			syms = append(syms, s)
		}
	}
	if len(syms) == 0 {
		return out
	}
	if len(syms) == 1 {
		out[syms[0]] = 1
		return out
	}
	sort.SliceStable(syms, func(a, b int) bool { return freq[syms[a]] < freq[syms[b]] })
	n := len(syms)
	w := make([]int, 2*n)
	par := make([]int, 2*n)
	for i, s := range syms {
		w[i] = freq[s]
	}
	li, ii, nn := 0, n, n // leaf queue, internal queue, next node
	pick := func() int {
		if li < n && (ii >= nn || w[li] <= w[ii]) {
			li++
			return li - 1
		}
		ii++
		return ii - 1
	}
	for nn < 2*n-1 {
		a, b := pick(), pick()
		w[nn] = w[a] + w[b]
		par[a], par[b] = nn, nn
		nn++
	}
	depth := make([]int, 2*n-1)
	for i := 2*n - 3; i >= 0; i-- {
		depth[i] = depth[par[i]] + 1
	}
	num := make([]int, 64)
	for i := 0; i < n; i++ {
		num[depth[i]]++
	}
	// enforce the maximum code length (miniz's method)
	for i := maxBits + 1; i < 64; i++ {
		num[maxBits] += num[i]
		num[i] = 0
	}
	total := 0
	for i := maxBits; i >= 1; i-- {
		total += num[i] << uint(maxBits-i)
	}
	for total != 1<<uint(maxBits) {
		num[maxBits]--
		for i := maxBits - 1; i >= 1; i-- {
			if num[i] > 0 {
				num[i]--
				num[i+1] += 2
				break
			}
		}
		total--
	}
	k := 0
	for l := maxBits; l >= 1; l-- {
		for c := 0; c < num[l]; c++ {
			out[syms[k]] = uint8(l)
			k++
		}
	}
	return out
}

func canon(lens []uint8) []uint16 {
	var cnt [17]int
	for _, l := range lens {
		cnt[l]++
	}
	cnt[0] = 0
	var next [17]int
	code := 0
	for b := 1; b <= 16; b++ {
		code = (code + cnt[b-1]) << 1
		next[b] = code
	}
	out := make([]uint16, len(lens))
	for s, l := range lens {
		if l == 0 {
			continue
		}
		c := next[l]
		next[l]++
		// reverse bits (deflate writes codes MSB first into an LSB-first stream)
		r := 0
		for i := 0; i < int(l); i++ {
			r = r<<1 | (c>>uint(i))&1
		}
		out[s] = uint16(r)
	}
	return out
}

type bitw struct {
	buf  []byte
	acc  uint64
	nacc uint
}

func (b *bitw) put(v uint32, n uint) {
	b.acc |= uint64(v) << b.nacc
	b.nacc += n
	for b.nacc >= 8 {
		b.buf = append(b.buf, byte(b.acc))
		b.acc >>= 8
		b.nacc -= 8
	}
}
func (b *bitw) flush() []byte {
	if b.nacc > 0 {
		b.buf = append(b.buf, byte(b.acc))
	}
	return b.buf
}

type token struct {
	l uint16 // literal byte, or match length
	d uint16 // 0 = literal
}

// encodeBlock writes tokens as one final dynamic-Huffman block.
func encodeBlock(toks []token) []byte {
	lf := make([]int, 286)
	df := make([]int, 30)
	lf[256] = 1
	for _, t := range toks {
		if t.d == 0 {
			lf[t.l]++
		} else {
			lf[257+int(lenSym[t.l])]++
			df[distSym[t.d]]++
		}
	}
	ll := buildLens(lf, 15)
	dl := buildLens(df, 15)
	hlit := 286
	for hlit > 257 && ll[hlit-1] == 0 {
		hlit--
	}
	hdist := 30
	for hdist > 1 && dl[hdist-1] == 0 {
		hdist--
	}
	seq := append(append([]uint8{}, ll[:hlit]...), dl[:hdist]...)
	type cl struct{ sym, extra, nbits int }
	var cls []cl
	for i := 0; i < len(seq); {
		v := seq[i]
		run := 1
		for i+run < len(seq) && seq[i+run] == v {
			run++
		}
		if v == 0 {
			rem := run
			for rem >= 11 {
				r := min(rem, 138)
				cls = append(cls, cl{18, r - 11, 7})
				rem -= r
			}
			if rem >= 3 {
				cls = append(cls, cl{17, rem - 3, 3})
				rem = 0
			}
			for ; rem > 0; rem-- {
				cls = append(cls, cl{0, 0, 0})
			}
		} else {
			cls = append(cls, cl{int(v), 0, 0})
			rem := run - 1
			for rem >= 3 {
				r := min(rem, 6)
				cls = append(cls, cl{16, r - 3, 2})
				rem -= r
			}
			for ; rem > 0; rem-- {
				cls = append(cls, cl{int(v), 0, 0})
			}
		}
		i += run
	}
	cf := make([]int, 19)
	for _, c := range cls {
		cf[c.sym]++
	}
	cLens := buildLens(cf, 7)
	hclen := 19
	for hclen > 4 && cLens[clOrder[hclen-1]] == 0 {
		hclen--
	}
	cc, lc, dc := canon(cLens), canon(ll), canon(dl)
	var w bitw
	w.put(1, 1) // BFINAL
	w.put(2, 2) // dynamic
	w.put(uint32(hlit-257), 5)
	w.put(uint32(hdist-1), 5)
	w.put(uint32(hclen-4), 4)
	for i := 0; i < hclen; i++ {
		w.put(uint32(cLens[clOrder[i]]), 3)
	}
	for _, c := range cls {
		w.put(uint32(cc[c.sym]), uint(cLens[c.sym]))
		if c.nbits > 0 {
			w.put(uint32(c.extra), uint(c.nbits))
		}
	}
	for _, t := range toks {
		if t.d == 0 {
			w.put(uint32(lc[t.l]), uint(ll[t.l]))
			continue
		}
		ls := int(lenSym[t.l])
		w.put(uint32(lc[257+ls]), uint(ll[257+ls]))
		if lenExtra[ls] > 0 {
			w.put(uint32(int(t.l)-lenBase[ls]), uint(lenExtra[ls]))
		}
		ds := int(distSym[t.d])
		w.put(uint32(dc[ds]), uint(dl[ds]))
		if distExtra[ds] > 0 {
			w.put(uint32(int(t.d)-distBase[ds]), uint(distExtra[ds]))
		}
	}
	w.put(uint32(lc[256]), uint(ll[256]))
	return w.flush()
}

// findMatches lists, for every position, the (length, distance) pairs where a longer match first appears.
func findMatches(data []byte, maxChain int) (start []int32, m []uint32) {
	n := len(data)
	const hbits = 15
	head := make([]int32, 1<<hbits)
	for i := range head {
		head[i] = -1
	}
	prev := make([]int32, n)
	start = make([]int32, n+1)
	hash := func(i int) int {
		return int((uint32(data[i])<<10 ^ uint32(data[i+1])<<5 ^ uint32(data[i+2])) & (1<<hbits - 1))
	}
	for i := 0; i < n; i++ {
		start[i] = int32(len(m))
		if i+3 <= n {
			h := hash(i)
			best := 2
			maxL := min(258, n-i)
			cand := head[h]
			for c := 0; c < maxChain && cand >= 0; c++ {
				j := int(cand)
				d := i - j
				if d > 32768 {
					break
				}
				l := 0
				for l < maxL && data[j+l] == data[i+l] {
					l++
				}
				if l > best {
					best = l
					m = append(m, uint32(l)<<16|uint32(d))
					if l == maxL {
						break
					}
				}
				cand = prev[j]
			}
			prev[i] = head[h]
			head[h] = int32(i)
		}
	}
	start[n] = int32(len(m))
	return
}

func parseOptimal(data []byte, start []int32, m []uint32, lc [286]float64, dc [30]float64) []token {
	n := len(data)
	cost := make([]float64, n+1)
	for i := range cost {
		cost[i] = math.MaxFloat64
	}
	cost[0] = 0
	pl := make([]uint16, n+1)
	pd := make([]uint16, n+1)
	for i := 0; i < n; i++ {
		c := cost[i]
		if v := c + lc[data[i]]; v < cost[i+1] {
			cost[i+1], pl[i+1], pd[i+1] = v, 1, 0
		}
		prevL := 2
		for k := start[i]; k < start[i+1]; k++ {
			L, d := int(m[k]>>16), int(m[k]&0xffff)
			ds := int(distSym[d])
			dcost := dc[ds] + float64(distExtra[ds])
			for _, ln := range [2]int{L, prevL + 1} {
				if ln > L || ln < 3 {
					continue
				}
				ls := int(lenSym[ln])
				v := c + lc[257+ls] + float64(lenExtra[ls]) + dcost
				if v < cost[i+ln] {
					cost[i+ln], pl[i+ln], pd[i+ln] = v, uint16(ln), uint16(d)
				}
			}
			prevL = L
		}
	}
	var rev []token
	for i := n; i > 0; {
		l := int(pl[i])
		if pd[i] == 0 {
			rev = append(rev, token{uint16(data[i-1]), 0})
		} else {
			rev = append(rev, token{uint16(l), pd[i]})
		}
		i -= l
	}
	for a, b := 0, len(rev)-1; a < b; a, b = a+1, b-1 {
		rev[a], rev[b] = rev[b], rev[a]
	}
	return rev
}

// what the search can hope for: 1/20 below Go's zlib at first, 1/100 below its own first pass after that
var hopeFirst, hopeNext = 20, 100

func inflateRaw(b []byte) ([]byte, error) {
	return io.ReadAll(flate.NewReader(bytes.NewReader(b)))
}

// overBlock says by how many bytes a stored stream (2 bytes of size in front) sticks out into its last block on disk.
func overBlock(n int) int { return (n+2-1)%int(iga.ChunkAlignment) + 1 }

// compressChunk returns a zlib stream of data (never larger than Go's zlib). An archive pads every chunk to whole blocks, so a smaller
// stream only counts when it needs a block less: the search ends as soon as the next one is out of reach.
func compressChunk(data []byte) []byte {
	var std bytes.Buffer
	zw, _ := zlib.NewWriterLevel(&std, zlib.BestCompression)
	zw.Write(data)
	zw.Close()
	best := std.Bytes()
	if len(data) < 16 || overBlock(len(best)) > len(best)/hopeFirst {
		return best
	}
	start, m := findMatches(data, 160)
	var lc [286]float64
	var dc [30]float64
	for i := range lc {
		lc[i] = 8
		if i > 256 {
			lc[i] = 7
		}
	}
	for i := range dc {
		dc[i] = 5
	}
	var bestBody []byte
	for iter := 0; iter < 5; iter++ {
		toks := parseOptimal(data, start, m, lc, dc)
		body := encodeBlock(toks)
		if bestBody == nil || len(body) < len(bestBody) {
			bestBody = body
		}
		if n := min(len(bestBody)+6, len(best)); overBlock(n) > n/hopeNext {
			break
		}
		lf := make([]int, 286)
		df := make([]int, 30)
		lf[256] = 1
		for _, t := range toks {
			if t.d == 0 {
				lf[t.l]++
			} else {
				lf[257+int(lenSym[t.l])]++
				df[distSym[t.d]]++
			}
		}
		tl, td := 0, 0
		for _, f := range lf {
			tl += f
		}
		for _, f := range df {
			td += f
		}
		for s, f := range lf {
			if f > 0 {
				lc[s] = math.Log2(float64(tl) / float64(f))
			} else {
				lc[s] = math.Log2(float64(tl)) + 1
			}
		}
		for s, f := range df {
			if f > 0 {
				dc[s] = math.Log2(float64(td) / float64(f))
			} else {
				dc[s] = math.Log2(float64(td+1)) + 1
			}
		}
	}
	if len(bestBody)+6 < len(best) {
		var z bytes.Buffer
		z.Write([]byte{0x78, 0xDA})
		z.Write(bestBody)
		ad := adler32.Checksum(data)
		z.Write([]byte{byte(ad >> 24), byte(ad >> 16), byte(ad >> 8), byte(ad)})
		if back, err := io.ReadAll(mustZ(z.Bytes())); err == nil && bytes.Equal(back, data) {
			return z.Bytes()
		}
	}
	return best
}

func mustZ(b []byte) io.Reader {
	r, err := zlib.NewReader(bytes.NewReader(b))
	if err != nil {
		return bytes.NewReader(nil)
	}
	return r
}
