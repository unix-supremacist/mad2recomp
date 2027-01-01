package main

import (
	"cmp"
	"math"
	"slices"
)

// ---- pictures and meshes of our own ----

// storySky is the sky of the first game as seen from its middle, in one picture (u around, v from the top down).
func storySky(w *m1Part, tex map[string]*rgba) *rgba {
	const W, H = 1024, 512
	lo, hi := w.p[0], w.p[0]
	for _, p := range w.p {
		lo, hi = vmin(lo, p), vmax(hi, p)
	}
	eye := lo.add(hi).scale(.5)
	if lo[1] < 0 && hi[1] > .3*(hi[0]-lo[0]) {
		eye[1] = 0
	}
	dir := make([]vec3, W*H)
	for y := range H {
		sb, cb := math.Sincos((float64(y) + .5) / H * math.Pi)
		for x := range W {
			sa, ca := math.Sincos((float64(x) + .5) / W * 2 * math.Pi)
			dir[y*W+x] = vec3{sb * sa, cb, sb * ca}
		}
	}
	type hit struct {
		z, a float32
		c    [3]float32
	}
	hits := make([][]hit, W*H)
	wrap := func(x float64, n int) int { return ((int(math.Floor(x*float64(n))) % n) + n) % n }
	for _, t := range w.tri {
		var p [3]vec3
		var m vec3
		for i := range p {
			p[i] = w.p[t[i]].sub(eye)
			m = m.add(p[i].scale(1 / max(p[i].length(), 1e-9)))
		}
		m = m.scale(1 / (m.length() + 1e-9))
		least := 1.
		for i := range p {
			least = min(least, m.dot(p[i])/max(p[i].length(), 1e-9))
		}
		e1, e2, im := p[1].sub(p[0]), p[2].sub(p[0]), tex[w.mat[t[3]]]
		q := p[0].scale(-1).cross(e1)
		for px, d := range dir {
			if d.dot(m) < least-.002 {
				continue
			}
			x := d.cross(e2)
			det := x.dot(e1)
			if math.Abs(det) < 1e-9 {
				continue
			}
			u, v, z := -x.dot(p[0])/det, d.dot(q)/det, e2.dot(q)/det
			if u < -1e-4 || v < -1e-4 || u+v > 1.0001 || z <= 0 {
				continue
			}
			mix := func(a, b, c float64) float64 { return a*(1-u-v) + b*u + c*v }
			pix := []uint8{255, 255, 255, 255}
			if im != nil {
				uv := [3][2]float64{w.uv[t[0]], w.uv[t[1]], w.uv[t[2]]}
				pix = im.p[4*(wrap(mix(uv[0][1], uv[1][1], uv[2][1]), im.h)*im.w+wrap(mix(uv[0][0], uv[1][0], uv[2][0]), im.w)):]
			}
			h := hit{z: float32(z), a: float32(float64(pix[3]) / 255 * mix(float64(w.c[t[0]][3]), float64(w.c[t[1]][3]), float64(w.c[t[2]][3])) / 255)}
			for i := range h.c {
				h.c[i] = float32(float64(pix[i]) * min(mix(float64(w.c[t[0]][i]), float64(w.c[t[1]][i]), float64(w.c[t[2]][i]))/128, 2))
			}
			hits[px] = append(hits[px], h)
		}
	}
	out := &rgba{W, H, make([]uint8, 4*W*H)}
	for px, hs := range hits {
		slices.SortStableFunc(hs, func(a, b hit) int { return cmp.Compare(b.z, a.z) }) // far to near
		var c [3]float32
		for k, h := range hs {
			if k == 0 {
				h.a = 1 // nothing is behind it
			}
			for i := range c {
				c[i] = c[i]*(1-h.a) + h.c[i]*h.a
			}
		}
		for i := range c {
			out.p[4*px+i] = uint8(min(max(c[i], 0), 255))
		}
		out.p[4*px+3] = 255
	}
	return out
}

// rescueSky: the plain blue walls next to the clouds of a cutscene's stage would come out white.
func rescueSky(w *m1Part) {
	if w == nil {
		return
	}
	for _, t := range w.tri {
		if w.mat[t[3]] == "SKY_CUTSCENE1" {
			for _, i := range t[:3] {
				w.c[i] = [4]uint8{48, 76, 70, 255}
			}
		}
	}
}

func storyDome(size float64) (vs []gVertex, ix []int) {
	const n, k = 48, 24
	for y := range k + 1 {
		for x := range n + 1 {
			u, v := float64(x)/n, float64(y)/k
			sb, cb := math.Sincos(v * math.Pi)
			sa, ca := math.Sincos(u * 2 * math.Pi)
			d, t := vec3{sb * sa, cb, sb * ca}, [2]float32{float32(u), float32(v)}
			vs = append(vs, gVertex{uv: [3][2]float32{t, t}, p: f32s(d.scale(size)), c: [4]uint8{127, 127, 127, 255}, n: f32s(d.scale(-1)), t: [3]float32{1, 0, 0}, b: [3]float32{0, 0, 1}})
		}
	}
	for y := range k {
		for x := range n {
			i := y*(n+1) + x
			ix = append(ix, i, i+1, i+n+2, i, i+n+2, i+n+1)
		}
	}
	return
}

// addRing adds a gate that stands on the ground at `at` and is seen from `from` (meters; the part is in units).
func (w *m1Part) addRing(at, from vec3) {
	const n, k, r, thick = 32, 8, 1.35, .16
	f := from.sub(at)
	f[1] = 0
	f = f.scale(1 / f.length())
	side, up, base := vec3{f[2], 0, -f[0]}, vec3{0, 1, 0}, len(w.p)
	for i := range n {
		s, c := math.Sincos(2 * math.Pi * float64(i) / n)
		d := side.scale(c).add(up.scale(s))
		for j := range k {
			s, c := math.Sincos(2 * math.Pi * float64(j) / k)
			w.p = append(w.p, at.add(up.scale(r+thick)).add(d.scale(r+thick*c)).add(f.scale(thick*s)).scale(1/golfScale))
			w.uv, w.c = append(w.uv, [2]float64{float64(i) / 4, float64(j) / k}), append(w.c, [4]uint8{255, 255, 255, 255})
		}
	}
	for i := range n {
		for j := range k {
			q := [4]int{base + i*k + j, base + i*k + (j+1)%k, base + (i+1)%n*k + (j+1)%k, base + (i+1)%n*k + j}
			w.tri = append(w.tri, [4]int{q[0], q[1], q[2], 0}, [4]int{q[0], q[2], q[3], 0})
		}
	}
}

func storyStripes() *rgba {
	m := &rgba{64, 64, nil}
	for y := range 64 {
		for x := range 64 {
			if (x+y)/16%2 == 1 {
				m.p = append(m.p, 255, 170, 20, 255)
			} else {
				m.p = append(m.p, 255, 235, 120, 255)
			}
		}
	}
	return m
}
