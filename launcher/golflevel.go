package main

// The minigolf holes of the first game in this one, made on the player's computer from their own copy (Levels/golf.stream) and this game's level
// golf_foosaBall. Port of tools/mad1/*.py (the developers' version, with the reasons); formats and findings: MAD1-PORT-NOTES.md.
// This file: reading a level of this game, its collision (Havok) and the containers of the first game. golf.go: the conversion.

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"slices"
	"sort"
	"strings"
)

type golfErr struct{ error }

func golfFail(f string, a ...any) { panic(golfErr{fmt.Errorf(f, a...)}) }
func gu32(d []byte, o int) int    { return int(binary.LittleEndian.Uint32(d[o:])) }
func gu16(d []byte, o int) int    { return int(binary.LittleEndian.Uint16(d[o:])) }
func gf32(d []byte, o int) float64 {
	return float64(math.Float32frombits(binary.LittleEndian.Uint32(d[o:])))
}
func gv3(d []byte, o int) vec3 { return vec3{gf32(d, o), gf32(d, o+4), gf32(d, o+8)} }
func pu32(d []byte, o, v int)  { binary.LittleEndian.PutUint32(d[o:], uint32(v)) }
func pf32(d []byte, o int, v float64) {
	binary.LittleEndian.PutUint32(d[o:], math.Float32bits(float32(v)))
}
func pv3(d []byte, o int, v vec3) {
	for i := range v {
		pf32(d, o+4*i, v[i])
	}
}
func (a vec3) add(b vec3) vec3      { return vec3{a[0] + b[0], a[1] + b[1], a[2] + b[2]} }
func (a vec3) sub(b vec3) vec3      { return vec3{a[0] - b[0], a[1] - b[1], a[2] - b[2]} }
func (a vec3) scale(k float64) vec3 { return vec3{a[0] * k, a[1] * k, a[2] * k} }
func (a vec3) dot(b vec3) float64   { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2] }
func (a vec3) length() float64      { return math.Sqrt(a.dot(a)) }
func (a vec3) cross(b vec3) vec3 {
	return vec3{a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0]}
}
func vmin(a, b vec3) vec3            { return vec3{min(a[0], b[0]), min(a[1], b[1]), min(a[2], b[2])} }
func vmax(a, b vec3) vec3            { return vec3{max(a[0], b[0]), max(a[1], b[1]), max(a[2], b[2])} }
func gclamp(x, a, b float64) float64 { return max(a, min(b, x)) }
func cString(b []byte) string        { s, _, _ := bytes.Cut(b, []byte{0}); return string(s) }

// gLevel is a level file (IGZ) of this game: d stays as it was read.
type gLevel struct {
	d          []byte
	sec        [][2]int // place, size
	cls, str   []string
	size, base []int // object size per class; place of every memory handle
	tab        int   // the table of the handles
	ext        []int // hashes of the things outside the file
	fix4, fix6 map[int]bool
	obj        map[int]int
	addr       []int
}

func readLevel(d []byte) *gLevel {
	l := &gLevel{d: d, fix4: map[int]bool{}, fix6: map[int]bool{}, obj: map[int]int{}}
	for o, prev := 0x10, -1; o+16 <= len(d) && len(l.sec) < 32; o += 16 {
		a, n := gu32(d, o), gu32(d, o+4)
		if len(l.sec) > 0 && a != prev || a == 0 && n == 0 {
			break
		}
		l.sec, prev = append(l.sec, [2]int{a, n}), a+n
	}
	if len(l.sec) < 2 { // (global.bld has fewer than the levels)
		golfFail("not a level of this game")
	}
	s0 := l.sec[0][0]
	var tables []int
	for i, p := 0, s0+gu32(d, s0+0x14); i < gu32(d, s0+0x10); i++ {
		n, pay, end := gu32(d, p+12), p+0x18, p+gu32(d, p+16)
		switch t := gu32(d, p); t {
		case 0: // class names
			for _, s := range bytes.Split(d[pay:end], []byte{0}) {
				if len(s) > 0 {
					l.cls = append(l.cls, string(s))
				}
			}
		case 1: // strings
			for q := pay; n > 0; n-- {
				s := cString(d[q:end])
				l.str, q = append(l.str, s), q+len(s)+1
			}
		case 2:
			for i := range n {
				l.ext = append(l.ext, gu32(d, pay+4*i))
			}
		case 13:
			for i := range n {
				l.size = append(l.size, gu32(d, pay+4*i))
			}
		case 11:
			l.tab = pay
			for i := range n {
				ref := gu32(d, pay+8*i+4)
				b := -1
				if s := ref>>24 + 1; s < len(l.sec) {
					b = l.sec[s][0] + ref&0xffffff
				}
				l.base = append(l.base, b)
			}
		case 4, 5, 6:
			tables = append(tables, p)
		}
		p = end
	}
	for _, p := range tables {
		t, q, high, cum := gu32(d, p), p+0x18, false, 0
		nib := func() (v int) {
			if v = int(d[q] & 15); high {
				v = int(d[q] >> 4)
				q++
			}
			high = !high
			return
		}
		for range gu32(d, p+12) {
			n := nib()
			v := n & 7
			for sh := 3; n&8 != 0; sh += 3 {
				n = nib()
				v |= n & 7 << sh
			}
			cum += 4 + v*4
			a := l.resolve(cum)
			if a < 0 {
				continue
			}
			switch t {
			case 4:
				l.fix4[a] = true
			case 6:
				l.fix6[a] = true
			case 5:
				if s := l.sec[1]; a >= s[0] && a+4 <= s[0]+s[1] && gu32(d, a) < len(l.cls) {
					l.obj[a] = gu32(d, a)
					l.addr = append(l.addr, a)
				}
			}
		}
	}
	sort.Ints(l.addr)
	return l
}

func (l *gLevel) resolve(v int) int {
	if s := v >> 24; s == 0 {
		return l.sec[1][0] + v
	} else if s < len(l.sec) {
		return l.sec[s][0] + v&0xffffff
	}
	return -1
}
func (l *gLevel) word(a int) int { return gu32(l.d, a) }
func (l *gLevel) class(a int) string {
	if c, ok := l.obj[a]; ok {
		return l.cls[c]
	}
	return ""
}
func (l *gLevel) osize(a int) int {
	if c, ok := l.obj[a]; ok {
		return l.size[c]
	}
	return 0
}

// ptr is the object a field points to, 0 = nothing.
func (l *gLevel) ptr(a int) int {
	if !l.fix6[a] || l.word(a) == 0 {
		return 0
	}
	return max(l.resolve(l.word(a)), 0)
}
func (l *gLevel) name(a int) string {
	for o := range l.osize(a) / 4 { // at +8, else the first string of the object
		if q := a + 8 + 4*o; l.fix4[q] && l.word(q) < len(l.str) && (o == 0 || l.str[l.word(q)] != "") {
			return l.str[l.word(q)]
		}
	}
	return ""
}
func (l *gLevel) find(class string) (r []int) {
	for _, a := range l.addr {
		if l.class(a) == class {
			r = append(r, a)
		}
	}
	return
}

// child is the first object of a class an object points to.
func (l *gLevel) child(a int, class string) int {
	for o := 8; o < l.osize(a); o += 4 {
		if p := l.ptr(a + o); p != 0 && l.class(p) == class {
			return p
		}
	}
	return 0
}

type gItem struct{ slot, at int } // place of the pointer, object
func (l *gLevel) items(a int, class string) (r []gItem) {
	if a == 0 || l.osize(a) == 0 {
		return
	}
	arr := l.ptr(a + 0x14)
	for i := 0; arr != 0 && i < l.word(a+8); i++ {
		if p := l.ptr(arr + 4*i); p != 0 && l.class(p) != "" && (class == "" || l.class(p) == class) {
			r = append(r, gItem{arr + 4*i, p})
		}
	}
	return
}
func (l *gLevel) geometries(tech int) (r []int) {
	for _, g := range l.items(l.ptr(tech+0x1c), "igGeometry") {
		r = append(r, g.at)
	}
	return
}

// gHavok is where the level's collision lies in the file.
type gHavok struct {
	at                int // the block itself
	data, shape, code int
	verts, tris, mats int
	tree              int // the code of the search tree
	move              vec3
}

func findHavok(d []byte) (h gHavok) {
	magic := []byte{0x57, 0xE0, 0xE0, 0x57, 0x10, 0xC0, 0xC0, 0x10}
	for i := 0; ; i++ {
		k := bytes.Index(d[i:], magic)
		if k < 0 {
			golfFail("no collision in the level")
		}
		i += k
		if i+0xd0 > len(d) || gu32(d, i+20) != 3 || cString(d[i+0x40:i+0x54]) != "__classnames__" || cString(d[i+0xa0:i+0xb4]) != "__data__" {
			continue
		}
		c0, cn := i+gu32(d, i+0x54), gu32(d, i+0x58)
		names := map[int]string{}
		for o := 0; o+5 < cn && d[c0+o+4] == 9; {
			s := cString(d[c0+o+5 : c0+cn])
			names[o+5] = s
			o += 6 + len(s)
		}
		f := func(k int) int { return gu32(d, i+0xb4+4*k) }
		h.at, h.data = i, i+f(0)
		at := map[string]int{}
		for o := h.data + f(3); o+12 <= h.data+f(4) && gu32(d, o) != 0xffffffff; o += 12 {
			if gu32(d, o+4) == 0 {
				at[names[gu32(d, o+8)]] = gu32(d, o)
			}
		}
		shape, ok := at[havokShape]
		if !ok {
			continue
		}
		h.shape = h.data + shape
		links := map[int]int{}
		for o := h.data + f(1); o+8 <= h.data+f(2) && gu32(d, o) != 0xffffffff; o += 8 {
			links[gu32(d, o)] = h.data + gu32(d, o+4)
		}
		h.verts, h.tris, h.mats = links[shape+0x44], links[shape+0x50], links[shape+0x5c]
		for o := h.data + f(2); o+12 <= h.data+f(3) && gu32(d, o) != 0xffffffff; o += 12 {
			if gu32(d, o) == at[havokQuery]+0x10 {
				h.code = h.data + gu32(d, o+8)
				h.tree = links[h.code-h.data+0x20]
			}
		}
		h.move = gv3(d, h.data+at["hkpRigidBody"]+0xe0+48)
		if h.verts == 0 || h.tris == 0 || h.mats == 0 || h.code == 0 || h.tree == 0 {
			golfFail("the level's collision is not as expected")
		}
		return
	}
}

// roomierHavok is a copy of the level's collision block whose lists hold more: the new ones lie behind the old data, the pointers to them are changed. at = the pointer to the block (its size stands before
// it); golfDonor.ground puts the copy into the file.
func roomierHavok(l *gLevel, d []byte, verts, tris int) (at int, b []byte) {
	h := findHavok(d)
	for p := range l.fix6 {
		if l.ptr(p) == h.at {
			at = p
		}
	}
	if at == 0 {
		golfFail("the level's collision is not as expected")
	}
	size, head := gu32(d, at-4)&0xffffff, h.data-h.at
	f := func(k int) int { return gu32(d, h.at+0xb4+4*k) }
	if head+f(6) > size {
		golfFail("the level's collision is not as expected")
	}
	b = slices.Clone(d[h.at : h.data+f(1)]) // everything before the lists of pointers
	links := slices.Clone(d[h.data+f(1) : h.data+f(6)])
	grow := func(ptr, count, n, bytes int) { // the pointer at ptr gets a list of n items
		if n <= gu32(d, count) {
			return
		}
		b = append(b, make([]byte, -len(b)&15)...)
		for o := 0; o+8 <= f(2)-f(1); o += 8 {
			if gu32(links, o) == ptr-h.data {
				pu32(links, o+4, len(b)-head)
				b = append(b, make([]byte, n*bytes)...)
				pu32(b, count-h.at, n)
				pu32(b, count-h.at+4, n|gu32(d, count+4)&^0x3fffffff) // how much there is room for, with its flags
				return
			}
		}
		golfFail("the level's collision is not as expected")
	}
	grow(h.shape+0x44, h.shape+0x48, 3*verts, 4)
	grow(h.shape+0x50, h.shape+0x54, 4*tris, 2)
	grow(h.shape+0x5c, h.shape+0x60, tris, 1)
	grow(h.code+0x20, h.code+0x24, gu32(d, h.code+0x24)*3/2, 1)
	b = append(b, make([]byte, -len(b)&15)...)
	more := len(b) - head - f(1)
	for k := 1; k <= 6; k++ {
		pu32(b, 0xb4+4*k, f(k)+more)
	}
	return at, append(b, links...)
}

// moppTree is Havok's search tree over triangles (tools/mad1/mopp.py explains the code).
func moppTree(v []vec3, tri [][3]int) (code []byte, org vec3, scale float64) {
	lo, hi := v[0], v[0]
	for _, p := range v {
		lo, hi = vmin(lo, p), vmax(hi, p)
	}
	org = lo.sub(vec3{.05, .05, .05})
	e := hi.add(vec3{.05, .05, .05}).sub(org)
	st := max(e[0], e[1], e[2]) / 254
	type box struct {
		lo, hi [3]int
		mid    vec3
	}
	bx := make([]box, len(tri))
	for i, t := range tri {
		a, b, c := v[t[0]], v[t[1]], v[t[2]]
		l, h := vmin(vmin(a, b), c), vmax(vmax(a, b), c)
		for k := range 3 {
			bx[i].lo[k] = int(gclamp(math.Floor((l[k]-org[k]-.01)/st), 0, 254))
			bx[i].hi[k] = int(gclamp(math.Ceil((h[k]-org[k]+.01)/st), 1, 255))
		}
		bx[i].mid = a.add(b).add(c).scale(1. / 3)
	}
	var node func(i []int, bl, bh [3]int) []byte
	node = func(ix []int, bl, bh [3]int) (out []byte) {
		l, h, ml, mh := bx[ix[0]].lo, bx[ix[0]].hi, bx[ix[0]].mid, bx[ix[0]].mid
		for _, i := range ix {
			for k := range 3 {
				l[k], h[k] = min(l[k], bx[i].lo[k]), max(h[k], bx[i].hi[k])
			}
			ml, mh = vmin(ml, bx[i].mid), vmax(mh, bx[i].mid)
		}
		for k := range 3 {
			if l[k] > bl[k] || h[k] < bh[k] {
				out = append(out, byte(0x26+k), byte(l[k]), byte(h[k]))
			}
		}
		if len(ix) == 1 {
			if ix[0] < 32 {
				return append(out, byte(0x30+ix[0]))
			}
			return append(out, 0x51, byte(ix[0]>>8), byte(ix[0]))
		}
		k, s := 0, mh.sub(ml)
		for j := 1; j < 3; j++ {
			if s[j] > s[k] {
				k = j
			}
		}
		ix = append([]int(nil), ix...)
		sort.SliceStable(ix, func(a, b int) bool { return bx[ix[a]].mid[k] < bx[ix[b]].mid[k] })
		a, b := ix[:len(ix)/2], ix[len(ix)/2:]
		ha, lb := 0, 255
		for _, i := range a {
			ha = max(ha, bx[i].hi[k])
		}
		for _, i := range b {
			lb = min(lb, bx[i].lo[k])
		}
		h2, l2 := h, l
		h2[k], l2[k] = ha, lb
		ca, cb := node(a, l, h2), node(b, l2, h)
		if len(ca) < 256 {
			out = append(out, byte(0x10+k), byte(ha), byte(lb), byte(len(ca)))
		} else if len(ca) < 65536 {
			out = append(out, byte(0x23+k), byte(ha), byte(lb), 0, 0, byte(len(ca)>>8), byte(len(ca)))
		} else {
			golfFail("too many triangles")
		}
		return append(append(out, ca...), cb...)
	}
	all := make([]int, len(tri))
	for i := range all {
		all[i] = i
	}
	return node(all, [3]int{-1, -1, -1}, [3]int{999, 999, 999}), org, 65536 / st
}

// ---- the first game ----

func m1kids(d []byte, a, z int, f func(t, a, z int) bool) {
	for a+12 <= z {
		n := gu32(d, a+4)
		if n < 0 || a+12+n > z || !f(gu32(d, a), a+12, a+12+n) {
			return
		}
		a += 12 + n
	}
}
func m1kid(d []byte, a, z, want int) (p, q int) {
	m1kids(d, a, z, func(t, a, z int) bool {
		if t == want {
			p, q = a, z
		}
		return p == 0
	})
	return
}

// m1texture is the texture name of a material.
func m1texture(d []byte, a, z int) string {
	if a, z = m1kid(d, a, z, 6); a == 0 {
		return ""
	}
	if a, z = m1kid(d, a, z, 2); a == 0 {
		return ""
	}
	return cString(d[a:z])
}

type m1Part struct {
	p    []vec3
	n    []vec3
	uv   [][2]float64
	c    [][4]uint8
	tri  [][4]int // corners, material
	mat  []string
	see  []uint8    // how solid each material of a world is, 255 = fully
	flow []gFlow    // how its picture moves
	tint [][3]uint8 // its color
}
type m1Object struct {
	name string
	m    [16]float64
}

func (o m1Object) at() vec3       { return vec3{o.m[12], o.m[13], o.m[14]} }
func (o m1Object) row(k int) vec3 { return vec3{o.m[4*k], o.m[4*k+1], o.m[4*k+2]} }

// m1World reads the world pieces (RpWorld), m1Objects the placed things of a level.
func m1Read(d []byte) (parts map[string]*m1Part, objs []m1Object) {
	parts = map[string]*m1Part{}
	for o := 0; o+12 <= len(d); {
		t, n := gu32(d, o), gu32(d, o+4)
		if o+12+n > len(d) {
			break
		}
		b := d[o+12 : o+12+n]
		o += 12 + n
		if t == 0x716 && bytes.Contains(b[:min(200, n)], []byte("rwID_WORLD")) {
			i := bytes.Index(b[100:], []byte{0x0b, 0, 0, 0})
			if i < 0 {
				golfFail("world without content")
			}
			i += 100
			w := &m1Part{}
			var rec func(a, z int)
			rec = func(a, z int) {
				m1kids(b, a, z, func(t, p, q int) bool {
					switch t {
					case 8:
						var own []string
						var tint [][3]uint8
						var see []uint8
						var flow []gFlow
						list := 0
						m1kids(b, p, q, func(t, p, q int) bool {
							if t == 7 {
								own, see = append(own, m1texture(b, p, q)), append(see, 255)
								if a, _ := m1kid(b, p, q, 1); a != 0 {
									see[len(see)-1] = b[a+7]
									tint = append(tint, [3]uint8(b[a+4:]))
								} else {
									tint = append(tint, [3]uint8{255, 255, 255})
								}
								a, z := m1kid(b, p, q, 3)
								flow = append(flow, m1flow(b, a, z))
							} else if t == 1 && list == 0 {
								list = p
							}
							return true
						})
						for i := range gu32(b, list) { // -1 = a material of its own, else the same as number x
							if x := int(int32(gu32(b, list+4+4*i))); x >= 0 {
								w.mat, w.see, w.flow, w.tint = append(w.mat, w.mat[x]), append(w.see, w.see[x]), append(w.flow, w.flow[x]), append(w.tint, w.tint[x])
							} else {
								w.mat, own = append(w.mat, own[0]), own[1:]
								w.see, see = append(w.see, see[0]), see[1:]
								w.flow, flow = append(w.flow, flow[0]), flow[1:]
								w.tint, tint = append(w.tint, tint[0]), tint[1:]
							}
						}
					case 0xA:
						rec(p, q)
					case 9:
						p2, q2 := p+12, p+12+gu32(b, p+4)
						base, nt, nv := gu32(b, p2), gu32(b, p2+4), gu32(b, p2+8)
						if nv == 0 {
							return true
						}
						k, v0, ts := p2+44, len(w.p), q2-8*nt
						uv := ts-k-12*nv == 12*nv
						for i := range nv {
							w.p = append(w.p, gv3(b, k+12*i))
							var u [2]float64
							if c := k + 12*nv + 4*i; c+4 <= ts {
								w.c = append(w.c, [4]uint8(b[c:]))
							} else {
								w.c = append(w.c, [4]uint8{})
							}
							if uv {
								u = [2]float64{gf32(b, k+16*nv+8*i), gf32(b, k+16*nv+8*i+4)}
							}
							w.uv = append(w.uv, u)
						}
						for i := range nt {
							w.tri = append(w.tri, [4]int{gu16(b, ts+8*i) + v0, gu16(b, ts+8*i+2) + v0, gu16(b, ts+8*i+4) + v0, gu16(b, ts+8*i+6) + base})
						}
					}
					return true
				})
			}
			rec(i+12, i+12+gu32(b, i+4))
			w.paint()
			nm := cString(b[8:80])
			parts[nm[strings.LastIndexByte(nm, '_')+1:]] = w
		}
		if t == 0x704 {
			var c string
			var x m1Object
			has := false
			for i := 4; i+8 <= len(b); {
				z, k := gu32(b, i), gu32(b, i+4)
				if z < 8 || i+z > len(b) {
					break
				}
				v := b[i+8 : i+z]
				switch {
				case k == 0x20000000:
				case k == 0x80000000:
					c = cString(v)
				case (c == "CTFBCommand" || c == "CProtoActor") && k == 0 && x.name == "":
					x.name = cString(v)
				case c == "CSystemCommands" && len(v) == 64:
					has = true
					for j := range x.m {
						x.m[j] = gf32(v, 4*j)
					}
				}
				i += z
			}
			if has {
				objs = append(objs, x)
			}
		}
	}
	if w := m1Inst(d); w != nil {
		parts["Inst"] = w
	}
	return
}

// paint puts the colors of the materials into the corners; a corner two materials share is doubled.
func (w *m1Part) paint() {
	at := map[[2]int]int{}
	for i, t := range w.tri {
		if t[3] >= len(w.tint) || w.tint[t[3]] == ([3]uint8{255, 255, 255}) {
			continue
		}
		for j, v := range t[:3] {
			n, ok := at[[2]int{v, t[3]}]
			if !ok {
				n = len(w.p)
				c := w.c[v]
				for k, x := range w.tint[t[3]] {
					c[k] = uint8(int(c[k]) * int(x) / 255)
				}
				at[[2]int{v, t[3]}] = n
				w.p, w.uv, w.c = append(w.p, w.p[v]), append(w.uv, w.uv[v]), append(w.c, c)
			}
			w.tri[i][j] = n
		}
	}
}

type rgba struct {
	w, h int
	p    []uint8 // 4 bytes a pixel
}

func (m *rgba) clear() bool { // has it holes?
	for i := 3; i < len(m.p); i += 4 {
		if m.p[i] < 250 {
			return true
		}
	}
	return false
}

// m1Textures: 16 or 256 colors, one byte a pixel in the Xbox order, colors BGRA; only the largest step is read.
func m1Textures(d []byte) map[string]*rgba {
	out := map[string]*rgba{}
	for a := 0; ; a++ {
		k := bytes.Index(d[a:], []byte{0x15, 0, 0, 0})
		if k < 0 {
			return out
		}
		a += k
		p := a + 24
		if p+92 > len(d) || gu32(d, a+4) > 4<<20 || gu32(d, a+12) != 1 || gu32(d, p) != 5 {
			continue
		}
		f, w, h, n := gu32(d, p+72), gu16(d, p+80), gu16(d, p+82), 256
		if f&0x4000 != 0 {
			n = 32
		}
		if f&0x6000 == 0 || w == 0 || h == 0 || p+92+4*n+w*h > len(d) {
			continue
		}
		pal, px := d[p+92:], d[p+92+4*n:]
		m := &rgba{w, h, make([]uint8, 4*w*h)}
		for y := range h {
			for x := range w {
				r, b := 0, 0
				for i := 0; 1<<i < max(w, h); i++ { // the bits of x and y take turns while both have some left
					if 1<<i < w {
						r |= x >> i & 1 << b
						b++
					}
					if 1<<i < h {
						r |= y >> i & 1 << b
						b++
					}
				}
				c := pal[4*min(int(px[r]), n-1):]
				copy(m.p[4*(y*w+x):], []uint8{c[2], c[1], c[0], c[3]})
			}
		}
		out[cString(d[p+8:p+40])] = m
	}
}

// m1Model is a model (.dff) in its stored pose.
func m1Model(d []byte, name string) *m1Part {
	b, err := mad1Find(d, name)
	if err != nil {
		panic(golfErr{err})
	}
	return m1Clump(b, name)
}

// m1Inst is the scenery of a level that is there many times (plants, lamps, whole houses): one clump beside the worlds. nil = there is none.
func m1Inst(d []byte) *m1Part {
	for o := 0; o+12 <= len(d); {
		t, n := gu32(d, o), gu32(d, o+4)
		if n < 0 || o+12+n > len(d) {
			break
		}
		b := d[o+12 : o+12+n]
		o += 12 + n
		if h := b[:min(200, n)]; t == 0x716 && bytes.Contains(h, []byte("rwID_CLUMP")) && bytes.Contains(h[:min(100, len(h))], []byte("_Inst\x00")) {
			w := m1Clump(b, "Inst")
			w.paint()
			return w
		}
	}
	return nil
}
func m1Clump(b []byte, name string) *m1Part {
	at := 0 // a model that begins with its own data and fills the rest
	for at+36 < len(b) && (gu32(b, at) != 0x10 || gu32(b, at+12) != 1 || gu32(b, at+16) != 12 || at+12+gu32(b, at+4) > len(b)) {
		at++
	}
	if at+36 >= len(b) {
		golfFail("%s: no model", name)
	}
	a, z := at+12, at+12+gu32(b, at+4)
	p, q := m1kid(b, a, z, 0xE)
	p, _ = m1kid(b, p, q, 1)
	var frames []mad1Bone
	for k := range gu32(b, p) {
		o := p + 4 + 56*k
		f := mad1Bone{mat3{[3]float64(gv3(b, o)), [3]float64(gv3(b, o+12)), [3]float64(gv3(b, o+24))}, gv3(b, o+36)}
		if up := int(int32(gu32(b, o+48))); up >= 0 {
			f = mad1Bone{f.r.mul(frames[up].r), f.p.mul(frames[up].r).add(frames[up].p)}
		}
		frames = append(frames, f)
	}
	r := &m1Part{}
	var geo []*m1Part
	gp, gq := m1kid(b, a, z, 0x1A)
	m1kids(b, gp, gq, func(t, p, q int) bool {
		if t != 0xF {
			return true
		}
		g := &m1Part{}
		s, _ := m1kid(b, p, q, 1)
		fm, nt, nv := gu32(b, s), gu32(b, s+4), gu32(b, s+8)
		s += 16
		for i := range nv {
			c := [4]uint8{255, 255, 255, 255}
			if fm&8 != 0 {
				c = [4]uint8(b[s+4*i:])
			}
			g.c = append(g.c, c)
		}
		if fm&8 != 0 {
			s += 4 * nv
		}
		sets := fm >> 16 & 255
		if sets == 0 && fm&0x80 != 0 {
			sets = 2
		} else if sets == 0 && fm&4 != 0 {
			sets = 1
		}
		for i := range nv {
			var u [2]float64
			if sets > 0 {
				u = [2]float64{gf32(b, s+8*i), gf32(b, s+8*i+4)}
			}
			g.uv = append(g.uv, u)
		}
		s += 8 * nv * sets
		mp, mq := m1kid(b, p, q, 8)
		var own []int
		m1kids(b, mp, mq, func(t, p, q int) bool {
			if t == 7 {
				x, k, see, tint := m1texture(b, p, q), 0, uint8(255), [3]uint8{255, 255, 255}
				if a, _ := m1kid(b, p, q, 1); a != 0 {
					see, tint = b[a+7], [3]uint8(b[a+4:])
				}
				a, z := m1kid(b, p, q, 3)
				flow := m1flow(b, a, z)
				for k < len(r.mat) && (r.mat[k] != x || r.see[k] != see || r.tint[k] != tint || r.flow[k] != flow) {
					k++
				}
				if k == len(r.mat) {
					r.mat, r.see, r.tint, r.flow = append(r.mat, x), append(r.see, see), append(r.tint, tint), append(r.flow, flow)
				}
				own = append(own, k)
			}
			return true
		})
		for i := range nt {
			g.tri = append(g.tri, [4]int{gu16(b, s+8*i+2), gu16(b, s+8*i), gu16(b, s+8*i+6), own[gu16(b, s+8*i+4)]})
		}
		s += 8*nt + 24
		for i := range nv {
			g.p = append(g.p, gv3(b, s+12*i))
			var n vec3
			if fm&0x10 != 0 {
				n = gv3(b, s+12*(nv+i))
			}
			g.n = append(g.n, n)
		}
		geo = append(geo, g)
		return true
	})
	m1kids(b, a, z, func(t, p, q int) bool {
		if t == 0x14 {
			s, _ := m1kid(b, p, q, 1)
			f, g, n := frames[gu32(b, s)], geo[gu32(b, s+4)], len(r.p)
			for i := range g.p {
				r.p, r.n, r.uv = append(r.p, g.p[i].mul(f.r).add(f.p)), append(r.n, g.n[i].mul(f.r)), append(r.uv, g.uv[i])
			}
			r.c = append(r.c, g.c...)
			for _, t := range g.tri {
				r.tri = append(r.tri, [4]int{t[0] + n, t[1] + n, t[2] + n, t[3]})
			}
		}
		return true
	})
	return r
}

const havokShape, havokQuery = "tfbSimpleMeshShape", "tfbTriangleCollisionQuerie"
