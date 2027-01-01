package main

import (
	"math"
	"slices"
	"sort"
)

// ---- areas ----

type storyArea struct {
	lo, hi, org, to vec3 // units; org goes to `to` (meters)
	size            int
	used            bool
}
type storyPlaces struct {
	areas []storyArea
	of    []int // area of every triangle of the collision, -1 = none
}

// storyAreas finds the clusters of a level (gaps over about 1500 units) and puts them side by side, as near to the middle as there is room.
func storyAreas(v []vec3, tri [][4]int, from, count int) *storyPlaces {
	cell := func(p vec3) [3]int {
		return [3]int{int(math.Floor(p[0] / 1500)), int(math.Floor(p[1] / 1500)), int(math.Floor(p[2] / 1500))}
	}
	label := map[[3]int]int{}
	for _, t := range tri {
		label[cell(v[t[0]])] = -1
	}
	cells := make([][3]int, 0, len(label))
	for c := range label {
		cells = append(cells, c)
	}
	slices.SortFunc(cells, func(a, b [3]int) int { return slices.Compare(a[:], b[:]) })
	n := 0
	for _, c := range cells {
		if label[c] >= 0 {
			continue
		}
		label[c] = n
		for todo := [][3]int{c}; len(todo) > 0; {
			q := todo[len(todo)-1]
			todo = todo[:len(todo)-1]
			for i := range 27 {
				r := [3]int{q[0] + i/9 - 1, q[1] + i/3%3 - 1, q[2] + i%3 - 1}
				if l, ok := label[r]; ok && l < 0 {
					label[r] = n
					todo = append(todo, r)
				}
			}
		}
		n++
	}
	all, order, num := make([]storyArea, n), make([]int, n), make([]int, n)
	for i := range all {
		all[i].lo, all[i].hi, order[i], num[i] = vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}, i, -1
	}
	for _, t := range tri {
		a := &all[label[cell(v[t[0]])]]
		a.size++
		for _, i := range t[:3] {
			a.lo, a.hi = vmin(a.lo, v[i]), vmax(a.hi, v[i])
		}
	}
	sort.SliceStable(order, func(a, b int) bool { return all[order[a]].size > all[order[b]].size })
	pl := &storyPlaces{}
	var put [][4]float64 // x0 z0 x1 z1 in meters
	for _, i := range order {
		a := all[i]
		if a.size < storyLeast {
			continue
		}
		k := len(pl.areas)
		num[i], a.used = k, k >= from && (count == 0 || k < from+count)
		a.org = vec3{(a.lo[0] + a.hi[0]) / 2, 0, (a.lo[2] + a.hi[2]) / 2}
		if math.Abs(a.lo[1]) > 4000 {
			a.org[1] = a.lo[1]
		}
		if a.used {
			wx, wz := (a.hi[0]-a.lo[0])*golfScale/2+30, (a.hi[2]-a.lo[2])*golfScale/2+30
			best, far := vec3{}, math.Inf(1)
			try := func(x, z float64) {
				for _, q := range put {
					if !(x+wx <= q[0]+.01 || x-wx >= q[2]-.01 || z+wz <= q[1]+.01 || z-wz >= q[3]-.01) {
						return
					}
				}
				if f := max(math.Abs(x)+wx, math.Abs(z)+wz); f < far {
					best, far = vec3{x, 0, z}, f
				}
			}
			try(0, 0)
			for _, q := range put {
				for _, x := range []float64{q[0] - wx, q[2] + wx, (q[0] + q[2]) / 2} {
					for _, z := range []float64{q[1] - wz, q[3] + wz, (q[1] + q[3]) / 2} {
						try(x, z)
					}
				}
			}
			a.to = best
			put = append(put, [4]float64{best[0] - wx, best[2] - wz, best[0] + wx, best[2] + wz})
		}
		pl.areas = append(pl.areas, a)
	}
	for _, t := range tri {
		pl.of = append(pl.of, num[label[cell(v[t[0]])]])
	}
	return pl
}

// near is the area a point belongs to and how far it is from its box (units).
func (pl *storyPlaces) near(p vec3) (k int, far float64) {
	far = math.Inf(1)
	for i, a := range pl.areas {
		if d := vmax(vmax(a.lo.sub(p), p.sub(a.hi)), vec3{}).length(); d < far {
			k, far = i, d
		}
	}
	return
}

// shift moves a point of area k to its new place, still in units.
func (pl *storyPlaces) shift(p vec3, k int) vec3 {
	return p.sub(pl.areas[k].org).add(pl.areas[k].to.scale(1 / golfScale))
}

// ---- ground ----

type storyGround struct {
	v   []vec3
	tri []gTri
}

func (g *storyGround) floor(p vec3, above, below float64) (float64, bool) {
	h, i := golfFloor(g.v, g.tri, p[0], p[2], p[1]+above)
	return h, i >= 0 && h >= p[1]-below
}

// blocked: is there ground between a and b?
func (g *storyGround) blocked(a, b vec3) bool {
	dr := b.sub(a)
	for _, t := range g.tri {
		e1, e2 := g.v[t[1]].sub(g.v[t[0]]), g.v[t[2]].sub(g.v[t[0]])
		h := dr.cross(e2)
		det := e1.dot(h)
		if math.Abs(det) <= 1e-9 {
			continue
		}
		q0 := a.sub(g.v[t[0]])
		u := q0.dot(h) / det
		q := q0.cross(e1)
		w := q.dot(dr) / det
		if s := e2.dot(q) / det; u >= 0 && w >= 0 && u+w <= 1 && s > 0 && s < 1 {
			return true
		}
	}
	return false
}

// beside finds free ground r0 to r1 meters from c, seen from there, not near the points of away.
func (g *storyGround) beside(c vec3, r0, r1 float64, away ...vec3) (vec3, bool) {
	for r := r0; r < r1; r++ {
	next:
		for _, w := range []float64{45, -45, 67.5, -67.5, 90, -90, 22.5, -22.5, 112.5, -112.5, 135, -135, 0, 157.5, -157.5, 180} {
			s, k := math.Sincos(w * math.Pi / 180)
			q := c.add(vec3{r * s, 0, r * k})
			h, ok := g.floor(q, 1.2, 1.5)
			if !ok || math.Abs(h-c[1]) > 1.2 {
				continue
			}
			for _, o := range away {
				if math.Hypot(q[0]-o[0], q[2]-o[2]) < 4 {
					continue next
				}
			}
			q[1] = h
			if g.blocked(c.add(vec3{0, 1, 0}), q.add(vec3{0, 1, 0})) || g.blocked(q.add(vec3{0, .3, 0}), q.add(vec3{0, 3.2, 0})) {
				continue
			}
			for _, o := range []vec3{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}} {
				if e, ok := g.floor(q.add(o), 1.2, 1.5); !ok || math.Abs(e-h) >= .5 {
					continue next
				}
			}
			return q, true
		}
	}
	return vec3{}, false
}

// moppFine is moppTree for levels of any size: small parts get finer steps, long parts far jumps. slack: a box is only cut where that saves this
// part of its size (smaller code, a little more work for the game).
func moppFine(v []vec3, tri [][3]int, slack float64) (code []byte, org vec3, scale float64) {
	lo, hi := v[0], v[0]
	for _, p := range v {
		lo, hi = vmin(lo, p), vmax(hi, p)
	}
	edge := vec3{.05, .05, .05}
	org = lo.sub(edge)
	e := hi.add(edge).sub(org)
	st0 := max(e[0], e[1], e[2]) / 254
	pl, ph, mid := make([]vec3, len(tri)), make([]vec3, len(tri)), make([]vec3, len(tri))
	for i, t := range tri {
		a, b, c := v[t[0]], v[t[1]], v[t[2]]
		pl[i], ph[i], mid[i] = vmin(vmin(a, b), c), vmax(vmax(a, b), c), a.add(b).add(c).scale(1./3)
	}
	var node func(ix []int, o vec3, st float64, bl, bh vec3) []byte
	node = func(ix []int, o vec3, st float64, bl, bh vec3) (out []byte) {
		a, b, ml, mh := pl[ix[0]], ph[ix[0]], mid[ix[0]], mid[ix[0]]
		for _, i := range ix {
			a, b, ml, mh = vmin(a, pl[i]), vmax(b, ph[i]), vmin(ml, mid[i]), vmax(mh, mid[i])
		}
		s := b.sub(a)
		size, c := max(s[0], s[1], s[2])/st+2, 0
		for c < 4 && size*float64(int(2)<<c) < 250 {
			c++
		}
		if c > 0 && st > .1 {
			out = append(out, byte(c))
			for k := range 3 {
				q := gclamp(math.Floor((a[k]-o[k]-.01)/st), 0, 255)
				o[k] += q * st
				out = append(out, byte(q))
			}
			st /= float64(int(1) << c)
		}
		fl := func(x float64, k int) byte { return byte(gclamp(math.Floor((x-o[k]-.01)/st), 0, 254)) }
		ce := func(x float64, k int) byte { return byte(gclamp(math.Ceil((x-o[k]+.01)/st), 1, 255)) }
		for k := range 3 {
			if m := max(st, slack*(bh[k]-bl[k])); a[k] > bl[k]+m || b[k] < bh[k]-m {
				out = append(out, byte(0x26+k), fl(a[k], k), ce(b[k], k))
			}
		}
		if len(ix) == 1 {
			if ix[0] < 32 {
				return append(out, byte(0x30+ix[0]))
			}
			return append(out, 0x51, byte(ix[0]>>8), byte(ix[0]))
		}
		k, w := 0, mh.sub(ml)
		for j := 1; j < 3; j++ {
			if w[j] > w[k] {
				k = j
			}
		}
		ix = slices.Clone(ix)
		sort.SliceStable(ix, func(a, b int) bool { return mid[ix[a]][k] < mid[ix[b]][k] })
		x, y := ix[:len(ix)/2], ix[len(ix)/2:]
		ha, lb := math.Inf(-1), math.Inf(1)
		for _, i := range x {
			ha = max(ha, ph[i][k])
		}
		for _, i := range y {
			lb = min(lb, pl[i][k])
		}
		h2, l2 := b, a
		h2[k], l2[k] = ha, lb
		ca, cb := node(x, o, st, a, h2), node(y, o, st, l2, b)
		switch u, v := ce(ha, k), fl(lb, k); {
		case len(ca) < 256:
			out = append(out, byte(0x10+k), u, v, byte(len(ca)))
		case len(ca) < 65536:
			out = append(out, byte(0x23+k), u, v, 0, 0, byte(len(ca)>>8), byte(len(ca)))
		default: // too far for two bytes: the left part (behind a long jump) comes last
			out = append(out, byte(0x23+k), u, v, 0, 0, 0, 4, 7, byte(len(cb)>>16), byte(len(cb)>>8), byte(len(cb)))
			ca, cb = cb, ca
		}
		return append(append(out, ca...), cb...)
	}
	all := make([]int, len(tri))
	for i := range all {
		all[i] = i
	}
	return node(all, org, st0, vec3{-1e9, -1e9, -1e9}, vec3{1e9, 1e9, 1e9}), org, 65536 / st0
}

// storyTree packs the search tree into the room there is.
func storyTree(v []vec3, t [][3]int, room int) (code []byte, org vec3, scale float64) {
	for _, slack := range []float64{0, .1, .2, .3, .45} {
		if code, org, scale = moppFine(v, t, slack); len(code) <= room {
			break
		}
	}
	return
}

// what the dome of Mysterious Jungle's last scene is made of (in YonIgnore), and how much of its size counts as inside
var storyNight = []string{"NIGHT_STARS", "clouds", "moon3", "glowmoon"}

const storyNightIn = .6
