package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"slices"
	"sort"
	"strings"
)

// ---- meshes ----

type gVertex struct {
	uv      [3][2]float32
	p       [3]float32
	c       [4]uint8
	n, t, b [3]float32
}

func f32s(v vec3) [3]float32 { return [3]float32{float32(v[0]), float32(v[1]), float32(v[2])} }

// frameOf gives tangent and binormal to a normal.
func frameOf(n vec3) (t, b vec3) {
	t = n.cross(vec3{0, 0, 1})
	if t.length() < .1 {
		t = n.cross(vec3{1, 0, 0})
	}
	t = t.scale(1 / t.length())
	return t, n.cross(t)
}

type gBind struct{ list, slot, at int } // list object, pointer in it, binding
type gSlot struct {
	name   string
	vb, ib int
	boxes  []int
	binds  []gBind
	tech   int
}

// golfDonor hands out the meshes of golf_foosaBall (its own course is hidden): each keeps its material and gets new vertices, indices and textures.
type golfDonor struct {
	l      *gLevel
	d      []byte
	add    []byte
	slots  map[string][]gSlot
	free   []int
	pics   map[string]int
	dxt    [2]int             // DXT1, DXT5: their numbers in the level's list of things outside
	skip   func([3]vec3) bool // triangles of the first game that are left out
	story  *[]byte            // not nil: the new blocks go into sections of their own (storylevel.go), this is the last one
	more   [][]byte           // the ones before it
	hard   bool               // the first of them holds the collision, which has to lie at multiples of 16 in memory
	water  *gWater            // for see-through things (glass.go)
	made   [][2]int           // corners and indices of the new meshes, in order
	single bool               // no two meshes with the same numbers from now on: the runtime knows a mesh by them
	at     map[int][2]vec3    // where the new meshes are, by igTechniqueInstance
}

func (g *golfDonor) image(b int) int { return g.l.child(g.l.ptr(b+0x10), "igImage2") }
func (g *golfDonor) binds(t int) (r []gBind) {
	for _, o := range []int{0x38, 0x48} {
		for _, l := range g.l.items(g.l.ptr(t+o), "igAttrList") {
			for _, x := range g.l.items(l.at, "igTextureBindAttr2") {
				r = append(r, gBind{l.at, x.slot, x.at})
			}
		}
	}
	return
}
func (g *golfDonor) buffers(geo int) (vb, ib int) {
	if a := g.l.items(g.l.ptr(geo+0x20), "igGeometryAttr"); len(a) > 0 {
		return g.l.ptr(a[0].at + 0x10), g.l.ptr(a[0].at + 0x14)
	}
	return
}
func (g *golfDonor) hide(ib int) { pu32(g.d, ib+8, 0); pu32(g.d, g.l.ptr(ib+0x10), 0) }

func newGolfDonor(l *gLevel, d []byte) *golfDonor { return newDonor(l, d, false) }
func newDonor(l *gLevel, d []byte, story bool) *golfDonor {
	g := &golfDonor{l: l, d: d, slots: map[string][]gSlot{}, pics: map[string]int{}, at: map[int][2]vec3{}, dxt: [2]int{2, 1}}
	if story {
		g.dxt, g.story = [2]int{slices.Index(l.ext, 0x9b23f154), slices.Index(l.ext, 0xe2befd94)}, new([]byte)
		if g.dxt[0] < 0 || g.dxt[1] < 0 {
			golfFail("no picture formats in the level")
		}
	}
	kindOf := func(n string) string {
		if story {
			return storyKind(n)
		}
		for _, k := range [][2]string{{"woodOld", "solid"}, {"zpenguins_wood_Lo_wood", "solid"}, {"wood_lighe", "solid"}, {"ZebrTree_Branches15", "solid"}, {"Lo_wood_med", "solid"}, {"ZebraTree_Bark2", "solid"},
			{"LionRock_JL_1", "blend"}, {"Grass_Dirt_Blend", "blend"}, {"Grass_Sand_Blend", "blend"}} {
			if strings.HasPrefix(n, k[0]) {
				return k[1]
			}
		}
		switch n {
		case "ZebraTree_Leaves15", "accacia_tree_Leaves_canopy", "acacia_512sm6":
			return "alpha"
		case "FlowerBush":
			return "solid"
		}
		return ""
	}
	var binds []int
	other, count := map[int]bool{}, map[string]int{}
	for _, t := range l.find("igTechniqueInstance") {
		n, bs, hid := l.name(t), g.binds(t), true
		for _, geo := range l.geometries(t) {
			vb, ib := g.buffers(geo)
			if vb == 0 {
				hid = false
				continue
			}
			box, st, nv := l.ptr(geo+0xc), l.word(vb+0x2c), l.word(vb+8)
			slot := func(k string) {
				x := gSlot{n, vb, ib, nil, bs, t}
				for _, b := range []int{box, l.ptr(t + 0xc)} {
					if b != 0 {
						x.boxes = append(x.boxes, b)
					}
				}
				g.slots[k] = append(g.slots[k], x)
				count[k+n]++
			}
			if st == 76 && (story && strings.Contains(n, ":sky:") || n == "sky_orange_EL_tfb") {
				slot("sky")
				hid = false
				continue
			}
			lo, hi := vec3{}, vec3{}
			if po := map[int]int{76: 24, 56: 16}[st]; po > 0 && nv > 0 {
				a := l.base[l.word(vb+0x14)] + po
				lo, hi = gv3(l.d, a), gv3(l.d, a)
				for i := range nv {
					lo, hi = vmin(lo, gv3(l.d, a+i*st)), vmax(hi, gv3(l.d, a+i*st))
				}
			}
			s := lo.add(hi)
			if m := max(math.Abs(s[0]), math.Abs(s[1]), math.Abs(s[2])); !(m >= 12) || math.IsInf(m, 0) { // a model of an actor (its own coordinates), the sky or a sign
				hid = false
				continue
			}
			g.hide(ib)
			if k := kindOf(n); k != "" && len(bs) > 0 && box != 0 && st == 76 {
				if story { // never fades with the distance
					pf32(d, t+0x20, 0)
					pf32(d, t+0x24, 0)
				}
				slot(k)
			}
		}
		for _, b := range bs {
			if !hid {
				other[b.at], other[g.image(b.at)] = true, true
			} else if !slices.Contains(binds, b.at) {
				binds = append(binds, b.at)
			}
		}
	}
	for k, s := range g.slots { // the most common material first: the others tint
		sort.SliceStable(s, func(a, b int) bool { return count[k+s[a].name] > count[k+s[b].name] })
	}
	used := map[int]bool{}
	for _, b := range binds { // bindings whose picture nobody else shows
		if im := g.image(b); !other[b] && im != 0 && !other[im] && !used[im] && (!story || storyFree.MatchString(l.name(im))) {
			used[im] = true
			g.free = append(g.free, b)
		}
	}
	return g
}

// block stores data at the end of the level and points memory handle h to it.
func (g *golfDonor) block(h int, data []byte) {
	if g.story != nil {
		if len(*g.story)+len(data)+16 > 1<<24 {
			g.more = append(g.more, *g.story)
			*g.story = nil
		}
		a := append(*g.story, make([]byte, -len(*g.story)&15)...)
		pu32(g.d, g.l.tab+8*h, len(data))
		pu32(g.d, g.l.tab+8*h+4, (len(g.l.sec)+len(g.more)-1)<<24|len(a)) // number of the section - 1
		*g.story = append(a, data...)
		return
	}
	g.add = append(g.add, make([]byte, -len(g.add)&15)...)
	off := g.l.sec[4][1] + len(g.add)
	if off >= 1<<24 {
		golfFail("level too large")
	}
	pu32(g.d, g.l.tab+8*h, len(data))
	pu32(g.d, g.l.tab+8*h+4, 3<<24|off)
	g.add = append(g.add, data...)
}

// ground puts a collision block (roomierHavok) into a section of its own; at = the pointer to it. Before the first block.
func (g *golfDonor) ground(at int, b []byte) {
	pu32(g.d, at-4, gu32(g.d, at-4)&^0xffffff|len(b))
	pu32(g.d, at, (len(g.l.sec)-1)<<24)
	g.more, g.hard = append(g.more, b), true
}

func (g *golfDonor) bind(unit int, name string, m *rgba) int {
	key := fmt.Sprint(unit, " ", name)
	if b, ok := g.pics[key]; ok {
		return b
	}
	if len(g.free) == 0 {
		golfFail("no texture left")
	}
	b, l, d := g.free[0], g.l, g.d
	g.free = g.free[1:]
	ta, im, al := l.ptr(b+0x10), g.image(b), m.clear()
	data, n := dxt(m, al)
	for i, x := range []int{1, 5, 1, 1} { // repeat
		pu32(d, ta+0x14+4*i, x)
	}
	binary.LittleEndian.PutUint16(d[b+0xc:], uint16(unit))
	pu32(d, b+0x14, unit)
	pu32(d, im+0xc, m.w|m.h<<16)
	pu32(d, im+0x10, 1|n<<16)
	pu32(d, im+0x18, 1<<31|map[bool]int{true: g.dxt[1], false: g.dxt[0]}[al])
	g.block(l.word(im+0x24), data)
	g.pics[key] = b
	return b
}

type gTex struct {
	name string
	m    *rgba
}

func (g *golfDonor) textures(bs []gBind, tex map[int]gTex) {
	for _, b := range bs {
		if u := g.l.word(b.at + 0x14); tex[u].m != nil {
			pu32(g.d, b.slot, g.l.word(b.slot)-b.at+g.bind(u, tex[u].name, tex[u].m))
		}
	}
}
func (g *golfDonor) counts(vb, ib, nv, ni int) {
	l, d := g.l, g.d
	if p := l.ptr(vb + 0x10); l.word(p) == l.word(vb+8) {
		pu32(d, p, nv)
	}
	pu32(d, vb+8, nv)
	pu32(d, ib+8, ni)
	pu32(d, l.ptr(ib+0x10), ni)
}
func indexBytes(ix []int) (b []byte) {
	for _, i := range ix {
		b = binary.LittleEndian.AppendUint16(b, uint16(i))
	}
	return
}

func solid(r, g, b uint8) *rgba {
	return &rgba{16, 16, bytes.Repeat([]byte{r, g, b, 255}, 256)}
}

var golfFlat, golfFlat2 = storyLook.flat, storyLook.flat2

type gPiece struct {
	w      *m1Part
	a, b   []gTri // the same triangles in the lower and the upper layer (nil = one layer)
	island int
}
type gJob struct{ kind, a, b string }

// gLook: how fill draws the world of the first game.
type gLook struct {
	parts        []string
	most         int     // indices of one mesh
	soft         float64 // added to black, less and less towards white (Baobab's trunk is nearly black in the first game's stored colors)
	bright, lift float64
	flat, flat2  map[int]gTex
	rest         bool // triangles of an upper layer that lie on nothing are drawn too
}

var golfLook = gLook{[]string{"Opaque", "NoShadow", "Trans", "Inst", "Props"}, 19998, 0, 1, 0, golfFlat, golfFlat2, false}

func sq(x float64) float64 { return x * x }

// golfView widens an area until no triangle is cut at its border: the ground around the course ends where the first game's does.
func golfView(src *golfSource, a gArea, parts []string) gArea {
	for range 60 {
		was := a
		for _, part := range parts {
			w := src.parts[part]
			if w == nil {
				continue
			}
			for _, t := range w.tri {
				lo, hi := vmin(vmin(w.p[t[0]], w.p[t[1]]), w.p[t[2]]), vmax(vmax(w.p[t[0]], w.p[t[1]]), w.p[t[2]])
				if hi[0] > was[0] && lo[0] < was[1] && hi[2] > was[2] && lo[2] < was[3] {
					a = gArea{min(a[0], lo[0]-1), max(a[1], hi[0]+1), min(a[2], lo[2]-1), max(a[3], hi[2]+1)}
				}
			}
		}
		if a == was {
			break
		}
	}
	return a
}
