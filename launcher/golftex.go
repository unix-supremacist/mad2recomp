package main

import (
	"encoding/binary"
	"math"
)

// dxt packs a picture with all steps down to 4 pixels: DXT1, with holes DXT5. The colors of a block lie between its darkest and its brightest pixel.
// soft: a good part of the picture is half seen (a shadow, a flame), not just the rim of a leaf
func (m *rgba) soft() bool {
	n := 0
	for i := 3; i < len(m.p); i += 4 {
		if m.p[i] > 24 && m.p[i] < 230 {
			n++
		}
	}
	return n > len(m.p)/4/5
}

func dxt(m *rgba, alpha bool) (out []byte, steps int) {
	w, h := m.w, m.h
	px := make([][4]float64, w*h)
	for i := range px {
		for c := range 4 {
			px[i][c] = float64(m.p[4*i+c])
		}
	}
	for {
		for by := 0; by < h; by += 4 {
			for bx := 0; bx < w; bx += 4 {
				var b [16][4]float64
				for i := range b {
					b[i] = px[(by+i/4)*w+bx+i%4]
				}
				out = dxtBlock(out, &b, alpha)
			}
		}
		if steps++; min(w, h) <= 4 {
			return
		}
		half := make([][4]float64, w*h/4)
		for y := range h / 2 {
			for x := range w / 2 {
				for c := range 4 {
					i := 2*y*w + 2*x
					half[y*(w/2)+x][c] = (px[i][c] + px[i+w][c] + px[i+1][c] + px[i+w+1][c]) / 4
				}
			}
		}
		px, w, h = half, w/2, h/2
	}
}
func dxtBlock(out []byte, b *[16][4]float64, alpha bool) []byte {
	var use [16]bool
	any := false
	for i := range b {
		use[i] = !alpha || b[i][3] > 8
		any = any || use[i]
	}
	var mean vec3
	n := 0.
	for i := range b {
		if use[i] = use[i] || !any; use[i] {
			mean, n = mean.add(vec3(b[i][:3])), n+1
		}
	}
	mean = mean.scale(1 / n)
	var cov mat3
	var q [16]vec3
	for i := range b {
		if use[i] {
			q[i] = vec3(b[i][:3]).sub(mean)
		}
		for r := range 3 {
			for c := range 3 {
				cov[r][c] += q[i][r] * q[i][c]
			}
		}
	}
	ax := vec3{.3, .59, .11}
	for range 4 {
		ax = ax.mul(cov)
		ax = ax.scale(1 / max(ax.length(), 1e-9))
	}
	if math.Abs(ax[0])+math.Abs(ax[1])+math.Abs(ax[2]) < .1 {
		ax = vec3{.577, .577, .577}
	}
	if ax[0]+ax[1]+ax[2]+1e-9 < 0 {
		ax = ax.scale(-1)
	}
	kl, kh := math.Inf(1), math.Inf(-1)
	for i := range q {
		kl, kh = min(kl, q[i].dot(ax)), max(kh, q[i].dot(ax))
	}
	pack := func(k float64) int {
		p := mean.add(ax.scale(k))
		return int(gclamp(p[0], 0, 255)*31/255+.5)<<11 | int(gclamp(p[1], 0, 255)*63/255+.5)<<5 | int(gclamp(p[2], 0, 255)*31/255+.5)
	}
	open := func(v int) vec3 {
		return vec3{float64(v>>11) * 255 / 31, float64(v>>5&63) * 255 / 63, float64(v&31) * 255 / 31}
	}
	c0, c1 := pack(kh), pack(kl)
	c0, c1 = max(c0, c1), min(c0, c1)
	e0, e1 := open(c0), open(c1)
	pal := [4]vec3{e0, e1, e0.scale(2).add(e1).scale(1. / 3), e0.add(e1.scale(2)).scale(1. / 3)}
	var ix uint32
	for i := 0; i < 16 && c0 != c1; i++ {
		best, d := 0, math.Inf(1)
		for k, p := range pal {
			e := vec3(b[i][:3]).sub(p)
			if x := e.dot(e); x < d {
				best, d = k, x
			}
		}
		ix |= uint32(best) << (2 * i)
	}
	if alpha {
		a0, a1 := 0., 255.
		for i := range b {
			a0, a1 = max(a0, b[i][3]), min(a1, b[i][3])
		}
		a0, a1 = math.Floor(a0), math.Floor(a1)
		pa := [8]float64{a0, a1}
		for i := 1; i < 7; i++ {
			pa[i+1] = (float64(7-i)*a0 + float64(i)*a1) / 7
		}
		var bits uint64
		for i := 0; i < 16 && a0 != a1; i++ {
			best := 0
			for k := range pa {
				if math.Abs(b[i][3]-pa[k]) < math.Abs(b[i][3]-pa[best]) {
					best = k
				}
			}
			bits |= uint64(best) << (3 * i)
		}
		out = append(out, uint8(a0), uint8(a1))
		out = append(out, binary.LittleEndian.AppendUint64(nil, bits)[:6]...)
	}
	out = binary.LittleEndian.AppendUint16(out, uint16(c0))
	out = binary.LittleEndian.AppendUint16(out, uint16(c1))
	return binary.LittleEndian.AppendUint32(out, ix)
}

// atlas puts pictures side by side, each repeated as often as its triangles need, and changes uv to it.
func atlas(mats []int, pic []*rgba, ts [][4]int, uv [][3][2]float64) *rgba {
	type cell struct {
		m  *rgba
		r  [2]int
		at int
	}
	cells := map[int]*cell{}
	w, h := 0, 0
	for _, m := range mats {
		c := &cell{r: [2]int{1, 1}, at: w}
		for i, t := range ts {
			for k := 0; k < 2 && t[3] == m; k++ {
				f := math.Floor(min(uv[i][0][k], uv[i][1][k], uv[i][2][k]) + 1e-3)
				for j := range 3 {
					uv[i][j][k] -= f
					c.r[k] = max(c.r[k], int(math.Ceil(uv[i][j][k]-1e-3)))
				}
			}
		}
		p := pic[m]
		f := max(1, (p.w*c.r[0]+511)/512, (p.h*c.r[1]+255)/256)
		c.m = &rgba{w: (p.w*c.r[0] + f - 1) / f, h: (p.h*c.r[1] + f - 1) / f}
		for y := range c.m.h {
			for x := range c.m.w {
				o := 4 * (y*f%p.h*p.w + x*f%p.w)
				c.m.p = append(c.m.p, p.p[o:o+4]...)
			}
		}
		cells[m] = c
		w, h = w+c.m.w, max(h, c.m.h)
	}
	up := func(n int) (r int) {
		for r = 1; r < n; r *= 2 {
		}
		return
	}
	out := &rgba{up(w), up(h), make([]uint8, 4*up(w)*up(h))}
	for _, c := range cells {
		for y := range out.h {
			copy(out.p[4*(y*out.w+c.at):], c.m.p[4*(y%c.m.h)*c.m.w:4*(y%c.m.h+1)*c.m.w])
		}
	}
	for i, t := range ts {
		c := cells[t[3]]
		for j := range 3 {
			u, v := gclamp(uv[i][j][0]/float64(c.r[0]), 0, 1), gclamp(uv[i][j][1]/float64(c.r[1]), 0, 1)
			uv[i][j] = [2]float64{(u*float64(c.m.w-1) + float64(c.at) + .5) / float64(out.w), v * float64(c.m.h) / float64(out.h)}
		}
	}
	return out
}
