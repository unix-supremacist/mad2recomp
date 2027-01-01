// The conversion of the first game's minigolf holes (see golflevel.go). makeGolf writes nine levels + their .golf companion files
// (source/runtime/native_mad1golf.h) into the folder that the game gets as MAD2_MAD1GOLF.

package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"os"
	"runtime"
	"slices"
	"strings"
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
