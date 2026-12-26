package main

// Water, glass and light of the first game. Its materials say how much of them is seen (alpha of the material's color) and how the picture moves (the developers' own chunk 0x800000f6: two
// speeds, two swings). This game has the same: a material that blends (foam_Scrolling, falls1 of Waterhole) and tfbUVanimBlock. A mesh of the "alpha" kind is given that material;
// what it needs is new in the file, so the level's first two sections grow: objects at the end of section 1, their places in the pointer tables of section 0.

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"slices"
	"strings"
)

type gFlow [8]float64 // speed u v (pictures a second), swings a second u v, their size u v, where they begin u v

// m1flow reads how the picture of a material (its extension a..z) moves.
func m1flow(d []byte, a, z int) (f gFlow) {
	if a, z = m1kid(d, a, z, 0x800000f6); a == 0 || z-a < 65 || gu32(d, a+5) != 2 {
		return
	}
	for i := range f {
		f[i] = gf32(d, a+21+4*i)
	}
	if f[2] == 0 { // a swing that stands still: only its beginning
		f[4], f[6] = 0, 0
	}
	if f[3] == 0 {
		f[5], f[7] = 0, 0
	}
	return
}

// glassNames gives every see-through or moving material a picture of its own: NAME~how much is seen~movement. only = nil: all of them.
func glassNames(parts map[string]*m1Part, tex map[string]*rgba, light func(string) bool) map[string]gFlow {
	flows := map[string]gFlow{}
	for _, w := range parts {
		for i, see := range w.see {
			t := tex[w.mat[i]]
			if t == nil {
				continue
			}
			lines := light(w.mat[i]) && !t.clear() // bright lines on black: only the lines are seen
			flow := w.flow[i]
			if see >= 250 && !lines && flow == (gFlow{}) {
				continue
			}
			n := fmt.Sprintf("%s~%d", w.mat[i], see)
			if flow != (gFlow{}) {
				n += fmt.Sprintf("~%.3g", flow)
			}
			if tex[n] == nil {
				c := &rgba{t.w, t.h, slices.Clone(t.p)}
				for o := 3; o < len(c.p); o += 4 {
					if lines {
						c.p[o] = max(c.p[o-3], c.p[o-2], c.p[o-1])
					}
					if see < 250 {
						c.p[o] = uint8(int(c.p[o]) * int(see) / 255)
					}
				}
				tex[n], flows[n] = c, flow
			}
			w.mat[i] = n
		}
	}
	return flows
}

func isGlass(name string) bool { return strings.Contains(name, "~") }

// gGrow collects what is new in section 1 of a level.
type gGrow struct {
	l          *gLevel
	add        []byte
	objs, ptrs []int // places in the section
}

func (g *gGrow) here() int {
	return g.l.sec[1][1] + len(g.add)
}

// object starts a new object, copied from one of its class; pointers in it are to be named by ptr.
func (g *gGrow) object(like, size int) int {
	at := g.here()
	g.add, g.objs = append(g.add, g.l.d[like:like+size]...), append(g.objs, at)
	return at
}
func (g *gGrow) set(at, v int) { pu32(g.add, at-g.l.sec[1][1], v) }
func (g *gGrow) ptr(at, v int) { g.set(at, v); g.ptrs = append(g.ptrs, at) }

// list makes an object list with these entries (places in section 1).
func (g *gGrow) list(like int, items ...int) int {
	at := g.object(like, 0x18)
	g.set(at+8, len(items))
	g.set(at+0xc, len(items))
	g.set(at+0x10, 1<<31|4*len(items))
	g.ptr(at+0x14, at+0x18)
	g.add = append(g.add, make([]byte, 4*len(items))...)
	for i, x := range items {
		g.ptr(at+0x18+4*i, x)
	}
	return at
}

// fixups reads a table of places, each a multiple of 4 behind the one before.
func fixups(b []byte, n int) (r []int) {
	q, high, cum := 0, false, 0
	nib := func() (v int) {
		if v = int(b[q] & 15); high {
			v = int(b[q] >> 4)
			q++
		}
		high = !high
		return
	}
	for range n {
		x := nib()
		v := x & 7
		for sh := 3; x&8 != 0; sh += 3 {
			x = nib()
			v |= x & 7 << sh
		}
		cum += 4 + v*4
		r = append(r, cum)
	}
	return
}
func packFixups(r []int) (b []byte) {
	high, was := false, 0
	for _, x := range r {
		for v := (x - was - 4) / 4; ; {
			n := v & 7
			if v >>= 3; v > 0 {
				n |= 8
			}
			if high {
				b[len(b)-1] |= byte(n << 4)
			} else {
				b = append(b, byte(n))
			}
			if high = !high; v == 0 {
				break
			}
		}
		was = x
	}
	return
}

// apply puts everything into a finished level.
func (g *gGrow) apply(d []byte) []byte {
	if len(g.add) == 0 {
		return d
	}
	g.add = append(g.add, make([]byte, -g.here()&15)...)
	var secs [][2]int
	for o := 0x10; ; o += 16 {
		a, n := gu32(d, o), gu32(d, o+4)
		if len(secs) > 0 && a != secs[len(secs)-1][0]+secs[len(secs)-1][1] || a == 0 {
			break
		}
		secs = append(secs, [2]int{a, n})
	}
	s0 := secs[0]
	b := d[s0[0] : s0[0]+s0[1]]
	first := gu32(b, 0x14)
	out := slices.Clone(b[:first])
	for i, p := 0, first; i < gu32(b, 0x10); i++ {
		c := b[p : p+gu32(b, p+16)]
		p += len(c)
		if t := gu32(c, 0); t == 5 || t == 6 {
			r := fixups(c[gu32(c, 20):], gu32(c, 12))
			r = append(r, map[int][]int{5: g.objs, 6: g.ptrs}[t]...)
			slices.Sort(r)
			r = slices.Compact(r)
			pay := packFixups(r)
			pay = append(pay, make([]byte, -len(pay)&3)...)
			c = append(slices.Clone(c[:gu32(c, 20)]), pay...)
			pu32(c, 12, len(r))
			pu32(c, 16, len(c))
		}
		out = append(out, c...)
	}
	out = append(out, make([]byte, -len(out)&15)...)
	s1 := secs[1]
	r := slices.Concat(d[:s0[0]], out, d[s1[0]:s1[0]+s1[1]], g.add, d[s1[0]+s1[1]:])
	at := s0[0]
	for i, s := range secs {
		n := s[1]
		switch i {
		case 0:
			n = len(out)
		case 1:
			n += len(g.add)
		}
		pu32(r, 0x10+16*i, at)
		pu32(r, 0x14+16*i, n)
		at += n
	}
	if at != len(r) {
		golfFail("the level did not grow right: %d, %d", at, len(r))
	}
	return r
}

// gWater is the blending material of a level.
//
// The world is drawn in groups (igMaterialGroup), one per kind of shader: +0x1c its meshes, +0x24 a number for each (information<<24 | shader<<18 | state<<12 | pictures: places in the
// lists of +0x20, from 1), +0x28 a tree of boxes over ranges of them (32 bytes: lower corner, how many nodes to the next of the same height, 0 = the last, +1<<16 = a leaf; upper corner,
// end<<16 | start). The states of a mesh itself only count in a group that has them, so the new water moves to the group of the foam.
type gWet struct {
	tech   int
	id     int
	lo, hi vec3
}
type gWater struct {
	group            int // of foam_Scrolling
	mine             []gWet
	slot             map[int]int // where the list of its group names a mesh
	tech             int         // foam_Scrolling
	see, solid       int         // state lists: blended / blended and hiding what is behind
	lists, list, uvs int         // examples of the classes
	uv, params, none int
	flows            map[string]gFlow
	grow             *gGrow
}

func findWater(l *gLevel, flows map[string]gFlow) *gWater {
	w := &gWater{slot: map[int]int{}, flows: flows, grow: &gGrow{l: l}}
	for _, t := range l.find("igTechniqueInstance") {
		switch n := l.name(t); {
		case n == "foam_Scrolling" && w.tech == 0:
			w.tech, w.see, w.uvs = t, l.ptr(t+0x38), l.ptr(t+0x30)
			w.lists = l.ptr(t + 0x48)
			w.list = l.items(w.lists, "igAttrList")[0].at
			w.params = l.items(w.list, "igShaderParametersAttr")[0].at
			w.uv = l.items(w.uvs, "tfbUVanimBlock")[0].at
		case n == "falls1":
			w.solid = l.ptr(t + 0x38)
		}
	}
	if w.tech == 0 || w.solid == 0 || w.uvs == 0 {
		return nil
	}
	for _, m := range l.find("igMaterialGroup") {
		for _, x := range l.items(l.ptr(m+0x1c), "igTechniqueInstance") {
			if x.at == w.tech {
				w.group = m
			}
			w.slot[x.at] = x.slot
		}
	}
	return w
}

// use turns a mesh into water: tech = its igTechniqueInstance, binds = its pictures, unit 0 first.
func (w *gWater) use(d []byte, tech int, name string, binds []int, lo, hi vec3) {
	l, g := w.grow.l, w.grow
	rel := func(a int) int { return a - l.sec[1][0] }
	items := []int{}
	for _, b := range binds {
		items = append(items, rel(b))
	}
	list := g.list(w.list, append(items, rel(w.params))...)
	pu32(d, tech+0x48, g.list(w.lists, list))
	var see int // no number in the name: see-through for another reason
	fmt.Sscanf(name[strings.Index(name, "~")+1:], "%d", &see)
	pu32(d, tech+0x38, rel(map[bool]int{true: w.see, false: w.solid}[see < 250]))
	pu32(d, tech+0x10, l.word(w.tech+0x10))
	w.mine = append(w.mine, gWet{tech, map[bool]int{true: 0x01082002, false: 0x02083003}[see < 250], lo, hi})
	for o := 0x3c; o <= 0x44; o += 4 {
		copy(d[tech+o:tech+o+4], l.d[w.tech+o:])
	}
	if f := w.flows[name]; f != (gFlow{}) {
		var b bytes.Buffer
		for i := range 2 {
			binary.Write(&b, binary.LittleEndian, []float32{1, float32(f[i]), float32(f[4+i]), float32(f[6+i]), float32(f[2+i]), 0})
		}
		var two [2]int
		for i := range two {
			two[i] = g.object(w.uv, 0x40)
			copy(g.add[two[i]+8-l.sec[1][1]:], b.Bytes())
		}
		pu32(d, tech+0x30, g.list(w.uvs, two[:]...))
		g.ptrs = append(g.ptrs, rel(tech+0x30))
	}
}

// finish moves the new water into the group of the foam.
func (w *gWater) finish(d []byte) {
	if len(w.mine) == 0 {
		return
	}
	l, g := w.grow.l, w.grow
	rel := func(a int) int { return a - l.sec[1][0] }
	for _, x := range w.mine { // its old group names a mesh that shows nothing instead
		pu32(d, w.slot[x.tech], rel(w.none))
	}
	nodes, ids, tree := l.ptr(w.group+0x1c), l.ptr(w.group+0x24), l.ptr(w.group+0x28)
	var list []int
	var num, box []byte
	n := len(w.mine)
	node := func(lo, hi vec3, a, b int) {
		at := len(box)
		box = append(box, make([]byte, 32)...)
		pv3(box, at, lo)
		pu32(box, at+12, a)
		pv3(box, at+16, hi)
		pu32(box, at+28, b)
	}
	node(vec3{-1e4, -1e4, -1e4}, vec3{1e4, 1e4, 1e4}, 0, n<<16)
	for i, x := range w.mine {
		list = append(list, rel(x.tech))
		num = binary.LittleEndian.AppendUint32(num, uint32(x.id))
		node(x.lo.sub(vec3{.5, .5, .5}), x.hi.add(vec3{.5, .5, .5}), map[bool]int{true: 1 << 16, false: 1<<16 | 1}[i == n-1], (i+1)<<16|i)
	}
	pu32(d, w.group+0x1c, g.list(nodes, list...))
	pu32(d, w.group+0x24, g.data(ids, n, num))
	pu32(d, w.group+0x28, g.data(tree, n+1, box))
}

// data makes a list of plain numbers.
func (g *gGrow) data(like, n int, b []byte) int {
	for g.here()&15 != 8 { // the data behind it begin at a multiple of 16
		g.add = append(g.add, 0)
	}
	at := g.object(like, 0x18)
	g.set(at+8, n)
	g.set(at+0xc, n)
	g.set(at+0x10, g.l.word(like+0x10)&^0xffffff|len(b))
	g.ptr(at+0x14, at+0x18)
	g.add = append(g.add, b...)
	return at
}
