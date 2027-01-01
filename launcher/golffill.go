package main

import (
	"bytes"
	"encoding/binary"
	"math"
	"slices"
	"sort"
)

func (g *golfDonor) fill(src *golfSource, areas []gArea, look gLook, move func(int, vec3) vec3) (drawn int) {
	jobs := map[gJob][]gPiece{}
	kindOf := func(w *m1Part, m int, ts []gTri) string { // of a layer of its own
		i := src.tex[w.mat[m]]
		if isGlass(w.mat[m]) {
			return "glass"
		}
		if g.water != nil { // the transparency of corners only counts in the see-through part of the world
			thin := 0
			for _, t := range ts {
				if w == src.parts["Trans"] && (w.c[t[0]][3] < 230 || w.c[t[1]][3] < 230 || w.c[t[2]][3] < 230) {
					thin++
				}
			}
			if 5*thin > len(ts) || i != nil && i.soft() {
				return "glass"
			}
		}
		if i != nil && i.clear() {
			return "alpha"
		}
		return "solid"
	}
	var order []gJob
	add := func(j gJob, p ...gPiece) {
		if _, ok := jobs[j]; !ok {
			order = append(order, j)
		}
		jobs[j] = append(jobs[j], p...)
	}
	for k, area := range areas {
		for _, part := range look.parts {
			w := src.parts[part]
			if w == nil {
				continue
			}
			by := map[int][]gTri{}
			for _, t := range w.tri {
				if area.has(w.p[t[0]]) && (g.skip == nil || !g.skip([3]vec3{w.p[t[0]], w.p[t[1]], w.p[t[2]]})) {
					by[t[3]] = append(by[t[3]], gTri(t[:3]))
				}
			}
			mats := make([]int, 0, len(by))
			for m := range by {
				mats = append(mats, m)
			}
			sort.Ints(mats)
			img := func(m int) *rgba { return src.tex[w.mat[m]] }
			round := func(t gTri, f float64) (r [9]float32) {
				for j, i := range t {
					for c, x := range w.p[i] {
						r[3*j+c] = float32(math.RoundToEven(float64(float32(x*f))) / f)
					}
				}
				return
			}
			// the same triangles again = another layer on top
			type layer struct {
				mats []int
				set  map[[9]float32]bool
			}
			var stack []*layer
			for _, m := range mats {
				set := map[[9]float32]bool{}
				for _, t := range by[m] {
					r := round(t, 1)
					slices.Sort(r[:])
					set[r] = true
				}
				var same *layer
				for _, s := range stack {
					n := 0
					for r := range set {
						if s.set[r] {
							n++
						}
					}
					if 2*n > len(set) {
						same = s
						break
					}
				}
				if same == nil || img(m) == nil || img(m).clear() || isGlass(w.mat[m]) {
					stack = append(stack, &layer{[]int{m}, set})
				} else {
					same.mats = append(same.mats, m)
				}
			}
			for _, s := range stack {
				if m := s.mats[0]; len(s.mats) == 1 {
					add(gJob{kindOf(w, m, by[m]), w.mat[m], ""}, gPiece{w, by[m], nil, k})
					continue
				}
				var find []map[[9]float32]int
				var first [][9]float32
				for _, m := range s.mats {
					f := map[[9]float32]int{}
					for i, t := range by[m] {
						r := round(t, 10)
						if _, ok := f[r]; !ok && len(find) == 0 {
							first = append(first, r)
						}
						f[r] = i
					}
					find = append(find, f)
				}
				sel := map[[2]int]*gPiece{}
				var keys [][2]int
				for _, r := range first {
					base := find[0][r]
					at, al := make([]int, len(s.mats)), make([]float64, len(s.mats))
					at[0] = base
					for n := 1; n < len(s.mats); n++ {
						at[n] = -1
						if i, ok := find[n][r]; ok {
							at[n] = i
							for _, j := range by[s.mats[n]][i] {
								al[n] += float64(w.c[j][3]) / 3
							}
						}
					}
					lo, hi, a, b := 0, 0, base, base
					switch {
					case len(al) > 2 && al[2] > 12 && (al[1] > 200 || al[2] > al[1]):
						if hi, b = 2, at[2]; at[1] >= 0 {
							lo, a = 1, at[1]
						}
					case at[1] >= 0:
						hi, b = 1, at[1]
					}
					key := [2]int{lo, hi}
					if sel[key] == nil {
						sel[key] = &gPiece{w: w, island: k}
						keys = append(keys, key)
					}
					sel[key].a, sel[key].b = append(sel[key].a, by[s.mats[lo]][a]), append(sel[key].b, by[s.mats[hi]][b])
				}
				for _, m := range s.mats[1:] {
					var ts []gTri
					for _, t := range by[m] {
						r := round(t, 1)
						if slices.Sort(r[:]); look.rest && !s.set[r] {
							ts = append(ts, t)
						}
					}
					if len(ts) > 0 {
						add(gJob{kindOf(w, m, ts), w.mat[m], ""}, gPiece{w, ts, nil, k})
					}
				}
				for _, key := range keys {
					add(gJob{"blend", w.mat[s.mats[key[0]]], w.mat[s.mats[key[1]]]}, *sel[key])
				}
			}
		}
	}
	ground := map[string]bool{} // ground of one layer next to ground of two: the same material, or the light differs
	for j := range jobs {
		if j.kind == "blend" {
			ground[j.a], ground[j.b] = true, true
		}
	}
	for _, j := range slices.Clone(order) {
		if j.kind == "solid" && ground[j.a] {
			for _, p := range jobs[j] {
				p.b = p.a
				add(gJob{"blend", j.a, j.a}, p)
			}
			delete(jobs, j)
		}
	}
	size := func(j gJob) (n int) {
		for _, p := range jobs[j] {
			n += len(p.a)
		}
		return
	}
	order = slices.DeleteFunc(order, func(j gJob) bool { return len(jobs[j]) == 0 })
	sort.SliceStable(order, func(a, b int) bool { return size(order[a]) > size(order[b]) })
	room, all := map[string]int{}, map[string]int{} // how many meshes there may be of a kind beyond one for each material, corners of the kind
	for _, j := range order {
		k := j.kind
		if k == "glass" {
			k = "alpha"
		}
		room[k]--
		all[k] += 3 * size(j)
	}
	most := map[string]int{} // triangles in one mesh: more than usual if there are few meshes for many
	for k := range room {
		most[k] = min(max(look.most/3, all[k]/max(len(g.slots[k]), 1)), 21000)
		room[k] = max(0, len(g.slots[k])*8/10+room[k])
	}
	for _, j := range order {
		bright := look.bright
		type corner struct {
			v gVertex
			p vec3
		}
		var vs []corner
		var face []vec3
		for _, pc := range jobs[j] {
			for i, t := range pc.a {
				var q [3]corner
				for c, a := range t {
					b := a
					if pc.b != nil {
						b = pc.b[i][c]
					}
					x := &q[c]
					x.v.p = f32s(move(pc.island, pc.w.p[a]))
					x.p = vec3{float64(x.v.p[0]), float64(x.v.p[1]), float64(x.v.p[2])}
					u, w, col := pc.w.uv[a], pc.w.uv[b], pc.w.c[a]
					if pc.b != nil { // each layer has its own light
						over := pc.w.c[b]
						for k := range 3 {
							col[k] = uint8((int(col[k])*(255-int(over[3])) + int(over[k])*int(over[3])) / 255)
						}
					}
					x.v.uv = [3][2]float32{{float32(u[0]), float32(u[1])}, {float32(w[0]), float32(w[1])}, {.5, .5}}
					tone := func(c uint8) uint8 {
						return uint8(gclamp((float64(c)+look.soft*sq(1-float64(c)/255)+look.lift)*bright, 0, 255))
					}
					x.v.c = [4]uint8{tone(col[2]), tone(col[1]), tone(col[0]), 255} // BGRA here
					if pc.b != nil || j.kind == "glass" {
						x.v.c[3] = pc.w.c[b][3]
					}
				}
				if f := q[1].p.sub(q[0].p).cross(q[2].p.sub(q[0].p)); f.length() > 1e-7 {
					vs, face = append(vs, q[:]...), append(face, f)
				}
			}
		}
		// smooth normals over corners at the same place whose faces are less than 60 degrees apart
		round := func(p vec3) (r [3]int) {
			for i := range p {
				r[i] = int(math.RoundToEven(p[i] * 1000))
			}
			return
		}
		sum := map[[3]int]vec3{}
		for i, c := range vs {
			sum[round(c.p)] = sum[round(c.p)].add(face[i/3])
		}
		num := map[gVertex]int{}
		var uniq []gVertex
		ix := make([]int, len(vs))
		for i, c := range vs {
			f := face[i/3].scale(1 / face[i/3].length())
			n := sum[round(c.p)]
			if n = n.scale(1 / max(n.length(), 1e-12)); n.dot(f) <= .5 {
				n = f
			}
			t, b := frameOf(n)
			c.v.n, c.v.t, c.v.b = f32s(n), f32s(t), f32s(b)
			k, ok := num[c.v]
			if !ok {
				k = len(uniq)
				num[c.v], uniq = k, append(uniq, c.v)
			}
			ix[i] = k
		}
		tex := map[int]gTex{0: {j.a, src.tex[j.a]}}
		if tex[0].m == nil {
			tex[0] = gTex{j.a, solid(200, 200, 200)}
		}
		if j.kind != "alpha" {
			for u, t := range look.flat {
				tex[u] = t
			}
		}
		if j.kind == "blend" {
			for u, t := range look.flat2 {
				tex[u] = t
			}
			if tex[3] = (gTex{j.b, src.tex[j.b]}); tex[3].m == nil && look.rest {
				tex[3] = gTex{j.b, solid(200, 200, 200)}
			}
		}
		drawn += len(ix) / 3
		k := j.kind
		if k == "glass" {
			k = "alpha"
		}
		for _, x := range cutMesh(uniq, ix, most[k], 1+room[k]*len(ix)/max(all[k], 1)) {
			g.mesh(j.kind, tex, uniq, x)
		}
	}
	return
}

func (g *golfDonor) mesh(kind string, tex map[int]gTex, all []gVertex, use []int) {
	glass := kind == "glass"
	if glass {
		kind = "alpha"
	}
	if len(g.slots[kind]) == 0 {
		golfFail("no mesh left (%s)", kind)
	}
	s := g.slots[kind][0]
	g.slots[kind] = g.slots[kind][1:]
	if glass && g.water != nil && g.water.none == 0 { // the last one stays empty
		g.water.none = g.slots[kind][len(g.slots[kind])-1].tech
		g.slots[kind] = g.slots[kind][:len(g.slots[kind])-1]
	}
	num, ix := map[int]int{}, make([]int, len(use))
	var vb bytes.Buffer
	lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
	for i, a := range use {
		k, ok := num[a]
		if !ok {
			k = len(num)
			num[a] = k
			v := all[a]
			binary.Write(&vb, binary.LittleEndian, v)
			p := vec3{float64(v.p[0]), float64(v.p[1]), float64(v.p[2])}
			lo, hi = vmin(lo, p), vmax(hi, p)
		}
		ix[i] = k
	}
	for g.single && slices.Contains(g.made, [2]int{len(num), len(ix)}) {
		ix = append(ix, ix[0], ix[0], ix[0]) // a triangle without a size
	}
	if glass && g.water != nil {
		var b []int
		for _, u := range []int{0, 1, 2, 9, 10} {
			b = append(b, g.bind(u, tex[u].name, tex[u].m))
		}
		g.water.use(g.d, s.tech, tex[0].name, b, lo, hi)
	} else {
		g.textures(s.binds, tex)
	}
	g.at[s.tech] = [2]vec3{lo.sub(vec3{.1, .1, .1}), hi.add(vec3{.1, .1, .1})}
	g.block(g.l.word(s.vb+0x14), vb.Bytes())
	g.block(g.l.word(s.ib+0x14), indexBytes(ix))
	g.made = append(g.made, [2]int{len(num), len(ix)})
	g.counts(s.vb, s.ib, len(num), len(ix))
	for _, b := range s.boxes {
		pv3(g.d, b+8, lo.sub(vec3{.1, .1, .1}))
		pv3(g.d, b+0x14, hi.add(vec3{.1, .1, .1}))
	}
}

// cutMesh divides a mesh into pieces that are close together, at most `parts` as long as none has more than `most` triangles: what is not in the picture is not drawn.
func cutMesh(v []gVertex, ix []int, most, parts int) [][]int {
	const near, few = 40, 150 // meters, triangles: not worth another cut
	type piece struct {
		ix     []int
		lo, hi [3]float32 // of the middles
	}
	measure := func(ix []int) piece {
		p := piece{ix, [3]float32{1e9, 1e9, 1e9}, [3]float32{-1e9, -1e9, -1e9}}
		for a := 0; a < len(ix); a += 3 {
			for c := range 3 {
				m := (v[ix[a]].p[c] + v[ix[a+1]].p[c] + v[ix[a+2]].p[c]) / 3
				p.lo[c], p.hi[c] = min(p.lo[c], m), max(p.hi[c], m)
			}
		}
		return p
	}
	wide := func(p piece) (c int, w float32) {
		for i := range 3 {
			if x := p.hi[i] - p.lo[i]; x > w {
				c, w = i, x
			}
		}
		return
	}
	todo, done := []piece{measure(ix)}, [][]int(nil)
	for len(todo) > 0 {
		best, score := 0, float32(-1) // the widest first, those that are too big before all others
		for i, p := range todo {
			_, w := wide(p)
			if len(p.ix) > 3*most {
				w += 1e6
			}
			if w > score {
				best, score = i, w
			}
		}
		p := todo[best]
		todo = slices.Delete(todo, best, best+1)
		c, w := wide(p)
		if big := len(p.ix) > 3*most; !big && (w < near || len(p.ix) < 3*few || len(todo)+len(done)+2 > parts) {
			done = append(done, p.ix)
			continue
		} else if w < 1e-3 { // all at one place
			for a := 0; a < len(p.ix); a += 3 * most {
				done = append(done, p.ix[a:min(a+3*most, len(p.ix))])
			}
			continue
		}
		mid := (p.lo[c] + p.hi[c]) / 2
		var a, b []int
		for i := 0; i < len(p.ix); i += 3 {
			t := p.ix[i : i+3]
			if (v[t[0]].p[c]+v[t[1]].p[c]+v[t[2]].p[c])/3 <= mid {
				a = append(a, t...)
			} else {
				b = append(b, t...)
			}
		}
		if len(a) == 0 || len(b) == 0 {
			done = append(done, p.ix)
			continue
		}
		todo = append(todo, measure(a), measure(b))
	}
	return done
}

// trees gives the search trees for drawing the new places: every node has a box around its range of meshes (glass.go: findWater).
func (g *golfDonor) trees() {
	l, d := g.l, g.d
	for _, m := range l.find("igMaterialGroup") {
		var lo, hi []vec3
		for _, x := range l.items(l.ptr(m+0x1c), "igTechniqueInstance") {
			a, b := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
			if box, ok := g.at[x.at]; ok {
				a, b = box[0], box[1]
			} else {
				for _, geo := range l.geometries(x.at) {
					if _, ib := g.buffers(geo); ib == 0 || gu32(d, ib+8) != 0 { // still shown, and I do not know where
						a, b = vec3{-1e4, -1e4, -1e4}, vec3{1e4, 1e4, 1e4}
					}
				}
			}
			lo, hi = append(lo, a), append(hi, b)
		}
		tree := l.ptr(m + 0x28)
		if tree == 0 {
			continue
		}
		t := l.resolve(l.word(tree + 0x14))
		for k := range l.word(tree + 8) {
			r := t + 32*k
			first, end := l.word(r+28)&0xffff, l.word(r+28)>>16
			if end > len(lo) || k == 0 || first >= end {
				pv3(d, r, vec3{-1e4, -1e4, -1e4})
				pv3(d, r+16, vec3{1e4, 1e4, 1e4})
				continue
			}
			a, b := lo[first], hi[first]
			for i := first + 1; i < end; i++ {
				a, b = vmin(a, lo[i]), vmax(b, hi[i])
			}
			if a[0] > b[0] { // nothing left in it
				a, b = vec3{0, -9001, 0}, vec3{0, -9000, 0}
			}
			pv3(d, r, a)
			pv3(d, r+16, b)
		}
	}
}

func (g *golfDonor) finish() []byte {
	g.trees()
	if g.water == nil {
		return g.finish1()
	}
	g.water.finish(g.d)
	return g.water.grow.apply(g.finish1())
}
func (g *golfDonor) finish1() []byte {
	if g.story != nil { // sections follow each other without a gap, or the game crashes
		out, n := g.d, len(g.l.sec)
		if 0x10+16*(n+len(g.more)+1) > g.l.sec[0][0] {
			golfFail("no room for more sections")
		}
		for k, a := range append(g.more, *g.story) {
			a = append(a, make([]byte, -len(a)&15)...)
			align := 4
			if k == 0 && g.hard {
				align = 0x20
			}
			for i, x := range []int{len(out), len(a), align, 8} {
				pu32(out, 0x10+16*(n+k)+4*i, x)
			}
			out = append(out, a...)
		}
		return out
	}
	g.add = append(g.add, make([]byte, -len(g.add)&15)...)
	s := g.l.sec[4]
	out := slices.Concat(g.d[:s[0]+s[1]], g.add, g.d[g.l.sec[5][0]:])
	pu32(out, 0x10+4*16+4, s[1]+len(g.add))
	pu32(out, 0x10+5*16, s[0]+s[1]+len(g.add))
	return out
}
