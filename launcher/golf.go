package main

// The conversion of the first game's minigolf holes (see golflevel.go). makeGolf writes nine levels + their .golf companion files
// (source/runtime/native_mad1golf.h) into the folder that the game gets as MAD2_MAD1GOLF.

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"regexp"
	"runtime"
	"slices"
	"sort"
	"strings"
	"sync"
	"unicode/utf16"

	"mad2launcher/iga"
)

const (
	golfVersion = 9     // raise it when the result changes: it is made again
	golfScale   = .0258 // meters per unit
	golfPit     = 2.15  // depth of the cup as in every level of this game
	golfBase    = "Content/Streams/win/golf_foosaBall.bld"
)

type gArea [4]float64           // x0 x1 z0 z1 in the first game
func (b gArea) has(p vec3) bool { return p[0] > b[0] && p[0] < b[1] && p[2] > b[2] && p[2] < b[3] }

// The holes in the order of the first game = holes 1 to 9 of a round: the scripts go from hole 1 to golf_3holes, from 2 to golf_baggagecheck and so on (tools/content/build_framerate.py,
// course()). Hole 1 of this game is Golf_minigame, which also has the menu for the players and stays; so ours takes the place of golf_lovelylumps, hole 10. The second area is reached by a teleporter and stands to the side.
var golfHoles = [9]struct {
	level, name string // file it takes the place of; name after what the developers called the place
	area        []gArea
}{
	{"golf_lovelylumps", "Zoo", []gArea{{3700, 6600, 21800, 24900}}},
	{"golf_3holes", "Beacon", []gArea{{-25500, -22900, 21700, 24300}}},
	{"golf_baggagecheck", "Molehill", []gArea{{3000, 5900, -3600, -400}, {34900, 38900, -3100, -1150}}},
	{"golf_cratercrossing", "Street", []gArea{{71100, 76300, -10000, -4850}}},
	{"golf_crossedpaths", "Hills", []gArea{{79500, 83700, 45800, 51400}}},
	{"golf_foosaBall", "Cargo Ship", []gArea{{37200, 38900, 47000, 50700}}},
	{"golf_ravenousRhinos", "Waterfall", []gArea{{-25800, -20500, -3500, 100}}},
	{"golf_junkyard", "Baobab", []gArea{{5000, 6800, 49800, 52200}, {-25000, -22900, 49700, 51800}}},
	{"golf_maze", "Tsingy", []gArea{{36400, 40100, 21100, 24400}}},
}

// teleporters: trigger, target
var golfPorts = [][2]string{{"zoo_teleporter_B", "zoo_tport_tgt_B"}, {"molehill_teleporter_A", "molehill_tport_tgt_A"}, {"molehill_teleporter_B", "molehill_tport_tgt_B"},
	{"molehill_teleporter_C", "molehill_tport_tgt_C"}, {"street_teleporter_00", "street_tport_tgt_00"}, {"street_teleporter_01", "street_tport_tgt_01"},
	{"baobab_teleporter", "baboab_tport_tgt"}, {"ship_teleport_tube", "ship_teleport_tube_target"}}

var golfLake = [6]float64{4901, 5363, -640, -438, 23352, 24057} // hole 1: the water around the tee is a teleporter too

type golfSource struct {
	sky   *rgba
	solid [][8]vec3 // boxes around the things below
	raw   []byte
	parts map[string]*m1Part
	objs  []m1Object
	tex   map[string]*rgba
}

func readGolfSource(stream string) (s *golfSource, err error) {
	defer golfCatch(&err)
	b, err := os.ReadFile(stream)
	if err != nil {
		return nil, err
	}
	s = &golfSource{raw: b, tex: m1Textures(b)}
	s.parts, s.objs = m1Read(b)
	s.props()
	for _, n := range []string{"Col", "Opaque", "NoShadow", "Trans"} {
		if s.parts[n] == nil {
			return nil, fmt.Errorf("golf.stream: %w (%s)", errMad1, n)
		}
	}
	return s, nil
}
func golfCatch(err *error) {
	switch e := recover().(type) {
	case nil:
	case golfErr:
		*err = e.error
	case runtime.Error: // an index outside the file: not the file this was made for
		*err = fmt.Errorf("minigolf: file not as expected (%v)", e)
	default:
		panic(e)
	}
}

type gTri [3]int

// golfFloor is the highest ground below y.
func golfFloor(v []vec3, t []gTri, x, z, y float64) (h float64, tri int) {
	tri = -1
	for i, q := range t {
		a, b, c := v[q[0]], v[q[1]], v[q[2]]
		d := (b[2]-c[2])*(a[0]-c[0]) + (c[0]-b[0])*(a[2]-c[2])
		if math.Abs(d) < 1e-9 {
			continue
		}
		u, w := ((b[2]-c[2])*(x-c[0])+(c[0]-b[0])*(z-c[2]))/d, ((c[2]-a[2])*(x-c[0])+(a[0]-c[0])*(z-c[2]))/d
		if g := u*a[1] + w*b[1] + (1-u-w)*c[1]; u >= -1e-6 && w >= -1e-6 && 1-u-w >= -1e-6 && g <= y && (tri < 0 || g > h) {
			h, tri = g, i
		}
	}
	return
}

type gMove func(vec3) vec3

func golfPlacing(from, to vec3) gMove {
	return func(p vec3) vec3 { return p.sub(from).scale(golfScale).add(to) }
}

// convertGolf makes hole h (0..8) from the donor level; lines = the companion file.
func convertGolf(src *golfSource, donor []byte, h int) (out []byte, lines []string, err error) {
	defer golfCatch(&err)
	hole, l, d := golfHoles[h], readLevel(donor), slices.Clone(donor)

	// tee and flag: two matrices 0x70 apart
	at, tee, cup, far := 0, vec3{}, vec3{}, -1.
	one := func(o int) bool { return gu32(donor, o) == 0x3f800000 }
	for s, o := l.sec[1], l.sec[1][0]+60; o+0x74 <= s[0]+s[1]; o += 4 {
		if !one(o) || !one(o+0x70) {
			continue
		}
		ok, a, b := true, gv3(donor, o-12), gv3(donor, o+0x70-12)
		for r := 16; r <= 48; r += 16 {
			ok = ok && gf32(donor, o-r) == 0 && gf32(donor, o+0x70-r) == 0
		}
		for _, p := range []vec3{a, b} {
			m := max(math.Abs(p[0]), math.Abs(p[1]), math.Abs(p[2]))
			ok = ok && m > 1 && m < 1000
		}
		if ok && a.sub(b).length() > far {
			at, tee, far = o-12, a, a.sub(b).length()
		}
	}
	if far < 0 {
		golfFail("no tee in the level")
	}

	// the course: ground of its areas, moved to the tee
	spot := func(table int) vec3 { return gv3(src.raw, table+24*h) }
	t0, c0, col := spot(0xe0bf74), spot(0xe0c944), src.parts["Col"]
	var v []vec3
	var tri []gTri
	var mat []byte
	var moves []gMove
	right := 0.
	view := make([]gArea, len(hole.area)) // with the land around, as far as it can be seen
	for k, b := range hole.area {
		view[k] = golfView(src, b, golfLook.parts[:3])
	}
	for k, b := range hole.area {
		var ts []gTri
		num, lo := map[int]int{}, vec3{1e9, 1e9, 1e9}
		var own []vec3
		var om []byte
		zsum, xmax := 0., -1e9
		var raw []gTri
		for _, t := range col.tri {
			if b.has(col.p[t[0]]) && b.has(col.p[t[1]]) && b.has(col.p[t[2]]) {
				raw = append(raw, gTri(t[:3]))
				om = append(om, map[bool]byte{true: 13, false: 1}[t[3] == 17]) // 17 = the first game's "out of bounds"
			}
		}
		for _, t := range raw {
			var q gTri
			for j, i := range t {
				n, ok := num[i]
				if !ok {
					n = len(own)
					num[i], own = n, append(own, col.p[i])
					lo, xmax, zsum = vmin(lo, col.p[i]), max(xmax, col.p[i][0]), zsum+col.p[i][2]
				}
				q[j] = n
			}
			ts = append(ts, q)
		}
		if len(ts) == 0 {
			golfFail("hole %d: no ground", h+1)
		}
		var mv gMove
		if k == 0 {
			from := t0
			if g, i := golfFloor(own, ts, t0[0], t0[2], t0[1]+60); i >= 0 {
				from[1] = g
			}
			mv, right = golfPlacing(from, tee), (max(xmax, view[0][1])-from[0])*golfScale+tee[0]
		} else {
			mv = golfPlacing(vec3{lo[0], lo[1], zsum / float64(len(own))}, vec3{right + 25 + max(0, lo[0]-view[k][0])*golfScale, tee[1], tee[2] - 40})
		}
		moves = append(moves, mv)
		n := len(v)
		for _, p := range own {
			v = append(v, mv(p))
		}
		for _, t := range ts {
			tri = append(tri, gTri{t[0] + n, t[1] + n, t[2] + n})
		}
		mat = append(mat, om...)
	}
	near := func(p vec3) vec3 {
		for k, b := range hole.area {
			if b.has(p) {
				return moves[k](p)
			}
		}
		return moves[0](p)
	}
	if e := golfLake; h == 0 {
		n := len(v)
		v = append(v, near(vec3{e[0], -446, e[4]}), near(vec3{e[1], -446, e[4]}), near(vec3{e[1], -446, e[5]}), near(vec3{e[0], -446, e[5]}))
		tri, mat = append(tri, gTri{n, n + 2, n + 1}, gTri{n, n + 3, n + 2}), append(mat, 1, 1)
	}
	for _, c := range src.solid {
		if in := slices.ContainsFunc(view, func(b gArea) bool { return b.has(c[0]) }); in && len(hole.area) == 1 {
			n := len(v)
			for _, p := range c {
				v = append(v, near(p))
			}
			for _, q := range [][4]int{{0, 1, 5, 4}, {1, 3, 7, 5}, {3, 2, 6, 7}, {2, 0, 4, 6}, {4, 5, 7, 6}} { // four sides and the top, seen from outside
				tri, mat = append(tri, gTri{n + q[0], n + q[2], n + q[1]}, gTri{n + q[0], n + q[3], n + q[2]}), append(mat, 1, 1)
			}
		}
	}
	cup = near(c0)
	edge := -1e9
	for a := range 8 {
		s, c := math.Sincos(float64(a) * math.Pi / 4)
		if g, i := golfFloor(v, tri, cup[0]+1.6*c, cup[2]+1.6*s, cup[1]+4); i >= 0 {
			edge = max(edge, g)
		}
	}
	// The bottom of the cup as deep as in this game, its rounded lip level: a ball that creeps over the lip counts as resting and then rolls in without a stroke.
	pit := func(p vec3) vec3 {
		if math.Hypot(p[0]-cup[0], p[2]-cup[2]) < 1.15 {
			if p[1] > edge-.5 {
				p[1] = edge
			} else {
				p[1] = max(p[1], edge-golfPit)
			}
		}
		return p
	}
	for i := range v {
		v[i] = pit(v[i])
	}
	cup[1] = edge - golfPit
	writeGolfGround(d, v, tri, mat, func(v []vec3, t [][3]int, _ int) ([]byte, vec3, float64) { return moppTree(v, t) })
	pv3(d, at+0x70, cup)

	// number and par, playing area (feet around the place of Hole_Info: outside = out of bounds)
	num := gu32(src.raw, bytes.Index(src.raw, fmt.Appendf(nil, "Par_Hole_%d\x00", h+1))-8)
	if num < 2 || num > 6 {
		golfFail("par %d", num)
	}
	var rods []int
	for _, q := range l.find("ActorInfo") {
		n := l.name(q)
		if strings.HasPrefix(n, "Hole_Info_") {
			pu32(d, q+0xe4, 101+h)
			c, pl, half := l.ptr(q+0x120), gv3(donor, q+0x50), vec3{}
			for i, t := range tri {
				for _, j := range t {
					if s := v[j].sub(pl); mat[i] == 1 {
						half = vmax(half, vec3{math.Abs(s[0]), 0, math.Abs(s[2])})
					}
				}
			}
			if l.class(c) != "CollisionInfo" {
				golfFail("Hole_Info without a box")
			}
			pv3(d, c+0x70, vec3{(half[0] + 8) * 2 / .3048, 160, (half[2] + 8) * 2 / .3048})
		}
		for _, p := range []string{"rod", "goal", "foosa", "frag"} { // the table football goes far down
			if strings.HasPrefix(n, p) {
				pf32(d, q+0x54, gf32(donor, q+0x54)-300)
			}
		}
		if strings.HasPrefix(n, "rod") {
			rods = append(rods, q)
		}
	}
	for _, q := range l.find("ValueInfo") {
		if l.name(q) == fmt.Sprintf("Par_Hole_%02d", h+1) {
			pu32(d, q+0x24, num)
		}
	}
	for _, w := range l.find("ActorWaypoint") {
		if w+0x50 != at && w+0x50 != at+0x70 {
			pf32(d, w+0x54, gf32(donor, w+0x54)-300)
		}
	}

	// teleporters
	f3 := func(f string, v ...vec3) string {
		var s []string
		for _, p := range v {
			for _, x := range p {
				s = append(s, fmt.Sprintf(f, float32(x)))
			}
		}
		return strings.Join(s, " ")
	}
	port := func(lo, hi vec3, target string) {
		for _, o := range src.objs {
			if o.name == target {
				a, b := near(lo), near(hi)
				lines = append(lines, "T "+f3("%.3f", vmin(a, b), vmax(a, b), near(o.at()), o.row(2)))
				return
			}
		}
	}
	if e := golfLake; h == 0 {
		port(vec3{e[0], e[2], e[4]}, vec3{e[1], e[3], e[5]}, "zoo_tport_tgt_A")
	}
	for _, p := range golfPorts {
		for _, o := range src.objs {
			if strings.HasPrefix(o.name, p[0]) && o.name != p[1] && slices.ContainsFunc(hole.area, func(b gArea) bool { return b.has(o.at()) }) {
				port(o.at().sub(vec3{38, 40, 38}), o.at().add(vec3{38, 40, 38}), p[1])
			}
		}
	}

	// what is seen
	evenLight(l, d)
	g := newGolfDonor(l, d)
	g.story = new([]byte) // the plants need more room than one section has
	if sky := src.parts["Sky"]; sky != nil && len(sky.tri) > 0 && len(g.slots["sky"]) > 0 {
		v, ix := storyDome(1250)
		g.mesh("sky", map[int]gTex{0: {"sky", src.dome(sky)}}, v, ix)
	}
	if h == 5 { // Cargo Ship: the top rail between two posts, right in front of the camera at the tee
		g.skip = func(p [3]vec3) bool {
			for _, q := range p {
				if z := q[2] - t0[2]; z < 50 || z > 80 || math.Abs(q[0]-t0[0]) > 66 || q[1]-t0[1] < 30 || q[1]-t0[1] > 56 {
					return false
				}
			}
			return true
		}
	}
	g.fill(src, view, golfLook, func(k int, p vec3) vec3 { return pit(moves[k](p)) })
	lines = append(lines, g.moving(src, h, rods, near, tee, f3)...)
	lines = append(lines, "F "+f3("%.3f", cup)) // the runtime rolls a ball at the wall of this wide cup to the middle, where the flag's script counts it
	return g.finish(), lines, nil
}

// writeGolfGround replaces the level's collision; tree gets the room there is for its code.
func writeGolfGround(d []byte, v []vec3, tri []gTri, mat []byte, tree func(v []vec3, t [][3]int, room int) ([]byte, vec3, float64)) {
	hk := findHavok(d)
	own := make([]vec3, len(v))
	var vb, tb []byte
	for i, p := range v {
		for k := range p {
			f := float32(p[k] - hk.move[k])
			own[i][k] = float64(f)
			vb = binary.LittleEndian.AppendUint32(vb, math.Float32bits(f))
		}
	}
	t3 := make([][3]int, len(tri))
	for i, t := range tri {
		t3[i] = t
		for _, x := range []int{t[0], t[1], t[2], 0x3def} { // the last one: how the edges are welded, the most common value of this game's levels
			tb = binary.LittleEndian.AppendUint16(tb, uint16(x))
		}
	}
	code, org, scale := tree(own, t3, gu32(d, hk.code+0x24))
	put := func(b []byte, at, count, n int) {
		if n > gu32(d, count) {
			golfFail("no room in the level's collision: %d of %d", n, gu32(d, count))
		}
		copy(d[at:], b)
		pu32(d, count, n)
	}
	put(vb, hk.verts, hk.shape+0x48, 3*len(v))
	put(tb, hk.tris, hk.shape+0x54, 4*len(tri))
	put(mat, hk.mats, hk.shape+0x60, len(mat))
	put(code, hk.tree, hk.code+0x24, len(code))
	pv3(d, hk.code+0x10, org)
	pf32(d, hk.code+0x1c, scale)
}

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

// ---- moving things ----

const clawStep = 5000 // meters between two stages of the claw in its mesh

type clawPose struct{ p, n []vec3 }

// clawPoses: seven stages of the claw from open to closed (claw_grab.anm of the first game), as points and normals of its model.
func clawPoses(raw []byte, m *m1Part) (out []clawPose) {
	var kit, anm []byte
	files, _ := m1Assets(raw)
	for _, a := range files {
		var err error
		switch strings.ToLower(a.name) {
		case "claw.dff":
			kit, err = kitModel(a.data)
		case "claw_grab.anm":
			anm, err = kitAnim(a.data)
		}
		if err != nil {
			golfFail("%s: %v", a.name, err)
		}
	}
	if kit == nil || anm == nil || gu32(kit, 0) != gu32(anm, 0) {
		golfFail("the claw is not as expected")
	}
	nj, np := gu32(kit, 0), gu32(kit, 8)
	at := 20 + 100*nj + 44*gu32(kit, 4)
	f12 := func(b []byte, o int) mad1Bone {
		return mad1Bone{mat3{[3]float64(gv3(b, o)), [3]float64(gv3(b, o+12)), [3]float64(gv3(b, o+24))}, gv3(b, o+36)}
	}
	then := func(a, b mad1Bone) mad1Bone { return mad1Bone{a.r.mul(b.r), a.p.mul(b.r).add(b.p)} }
	of := make([]int, len(m.p)) // the kit's point for each point: its joints and weights
	for i, p := range m.p {
		best := 1e18
		for k := range np {
			if d := gv3(kit, at+56*k).sub(p); d.length() < best {
				best, of[i] = d.length(), at+56*k
			}
		}
		if best > 1 {
			golfFail("the claw's points do not fit (%.2f)", best)
		}
	}
	const stages = 7
	for s := range stages {
		t := gf32(anm, 4) * float64(s) / (stages - 1)
		skin, now := make([]mad1Bone, nj), make([]mad1Bone, nj)
		o := 8 + 4*nj
		for j := range nj {
			n, i := gu32(anm, 8+4*j), 0
			for i+2 < n && gf32(anm, o+32*(i+1)) <= t {
				i++
			}
			a, b := o+32*i, o+32*min(i+1, n-1)
			u := 0.
			if ta, tb := gf32(anm, a), gf32(anm, b); tb > ta {
				u = min(max((t-ta)/(tb-ta), 0), 1)
			}
			var q [4]float64
			d, l := 0., 0.
			for c := range q {
				d += gf32(anm, a+4+4*c) * gf32(anm, b+4+4*c)
			}
			for c := range q {
				q[c] = gf32(anm, a+4+4*c)*(1-u) + math.Copysign(u, d)*gf32(anm, b+4+4*c)
				l += q[c] * q[c]
			}
			for c := range q {
				q[c] /= math.Sqrt(l)
			}
			now[j] = mad1Bone{quatMat(q), gv3(anm, a+20).scale(1 - u).add(gv3(anm, b+20).scale(u))}
			rec := 20 + 100*j
			if up := int(int32(gu32(kit, rec))); up >= 0 {
				now[j] = then(now[j], now[up])
			}
			skin[j] = then(f12(kit, rec+52), now[j])
			o += 32 * n
		}
		x := clawPose{make([]vec3, len(m.p)), make([]vec3, len(m.p))}
		for i, k := range of {
			for w := range 4 {
				if f := gf32(kit, k+40+4*w); f > 0 {
					b := skin[kit[k+36+w]]
					x.p[i] = x.p[i].add(m.p[i].mul(b.r).add(b.p).scale(f))
					x.n[i] = x.n[i].add(m.n[i].mul(b.r).scale(f))
				}
			}
		}
		out = append(out, x)
	}
	return
}

// moving puts the model of the hole's moving things into the mesh of the three bamboo rods (figures 0 to 2); returns lines of the companion file.
func (g *golfDonor) moving(src *golfSource, h int, rods []int, near gMove, tee vec3, f3 func(string, ...vec3) string) (lines []string) {
	p, ok := map[int]struct {
		model string
		objs  []string
	}{0: {"minigolf_gate.dff", []string{"zoo_gate_visible"}}, 3: {"lemur_golf_cart.dff", nil}, 4: {"smallpuff.dff", []string{"hills_bumper_00", "hills_bumper_01", "hills_bumper_02"}},
		5: {"claw.dff", []string{"ship_crane_claw"}}, 7: {"smallpuff.dff", []string{"hills_bumper_03"}}}[h]
	if !ok {
		return
	}
	if len(rods) < 3 {
		golfFail("figures missing in the level")
	}
	l, d := g.l, g.d
	object := func(n string) m1Object {
		for _, o := range src.objs {
			if o.name == n {
				return o
			}
		}
		golfFail("%s is missing", n)
		return m1Object{}
	}
	group := l.child(l.child(l.ptr(rods[0]+0x144), "TFBBodyInfo"), "igGroup")
	tech := l.items(l.child(group, "igNodeList"), "igTechniqueInstance")
	if len(tech) != 2 {
		golfFail("rod model not as expected")
	}
	m := m1Model(src.raw, p.model)
	poses := []clawPose{{m.p, m.n}}
	if h == 5 { // the claw closes and opens: the stages of claw_grab.anm lie beside each other in the mesh, the runtime moves the one it wants to the place
		poses = clawPoses(src.raw, m)
		lines = append(lines, fmt.Sprintf("Q %d %d", len(poses), clawStep))
	}
	pic := make([]*rgba, len(m.mat))
	span := make([]float64, len(m.mat))
	for i, n := range m.mat {
		for k, t := range src.tex {
			if strings.EqualFold(k, n) {
				pic[i] = t
			}
		}
		if pic[i] == nil {
			golfFail("texture %s is missing", n)
		}
		f := vec3{.72, .72, .72}
		if n == "POD_CAP_3" { // the first game colors the caps when they are hit
			f = vec3{.72, .3, .26}
		}
		c := &rgba{pic[i].w, pic[i].h, slices.Clone(pic[i].p)}
		for j := range c.p {
			if j%4 < 3 {
				c.p[j] = uint8(float64(c.p[j]) * f[j%4])
			}
		}
		pic[i] = c
	}
	for _, t := range m.tri {
		for c := range 2 {
			a, b, e := m.uv[t[0]][c], m.uv[t[1]][c], m.uv[t[2]][c]
			span[t[3]] = max(span[t[3]], max(a, b, e)-min(a, b, e))
		}
	}
	own := 0 // the one that repeats most gets a texture of its own, the others share one
	for i := range span {
		if span[i] > span[own] {
			own = i
		}
	}
	lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
	boxes := []int{l.ptr(group + 0xc)}
	for part, t := range tech {
		geo := l.geometries(t.at)[0]
		vb, ib := g.buffers(geo)
		boxes = append(boxes, l.ptr(t.at+0xc), l.ptr(geo+0xc))
		if l.word(vb+0x2c) != 56 {
			golfFail("rod vertices not as expected")
		}
		var ts [][4]int
		var uv [][3][2]float64
		var mats []int
		for _, q := range m.tri {
			if (q[3] == own) == (part == 0) {
				ts, uv = append(ts, q), append(uv, [3][2]float64{m.uv[q[0]], m.uv[q[1]], m.uv[q[2]]})
				if !slices.Contains(mats, q[3]) {
					mats = append(mats, q[3])
				}
			}
		}
		if len(ts) == 0 {
			g.hide(ib)
			continue
		}
		slices.Sort(mats)
		x := gTex{m.mat[mats[0]] + " dark", pic[mats[0]]}
		if len(mats) > 1 {
			x = gTex{"atlas " + p.model, atlas(mats, pic, ts, uv)}
		}
		tex := map[int]gTex{0: x}
		for u, t := range golfFlat {
			tex[u] = t
		}
		var vs bytes.Buffer
		num, ix := map[[14]float32]int{}, []int{}
		for i := range len(ts) * len(poses) {
			at, pose := vec3{float64(i / len(ts) * clawStep), 0, 0}, poses[i/len(ts)]
			i %= len(ts)
			q := ts[i]
			a := pose.p[q[0]]
			face := pose.p[q[1]].sub(a).cross(pose.p[q[2]].sub(a))
			for c, j := range q[:3] {
				n := pose.n[j]
				if n.length() < .1 {
					n = face
				}
				n = n.scale(1 / max(n.length(), 1e-9))
				t, b := frameOf(n)
				pt := pose.p[j].scale(golfScale).add(at)
				lo, hi = vmin(lo, pt), vmax(hi, pt)
				v := [14]float32{float32(uv[i][c][0]), float32(uv[i][c][1])}
				for k, w := range []vec3{pt, n, t, b} {
					f := f32s(w)
					copy(v[2+3*k:], f[:])
				}
				k, ok := num[v]
				if !ok {
					k = len(num)
					num[v] = k
					binary.Write(&vs, binary.LittleEndian, v)
				}
				ix = append(ix, k)
			}
		}
		g.textures(g.binds(t.at), tex)
		g.block(l.word(vb+0x14), vs.Bytes())
		g.block(l.word(ib+0x14), indexBytes(ix))
		g.counts(vb, ib, len(num), len(ix))
	}
	for _, b := range boxes {
		if b != 0 {
			pv3(d, b+8, lo.sub(vec3{.3, .3, .3}))
			pv3(d, b+0x14, hi.add(vec3{.3, .3, .3}))
		}
	}
	bumper := h == 4 || h == 7
	for k, a := range rods[:3] {
		at := tee.add(vec3{3*float64(k) + .0317, .0173 - 290, .0419})
		if bumper && k < len(p.objs) {
			at = near(object(p.objs[k]).at())
		}
		pv3(d, a+0x50, at)
		s := f3("%.9g", at)
		if k < max(len(p.objs), 1) || h == 3 {
			lines = append(lines, fmt.Sprintf("O %d %s", k, s))
		}
		if bumper && k < len(p.objs) {
			lines = append(lines, fmt.Sprintf("B %d %s", k, s))
		}
	}
	switch h {
	case 0:
		o := object(p.objs[0])
		x, z := o.row(0), o.row(2)
		var half vec3
		for i := range half {
			half[i] = math.Abs(x[i])*.22 + math.Abs(z[i])*2.4
		}
		half[1] += 1.55
		lines = append(lines, "G 0 "+f3("%.9g", near(o.at()), z.scale(5.2), half))
	case 3:
		for _, o := range src.objs {
			if strings.HasPrefix(o.name, "street_intersection") {
				lines = append(lines, "V "+f3("%.9g", near(o.at()), o.row(2))+" 39.6")
			}
		}
	case 5:
		lines = append(lines, "C "+f3("%.9g", near(object("ship_crane_trigger").at()), near(vec3{37995, 60, 48348}), vec3{0, 0, -1}))
	}
	return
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

// ---- files ----

func golfDir() string { return filepath.Join(stateDir(), "first-game-golf") }

// golfNames writes the names of holes 1 to 9 into a text file of the donor: UTF-16, one string after the other. The game counts them, so what
// follows moves up and the bytes that are left over stand at the end of the block (nothing behind it may move).
func golfNames(pak []byte) []byte {
	const one, first = 8, 23 // numbers of the names of hole 1 and hole 2, the same in every language
	at := gu32(pak, 0x20)
	at += gu32(pak, at+0x1c)
	size := gu32(pak, at+0x18) & 0x7fffffff
	at += 0x20
	units := make([]uint16, size/2)
	for i := range units {
		units[i] = uint16(gu16(pak, at+2*i))
	}
	text := strings.Split(string(utf16.Decode(units)), "\x00")
	if len(text) < first+len(golfHoles)+2 {
		return pak
	}
	for h, x := range golfHoles {
		if h == 0 {
			text[one] = x.name
		} else {
			text[first+h-1] = x.name
		}
	}
	units = utf16.Encode([]rune(strings.Join(text, "\x00")))
	if 2*len(units) > size {
		return pak
	}
	out := slices.Clone(pak)
	clear(out[at : at+size])
	for i, c := range units {
		binary.LittleEndian.PutUint16(out[at+2*i:], c)
	}
	return out
}

var golfPak = regexp.MustCompile(`(?i)\.pak$`)

// makeGolf converts the nine holes; donor = golf_foosaBall.bld as the game gets it (with the patches).
func makeGolf(stream, donor, dir string, say func(string)) error {
	src, err := readGolfSource(stream)
	if err != nil {
		return err
	}
	arc, err := iga.Open(donor)
	if err != nil {
		return err
	}
	texts := map[string][]byte{}
	var level []byte
	var levelName string
	for i, e := range arc.Entries {
		var b bytes.Buffer
		if isLevel := strings.EqualFold(filepath.Base(e.Name), "level.bld"); isLevel || golfPak.MatchString(e.Name) {
			if err := arc.ExtractFile(i, &b); err != nil {
				arc.Close()
				return err
			}
			if isLevel {
				level, levelName = b.Bytes(), e.Name
			} else if b.Len() > 0x28 {
				texts[e.Name] = golfNames(b.Bytes())
			}
		}
	}
	arc.Close()
	if level == nil {
		return fmt.Errorf("%s: no level in it", donor)
	}
	tmp := dir + ".new"
	os.RemoveAll(tmp)
	if err := os.MkdirAll(tmp, 0o755); err != nil {
		return err
	}
	defer os.RemoveAll(tmp)
	var wg sync.WaitGroup
	errs := make([]error, len(golfHoles))
	room := make(chan bool, max(1, min(4, runtime.NumCPU()/2)))
	for h := range golfHoles {
		wg.Add(1)
		go func() {
			defer wg.Done()
			room <- true
			defer func() { <-room }()
			say(fmt.Sprintf("Minigolf of the first game: hole %d ...", h+1))
			b, lines, err := convertGolf(src, level, h)
			if err == nil {
				files := map[string][]byte{levelName: b}
				for n, t := range texts {
					files[n] = t
				}
				err = iga.RepackFromArchive(donor, filepath.Join(tmp, golfHoles[h].level+".bld"), files)
			}
			if err == nil {
				err = os.WriteFile(filepath.Join(tmp, golfHoles[h].level+".golf"), []byte(strings.Join(lines, "\n")+"\n"), 0o644)
			}
			if err != nil {
				errs[h] = fmt.Errorf("hole %d: %w", h+1, err)
			}
		}()
	}
	wg.Wait()
	for _, e := range errs {
		if e != nil {
			return e
		}
	}
	if err := os.RemoveAll(dir); err != nil {
		return err
	}
	return os.Rename(tmp, dir)
}

const golfStamp = "made-from.txt"

// miniOn: the minigame menu of the title gets the golf holes and the shuffleboard of the first game as entries of their own (tools/content/build_title.py).
func (c Config) miniOn() bool { return c.FirstGame != "" && c.Variant == 1 && !c.demo }

// prepareGolf makes the holes when they are wanted and missing or made from other files, and removes them when they are switched off.
func prepareGolf(root string, c Config, say func(string)) error {
	dir := golfDir()
	if c.demo || c.Variant != 1 {
		return nil
	}
	if !c.miniOn() {
		return os.RemoveAll(dir)
	}
	stream, donor := mad1File(mad1Levels(c.FirstGame), "golf.stream"), filepath.Join(overrideDir(root, c), filepath.FromSlash(golfBase))
	if !exists(donor) {
		donor = filepath.Join(findGameDir(root, c), filepath.FromSlash(golfBase))
	}
	want, ok, err := madeFrom(dir, fmt.Sprintln("version", golfVersion), stream, donor)
	if ok || err != nil {
		return err
	}
	if err := makeGolf(stream, donor, dir, say); err != nil {
		return err
	}
	return os.WriteFile(filepath.Join(dir, golfStamp), []byte(want), 0o644)
}

// madeFrom tells whether the folder dir was made from these files; if not, its stamp is gone and has to be written again when dir is done.
func madeFrom(dir, version string, files ...string) (stamp string, ok bool, err error) {
	stamp = version
	for _, f := range files {
		st, err := iga.Stat(f)
		if err != nil {
			os.Remove(filepath.Join(dir, golfStamp))
			return "", false, err
		}
		stamp += fmt.Sprintln(f, st.Size(), st.ModTime().UnixNano())
	}
	if b, _ := os.ReadFile(filepath.Join(dir, golfStamp)); string(b) == stamp {
		return stamp, true, nil
	}
	os.Remove(filepath.Join(dir, golfStamp))
	return stamp, false, nil
}

// dome is the picture of the sky, the same for all holes.
func (s *golfSource) dome(w *m1Part) *rgba {
	if s.sky == nil {
		s.sky = storySky(w, s.tex)
	}
	return s.sky
}

// props are the models that stand around: a part of the world of their own, and boxes to bounce off.
func (s *golfSource) props() {
	low := map[string]string{}
	for _, n := range slices.Sorted(mapKeys(s.tex)) {
		low[strings.ToLower(n)] = n
	}
	w := &m1Part{}
	for _, a := range m1Placed(s.raw) {
		if a.model != "lemur_bus.dff" && a.model != "const_horse1.dff" && a.model != "toad.dff" {
			continue
		}
		m, base, mat := m1Model(s.raw, a.model), len(w.p), len(w.mat)
		r := mat3{{a.m[0], a.m[1], a.m[2]}, {a.m[4], a.m[5], a.m[6]}, {a.m[8], a.m[9], a.m[10]}}
		lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
		for i, p := range m.p {
			c := m.c[i]
			lo, hi = vmin(lo, p), vmax(hi, p)
			w.p, w.uv, w.c = append(w.p, p.mul(r).add(a.at())), append(w.uv, m.uv[i]), append(w.c, [4]uint8{c[0] / 2, c[1] / 2, c[2] / 2, c[3]})
		}
		for _, n := range m.mat {
			if k, ok := low[strings.ToLower(n)]; ok {
				n = k
			}
			w.mat = append(w.mat, n)
		}
		for _, t := range m.tri {
			w.tri = append(w.tri, [4]int{t[0] + base, t[1] + base, t[2] + base, t[3] + mat})
		}
		if a.model != "toad.dff" {
			var c [8]vec3
			for i := range c {
				p := lo
				for k, bit := range []int{1, 4, 2} { // x, y (up), z
					if i&bit != 0 {
						p[k] = hi[k]
					}
				}
				c[i] = p.mul(r).add(a.at())
			}
			s.solid = append(s.solid, c)
		}
	}
	s.parts["Props"] = w
}
