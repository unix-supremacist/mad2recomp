package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"slices"
	"strings"
)

// Shuffleboard of the first game: its level comes in like a story level (storylevel.go); this file adds the pucks and what else moves.
// All moving things lie in one mesh, far apart from each other ("kit"). Actors of Waterhole that have no script and are only used by its cutscenes
// all get this mesh; the runtime (native_mad1shuffle.h) shows a thing by placing such an actor so that the wanted part lands where it belongs.
// Lines of the companion file:
//
//	K  figure  place                where a figure lies when the level is loaded (found by this)
//	M  part  offset                 where a part lies in the mesh
//	B  board  origin                the middle of the line the pucks start from; the lane leads along +z
//	Z  board  points  x0 x1 z0 z1   a field of a board, meters from its origin (0 = foul zone, 9 = the hanger, which counts 4)
//	S  board  z  9 heights          the lane at distance z from the origin, 4 m left to 4 m right of its middle, above the origin

// the parts, in the order of the enum in native_mad1shuffle.h
var shufflePart = []struct {
	model string
	flat  bool // stands at a place of the world: middle of its width and its near end become the origin
}{{"puck_tube_blue.dff", false}, {"puck_tube_red.dff", false}, {"puck_turtle_blue.dff", false}, {"puck_turtle_red.dff", false}, {"puck_ice_blue.dff", false},
	{"puck_ice_red.dff", false}, {"Pointear.dff", true}, {"claw.dff", false}, {"bear_tube.dff", false}, {"tiki_head.dff", false}, {"eel.dff", false}}

const shuffleRing = 3000. // meters

func shuffleOffset(i int) vec3 {
	s, c := math.Sincos(2 * math.Pi * float64(i) / float64(len(shufflePart)))
	return vec3{math.Round(shuffleRing * c), 0, math.Round(shuffleRing * s)}
}

// shuffleActors: scenes that never play in this level, all without a script.
var shuffleActors = strings.Split("Cutscene_Croc_Run|Cutscene_Croc_Run(1)|Jumping Crocs_cutscene|Post_Game_Maurice|Mort's_Maurice|Cutscene_Maurice|Motorboat Maurice|"+
	"Skipper_dummy|Skipper_Dummy2|The_Photo_End_Penguin_Private|The_Photo_End_Penguin_skipper|Granny_Purse|Private_Prop|Platform", "|")

// shuffleRiders: doubles of the four friends, figures 14 to 17.
var shuffleRiders = []string{"Cutscene_Alex_Dummy", "Cutscene_Marty_Dummy", "Cutscene_Gloria_Dummy", "Cutscene_Melman_Dummy"}

// storyFriends: this game's doubles for the first game's cutscene scenes (mp_fig_who in source/runtime/native_mad1play.h: two per animal, figures 0 to 7).
// The second four are scriptless Waterhole cutscene actors given the model of the first double of their kind (their own models have other skeletons:
// Lion 58 bones, MotoMoto 69, Giraffe 43, so the standing rigs cannot pose them).
var storyFriends = []struct {
	actor, model, who string
}{
	{"Cutscene_Alex_Dummy", "Cutscene_Alex_Dummy", "Alex"}, {"Cutscene_Marty_Dummy", "Cutscene_Marty_Dummy", "Marty"},
	{"Cutscene_Gloria_Dummy", "Cutscene_Gloria_Dummy", "Gloria"}, {"Cutscene_Melman_Dummy", "Cutscene_Melman_Dummy", "Melman"},
	{"Cutscene_lion", "Cutscene_Alex_Dummy", "Alex"}, {"Cutscene_Croc_Dummy", "Cutscene_Marty_Dummy", "Marty"},
	{"Cutscene_Moto_Dummy", "Cutscene_Gloria_Dummy", "Gloria"}, {"Cutscene_Giraffe_Dummy", "Cutscene_Melman_Dummy", "Melman"},
}

// the boards: x of the lane's middle, z of the starting line, material of the lane is 1; names of the fields start with the letter
var shuffleBoards = []struct {
	name, letter string
	x, z         float64
}{{"Pool", "", 51, -1592}, {"Tiki", "T", 60037, -1592}, {"Ice", "I", 120052, -1592}}

// figureLine: actor a stays awake at a place of its own below everything, seen from everywhere, for the runtime to put anywhere: figure k. host = an actor that behaves like that.
func figureLine(l *gLevel, d []byte, host, a, k int) string {
	copy(d[a+0x114:a+0x120], d[host+0x114:host+0x120])
	pu32(d, a+0x124, 0xff808080)
	pu32(d, a+0x128, int(math.Float32bits(20000))) // seen up to this distance; 0 and 1.0, as these actors have it, = never
	pu32(d, a+0x12c, 0)
	copy(d[a+0x130:a+0x138], d[host+0x130:host+0x138])
	from, to := l.ptr(host+0x148), l.ptr(a+0x148)
	copy(d[to+8:to+l.osize(to)], d[from+8:from+l.osize(from)])
	at := vec3{3*float64(k) + .0317, .0173 - 290, .0419}
	pv3(d, a+0x50, at)
	return fmt.Sprintf("K %d %.9g %.9g %.9g", k, at[0], at[1], at[2])
}

func (g *golfDonor) shuffleKit(raw []byte, tex map[string]*rgba, act map[string]int) (lines []string) {
	l, d := g.l, g.d
	host := act["Coin_Simple_S_0"] // its model shows the kit; Platform's is never drawn
	if host == 0 {
		golfFail("the coins are missing")
	}
	model := l.ptr(host + 0x144)
	tech := l.child(l.child(model, "TFBBodyInfo"), "igTechniqueInstance")
	geo := l.geometries(tech)[0]
	vb, ib := g.buffers(geo)
	if l.word(vb+0x2c) != 56 {
		golfFail("the coins are not as expected")
	}
	// all models as one, every material once
	low := map[string]*rgba{}
	for n, t := range tex {
		low[strings.ToLower(strings.TrimSpace(n))] = t
	}
	var ts [][4]int
	var uv [][3][2]float64
	var ps, ns []vec3
	var pic []*rgba
	var names []string
	for i, p := range shufflePart {
		m, base := m1Model(raw, p.model), len(ps)
		org := vec3{}
		if p.flat {
			lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
			for _, q := range m.p {
				lo, hi = vmin(lo, q), vmax(hi, q)
			}
			org = vec3{(lo[0] + hi[0]) / 2, lo[1], lo[2]}
		}
		if strings.HasPrefix(p.model, "puck_ice") {
			shuffleIcePuck(m, strings.Contains(p.model, "red"), low)
		}
		o := shuffleOffset(i)
		for j, q := range m.p {
			ps, ns = append(ps, q.sub(org).scale(golfScale).add(o)), append(ns, m.n[j])
		}
		num := make([]int, len(m.mat))
		for j, n := range m.mat {
			n = strings.ToLower(strings.TrimSpace(n))
			if num[j] = slices.Index(names, n); num[j] < 0 {
				t := low[n]
				if t == nil {
					golfFail("%s: texture %s is missing", p.model, n)
				}
				num[j], names, pic = len(pic), append(names, n), append(pic, t)
			}
		}
		for _, t := range m.tri {
			ts = append(ts, [4]int{t[0] + base, t[1] + base, t[2] + base, num[t[3]]})
			uv = append(uv, [3][2]float64{m.uv[t[0]], m.uv[t[1]], m.uv[t[2]]})
		}
		lines = append(lines, fmt.Sprintf("M %d %g %g %g", i, o[0], o[1], o[2]))
	}
	mats := make([]int, len(pic))
	for i := range mats {
		mats[i] = i
	}
	pack := map[int]gTex{0: {"shuffle kit", atlas(mats, pic, ts, uv)}}
	for u, t := range golfFlat {
		pack[u] = t
	}
	var vs bytes.Buffer
	num, ix := map[[14]float32]int{}, []int{}
	lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
	for i, q := range ts {
		face := ps[q[1]].sub(ps[q[0]]).cross(ps[q[2]].sub(ps[q[0]]))
		for c, j := range q[:3] {
			n := ns[j]
			if n.length() < .1 {
				n = face
			}
			n = n.scale(1 / max(n.length(), 1e-9))
			t, b := frameOf(n)
			lo, hi = vmin(lo, ps[j]), vmax(hi, ps[j])
			v := [14]float32{float32(uv[i][c][0]), float32(uv[i][c][1])}
			for k, w := range []vec3{ps[j], n, t, b} {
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
	if len(num) > 65535 {
		golfFail("%d corners in the kit", len(num))
	}
	g.textures(g.binds(tech), pack)
	g.block(l.word(vb+0x14), vs.Bytes())
	g.block(l.word(ib+0x14), indexBytes(ix))
	g.counts(vb, ib, len(num), len(ix))
	for _, b := range []int{l.ptr(tech + 0xc), l.ptr(geo + 0xc)} {
		if b != 0 {
			pv3(d, b+8, lo)
			pv3(d, b+0x14, hi)
		}
	}
	k := 0
	for i, n := range append(slices.Clone(shuffleActors), shuffleRiders...) {
		a := act[n]
		if a == 0 {
			continue
		}
		if i < len(shuffleActors) {
			pu32(d, a+0x144, l.word(host+0x144))
		} else {
			k = 14 + i - len(shuffleActors)
		}
		lines = append(lines, figureLine(l, d, host, a, k))
		k++
	}
	return
}

// shuffleLines describes the boards; place = from the first game's units to meters of the level.
func shuffleLines(acts []m1Actor, col *m1Part, place func(vec3) vec3) (lines []string) {
	for b, w := range shuffleBoards {
		org := place(vec3{w.x, 0, w.z})
		lines = append(lines, fmt.Sprintf("B %d %.4f %.4f %.4f", b, org[0], org[1], org[2]))
		for _, f := range []struct {
			name   string
			points int
		}{{"Zone_Foul", 0}, {"Zone_One", 1}, {"Zone_Two", 2}, {"Zone_THREE", 3}, {"Zone_FOURa", 4}, {"Zone_FOURb", 4}, {"Zone_FIVE", 5}, {"Zone_HANGER", 9}} {
			for _, a := range acts {
				if a.name != w.letter+f.name {
					continue
				}
				if len(a.set) < 0xa8 {
					golfFail("%s has no size", a.name)
				}
				s := [2]float64{gf32(a.set, 0xa0), gf32(a.set, 0xa4)}
				c := place(a.at()).sub(org)
				x, z := s[0]*6*golfScale, s[1]*6*golfScale // feet, 12 units each; half
				lines = append(lines, fmt.Sprintf("Z %d %d %.3f %.3f %.3f %.3f", b, f.points, c[0]-x, c[0]+x, c[2]-z, c[2]+z))
			}
		}
		for z := -400.; z <= 3760; z += 80 { // the lane may bend (ice)
			s := fmt.Sprintf("S %d %.3f", b, z*golfScale)
			for x := -4.; x <= 4; x++ {
				y, ok := shuffleFloor(col, vec3{w.x + x/golfScale + .3, 0, w.z + z + 1.7})
				if !ok {
					y = 0
				}
				s += fmt.Sprintf(" %.3f", y*golfScale)
			}
			lines = append(lines, s)
		}
	}
	return
}

func shuffleFloor(col *m1Part, p vec3) (y float64, ok bool) {
	y = -40
	for _, t := range col.tri {
		a, b, c := col.p[t[0]], col.p[t[1]], col.p[t[2]]
		d := (b[2]-c[2])*(a[0]-c[0]) + (c[0]-b[0])*(a[2]-c[2])
		if math.Abs(d) < 1e-6 {
			continue
		}
		u := ((b[2]-c[2])*(p[0]-c[0]) + (c[0]-b[0])*(p[2]-c[2])) / d
		v := ((c[2]-a[2])*(p[0]-c[0]) + (a[0]-c[0])*(p[2]-c[2])) / d
		if u < -1e-6 || v < -1e-6 || u+v > 1+1e-6 {
			continue
		}
		if h := u*a[1] + v*b[1] + (1-u-v)*c[1]; h > y && h < 40 {
			y, ok = h, true
		}
	}
	return
}

// shuffleClips: the riders' animations of the first game, on this game's skeletons.
func shuffleClips() (r []mad1Clip) {
	for _, w := range []struct{ who, model, rest, front, move, win string }{
		{"Alex", "alex_no_claws", "alex_idle", "SB_alex_collison_front", "SB_alex_move_", "alex_pose_zoo"},
		{"Marty", "marty", "", "SB_marty_collision_front", "SB_marty_move_", "marty_celebrate_dance"},
		{"Gloria", "gloria", "", "SB_gloria_collision_front", "SB_gloria_move_", "gloria_CS_victory_dance"},
		{"Melman", "melman", "melman_idle", "SB_melman_collision_front", "SB_melman_move_", "melman_Celebrate"},
	} {
		sb := "SB_" + strings.ToLower(w.who) + "_"
		for _, a := range [][2]string{{"ready", sb + "ready_state"}, {"right", w.move + "Rt"}, {"left", w.move + "Lt"}, {"fire", sb + "fire"}, {"ride", sb + "ride"}, {"stop", sb + "stop"},
			{"settle", sb + "settle"}, {"roll", sb + "roll"}, {"drop", sb + "drop"}, {"front", w.front}, {"win", w.win}, {"back", sb + "backped"}} {
			if w.who == "Alex" && a[0] == "stop" { // he has none
				a[1] = "SB_alex_recover"
			}
			r = append(r, mad1Clip{w.who, a[0], "shuffle", w.model, a[1], w.rest, []mad1Fix{{0, 0, 0}}})
		}
	}
	return
}

// shuffleRiders4: the four players of the first game who have no figure in this one. They keep their own models and animations, drawn by the runtime (native_mad1riders.h).
var shuffleRiders4 = []struct {
	who, model string
	clips      [9]string // in the order of shuffleMoves
}{
	{"Big Louie", "hambone", [9]string{"SB_hambone_ready_state", "SB_hambone_move_Rt", "SB_hambone_move_Lt", "SB_hambone_fire", "SB_hambone_ride", "SB_hambone_collison_front", "SB_hambone_settle", "SB_hambone_drop", "SB_hambone_celebrate"}},
	{"Crocky", "crockie", [9]string{"SB_crockie_ready_state", "SB_crockie_move_Rt", "SB_crockie_move_Lt", "SB_crockie_fire", "SB_crockie_ride", "SB_crockie_collision_front", "SB_crockie_settle", "SB_crockie_drop", "SB_crockie_celebrate"}},
	{"Wilbur", "hog", [9]string{"SB_hog_ready_state", "SB_hog_Rt", "SB_hog_Lt", "SB_hog_fire", "SB_hog_ride", "SB_hog_collison_front", "SB_hog_settle", "SB_hog_drop", "hog_celebrate"}},
	{"King Foosa", "BossFossa", [9]string{"SB_BossFossa_ready_state", "SB_BossFossa_move_Rt", "SB_BossFossa_move_Lt", "SB_BossFossa_fire", "SB_BossFossa_ride", "SB_BossFossa_collision_front", "SB_BossFossa_settle", "SB_BossFossa_drop", "BossFossa_celebrate"}},
}
var shuffleMoves = [9]string{"ready", "right", "left", "fire", "ride", "front", "settle", "drop", "win"}

// shuffleRiderKit: those four as a kit (m1kit.go): models named after the player, animations "player:move", and the pictures the models use.
func shuffleRiderKit(raw []byte) (kit []byte, err error) {
	defer golfCatch(&err)
	w := &kitWriter{}
	w.WriteString("M1KT")
	_ = binary.Write(w, binary.LittleEndian, uint32(kitVersion))
	as, _ := m1Assets(raw)
	get := func(kind, name string) []byte {
		for _, x := range as {
			if x.kind == kind && strings.EqualFold(strings.TrimSuffix(strings.TrimSuffix(x.name, ".dff"), ".anm"), name) {
				return x.data
			}
		}
		golfFail("%s is missing", name)
		return nil
	}
	tex, done := m1Textures(raw), map[string]bool{}
	for _, r := range shuffleRiders4 {
		b, e := kitModel(get("rwID_CLUMP", r.model))
		if e != nil {
			golfFail("%s: %v", r.model, e)
		}
		w.part("MDL ", r.who, b)
		joints := gu32(b, 16) >> 8
		if joints == 0 { // all of them
			joints = gu32(b, 0)
		}
		for i := range gu32(b, 4) { // the materials: name [32], color, first, count
			name := cString(b[20+100*gu32(b, 0)+44*i:][:32])
			var m *rgba
			for k, x := range tex {
				if strings.EqualFold(k, name) {
					m = x
				}
			}
			if m == nil || done[strings.ToLower(name)] {
				continue
			}
			done[strings.ToLower(name)] = true
			w.part("TEX ", name, kitPicture(m))
		}
		for i, c := range r.clips {
			b, e := kitAnim(get("rwID_HANIMANIMATION", c))
			if e != nil {
				golfFail("%s: %v", c, e)
			}
			if n := gu32(b, 0); n != joints {
				golfFail("%s moves %d joints, %s has %d", c, n, r.model, joints)
			}
			w.part("ANM ", r.who+":"+shuffleMoves[i], b)
		}
	}
	return w.Bytes(), nil
}

// plusSign draws the + the big letters of the first game do not have: hollow and as thick as they are.
func plusSign(h int) *rgba {
	const w, arm, half, line = 22, 9.5, 3.6, 1.8
	m := &rgba{w: w, h: h, p: make([]uint8, 4*w*h)}
	in := func(x, y, d float64) bool {
		x, y = math.Abs(x-w/2), math.Abs(y-29)
		return max(x, y) < arm-d && min(x, y) < half-d
	}
	for y := range h {
		for x := range w {
			n := 0
			for i := range 16 {
				px, py := float64(x)+(float64(i%4)+.5)/4, float64(y)+(float64(i/4)+.5)/4
				if in(px, py, 0) && !in(px, py, line) {
					n++
				}
			}
			copy(m.p[4*(y*w+x):], []uint8{255, 255, 255, uint8(8 * n)}) // 128 = solid
		}
	}
	return m
}

// shuffleHUD packs the pictures and the big letters of the first game into one picture for the score display:
// 'SBHU' u32 width, height, entries; entry: char name[24], u16 x, y, w, h; then blue green red alpha per pixel. A letter's name is the letter itself.
func shuffleHUD(tex map[string]*rgba) (out []byte, err error) {
	defer golfCatch(&err)
	const W = 512
	at, high, row := 0, 0, 0
	var ent, pix bytes.Buffer
	img := map[[2]int][4]uint8{}
	n := 0
	put := func(name string, m *rgba, x0, y0, w, h int) {
		if at+w > W {
			at, row, high = 0, row+high+2, 0
		}
		var b [24]byte
		copy(b[:23], name)
		ent.Write(b[:])
		_ = binary.Write(&ent, binary.LittleEndian, []uint16{uint16(at), uint16(row), uint16(w), uint16(h)})
		for y := range h {
			for x := range w {
				o := 4 * ((y0+y)*m.w + x0 + x)
				p := m.p[o : o+4]
				f := func(v uint8) uint8 { return uint8(min(255, int(v))) }
				img[[2]int{at + x, row + y}] = [4]uint8{f(p[2]), f(p[1]), f(p[0]), uint8(min(255, 2*int(p[3])))}
			}
		}
		at, high, n = at+w+2, max(high, h), n+1
	}
	get := func(name string) *rgba {
		m := tex[name]
		if m == nil {
			golfFail("picture %s is missing", name)
		}
		return m
	}
	for _, x := range [][2]string{{"puck0b", "BLUE_PUCK"}, {"puck0r", "RED_PUCK"}, {"puck1b", "turtlesblue"}, {"puck1r", "turtlesred"}, {"puck2b", "trilobite_blue_sb"}, {"puck2r", "trilobite_red_sb"},
		{"marker", "SLIDERMARKER"}, {"check", "check"}, {"bamboo", "SHUFF_STM_FNL1"}, {"top", "menu_top"}, {"mid", "menu_mid"}, {"bottom", "MENU_BOTTOM"}} {
		m := get(x[1])
		put(x[0], m, 0, 0, m.w, m.h)
	}
	for i, x := range []string{"btnA", "btnX", "btnY", "btnB"} {
		put(x, get("tsa16"), 3+32*i, 229, 26, 26)
	}
	// the letters stand in rows of 51.2 pixels, each as wide as it is
	m := get("fbigtxt")
	for r, line := range map[int]string{0: ",-", 1: "./0123456789:;<", 2: "=>?@ABCDEFG", 3: "HIJKLMNOPQ", 4: "RSTUVWXYZ", 5: "", 6: "klmnopqrstuv", 7: "wxyz"} {
		y0, y1 := r*m.h/10, (r+1)*m.h/10
		var runs [][2]int
		open := false
		for x := range m.w + 1 {
			ink := false
			for y := y0; y < y1 && x < m.w; y++ {
				ink = ink || m.p[4*(y*m.w+x)+3] > 12
			}
			if ink && !open {
				runs = append(runs, [2]int{x, x})
			}
			if ink {
				runs[len(runs)-1][1] = x + 1
			}
			open = ink
		}
		if r == 5 { // ] ^ ` stand before the small letters
			line = "abcdefghij"
		}
		if r == 0 && len(runs) > 0 { // ! at the start, a comma and - at the end, between them marks of more than one piece; no +
			put("!", m, runs[0][0], y0, runs[0][1]-runs[0][0], y1-y0)
			p := plusSign(y1 - y0)
			put("+", p, 0, 0, p.w, p.h)
		}
		if r == 0 || r == 5 {
			if len(runs) < len(line) {
				golfFail("letters not as expected")
			}
			runs = runs[len(runs)-len(line):]
		}
		if len(runs) < len(line) {
			golfFail("row %d of the letters: %d instead of %d", r, len(runs), len(line))
		}
		for i, c := range line {
			put(string(c), m, runs[i][0], y0, runs[i][1]-runs[i][0], y1-y0)
		}
	}
	H := 1
	for H < row+high {
		H *= 2
	}
	pix.Grow(4 * W * H)
	for y := range H {
		for x := range W {
			c := img[[2]int{x, y}]
			pix.Write(c[:])
		}
	}
	out = append(out, "SBHU"...)
	for _, v := range []int{W, H, n} {
		out = binary.LittleEndian.AppendUint32(out, uint32(v))
	}
	return slices.Concat(out, ent.Bytes(), pix.Bytes()), nil
}

// shuffleIcePuck: in the first game a block of clear ice with a red or blue trilobite in it. Nothing is clear here, so the trilobite of the score display lies on top and the sides are tinted.
func shuffleIcePuck(m *m1Part, red bool, low map[string]*rgba) {
	side, name, from := "sb_ice_blue", "trilobite_blue_sb", [3]float64{90, 170, 235}
	if red {
		side, name, from = "sb_ice_red", "trilobite_red_sb", [3]float64{235, 105, 100}
	}
	flat, src := &rgba{w: 8, h: 8, p: make([]uint8, 256)}, low[name]
	if src == nil {
		golfFail("texture %s is missing", name)
	}
	for i := range 64 {
		copy(flat.p[4*i:], []uint8{uint8(from[0]), uint8(from[1]), uint8(from[2]), 255})
	}
	top := &rgba{w: src.w, h: src.h, p: slices.Clone(src.p)}
	for i := 0; i < len(top.p); i += 4 { // what is clear becomes ice
		a := min(1, float64(top.p[i+3])/128)
		for c := range 3 {
			top.p[i+c] = uint8(float64(top.p[i+c])*a + from[c]*(1-a))
		}
		top.p[i+3] = 255
	}
	low[side], low[side+"_top"] = flat, top
	shell := slices.Index(m.mat, "puck_ice")
	lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
	for _, q := range m.tri {
		if q[3] == shell {
			for _, i := range q[:3] {
				lo, hi = vmin(lo, m.p[i]), vmax(hi, m.p[i])
			}
		}
	}
	old := *m
	*m = m1Part{mat: []string{side, side + "_top"}}
	for _, q := range old.tri {
		if q[3] != shell {
			continue
		}
		n := old.p[q[1]].sub(old.p[q[0]]).cross(old.p[q[2]].sub(old.p[q[0]]))
		up := math.Abs(n[1]) > .8*n.length() && old.p[q[0]][1] > (lo[1]+hi[1])/2
		t := [4]int{len(m.p), len(m.p) + 1, len(m.p) + 2, 0}
		for _, i := range q[:3] {
			p, uv := old.p[i], [2]float64{.5, .5}
			if up {
				uv = [2]float64{.03 + .94*(p[0]-lo[0])/(hi[0]-lo[0]), .03 + .94*(p[2]-lo[2])/(hi[2]-lo[2])}
			}
			m.p, m.n, m.uv, m.c = append(m.p, p), append(m.n, old.n[i]), append(m.uv, uv), append(m.c, old.c[i])
		}
		if up {
			t[3] = 1
		}
		m.tri = append(m.tri, t)
	}
}

// shuffleDecals lifts the marks of the lanes. They lie at exactly the height of what is under them: the first game draws one after the other, this engine
// sorts by distance, and then the tiles covered pictures and numbers, depending on how far down the lane one was. On ice the marks lie in the ice.
func shuffleDecals(parts map[string]*m1Part) {
	marks := [3][]string{
		{"SHIP_TILE_DOLPHIN_1", "SHIP_TILE_TRIM_1", "SHIP_TILE_NUMBER1", "SHIP_TILE_NUMBER2", "SHIP_TILE_NUMBER3", "SHIP_TILE_FOULZONE", "SHIP_TILE_SQUID_4"},
		{"MASK_TEX_F1A", "SHUF_BOARD_NEW1A", "SHUF_SANDBLEND_1A", "SHUFF_TEXT_NUMBERS", "SHUF_NEW_MASK1A", "SHUFF_TEXT1", "SHUFF_NEW_TEXT1", "SHUF_FISHY_NEW1A", "flame1", "SHAD_TREE5"},
		{"ICE_ZONE", "ICE_FOUL", "POINTICE", "STRIPE", "123", "ICE_BLEND_TIP1"},
	}
	up := [3]float64{.6, .6, 1.6}
	for _, w := range parts {
		for i, q := range w.tri {
			b := int(math.Round(w.p[q[0]][0] / 60000))
			if q[3] >= len(w.mat) || b < 0 || b > 2 || !slices.Contains(marks[b], strings.SplitN(w.mat[q[3]], "~", 2)[0]) {
				continue
			}
			if y := w.p[q[0]][1]; b < 2 && (y < -2 || y > 2 || math.Abs(w.p[q[1]][1]-y) > 1 || math.Abs(w.p[q[2]][1]-y) > 1) { // (what stands upright, and the dolphins on the pool's wall)
				continue
			}
			for j, k := range q[:3] {
				w.tri[i][j] = len(w.p)
				w.p = append(w.p, w.p[k].add(vec3{0, up[b], 0}))
				if len(w.n) > k {
					w.n = append(w.n, w.n[k])
				}
				w.uv, w.c = append(w.uv, w.uv[k]), append(w.c, w.c[k])
			}
		}
	}
}

// shuffleSounds packs the sounds of the level (16 bit, stored plainly in its wave dictionary) and the three boards' music:
// 'SBSN' u32 count; entry: char name[24], u32 rate, u32 samples; then all samples one after the other, one channel.
func shuffleSounds(raw, music, speech []byte) (out []byte, err error) {
	defer golfCatch(&err)
	var ent, pcm bytes.Buffer
	n := 0
	put := func(name string, rate int, s []byte) {
		var b [24]byte
		copy(b[:23], name)
		ent.Write(b[:])
		_ = binary.Write(&ent, binary.LittleEndian, []uint32{uint32(rate), uint32(len(s) / 2)})
		pcm.Write(s)
		n++
	}
	str := func(b []byte) string {
		if i := bytes.IndexByte(b, 0); i >= 0 {
			b = b[:i]
		}
		return string(b)
	}
	at := bytes.Index(raw, []byte("rwaID_WAVEDICT"))
	for i := at; at >= 0 && i < at+400; i++ { // the dictionary itself: 0x809, first 0x80a (its name), then 0x80c (count and waves)
		if gu32(raw, i) != 0x809 || gu32(raw, i+12) != 0x80a {
			continue
		}
		o := i + 24 + gu32(raw, i+16)
		if gu32(raw, o) != 0x80c {
			break
		}
		cnt := gu32(raw, o+12)
		o += 16
		for range cnt {
			h := o + 24
			size, bits, ch := gu32(raw, h+12), int(raw[h+16]), int(raw[h+17])
			d := h + gu32(raw, o+16)
			if gu32(raw, o) != 0x802 || gu32(raw, d) != 0x804 || bits != 16 || ch < 1 || ch > 2 {
				golfFail("the sounds are not as expected")
			}
			s := raw[d+12 : d+12+size]
			if ch == 2 {
				m := make([]byte, 0, size/2)
				for k := 0; k+3 < size; k += 4 {
					m = binary.LittleEndian.AppendUint16(m, uint16((int(int16(gu16(s, k)))+int(int16(gu16(s, k+2))))/2))
				}
				s = m
			}
			put(str(raw[h+0x70:h+0x70+24]), gu32(raw, h+4), s)
			o += 12 + gu32(raw, o+4)
		}
		break
	}
	if n == 0 {
		golfFail("the level has no sounds")
	}
	// the music: segments of 0x2800-byte blocks that hold 0x2010 bytes of IMA ADPCM each (36 bytes = 64 samples)
	if len(music) > 0x800 && gu32(music, 0) == 0x80d && gu32(music, 12) == 0x80e {
		segs, data := gu32(music, 0x38), 24+gu32(music, 16)+12
		rate, block, used := gu32(music, 0x204), gu32(music, 0x1ec), gu32(music, 0x1fc)
		if segs != 5 || block != 0x2800 || used != 0x2010 || rate < 8000 || rate > 48000 {
			golfFail("the music is not as expected (%d %x %x %d)", segs, block, used, rate)
		}
		name := 0x128 + 20*segs
		for i := range segs {
			from, size := gu32(music, 0x88+0x20*i+0x1c), gu32(music, 0x128+4*i)
			s := str(music[name : name+32])
			name += (len(s) + 16) / 16 * 16
			if !strings.HasPrefix(s, "levelmusic") {
				continue
			}
			var pack []byte
			for o := data + from; len(pack) < size; o += block {
				pack = append(pack, music[o:o+min(used, size-len(pack))]...)
			}
			put(s, rate, imaXbox(pack))
		}
	}
	if len(speech) > 0 { // what the players say: "goodshot_who1" to 3, "victory1_who"
		if e := kitMusic(speech, func(name string, rate, _, _ int, b []byte) {
			if strings.HasPrefix(name, "goodshot_") || strings.HasPrefix(name, "victory1_") {
				put(name, rate, imaXbox(b))
			}
		}); e != nil {
			golfFail("the voices: %v", e)
		}
	}
	out = append(out, "SBSN"...)
	out = binary.LittleEndian.AppendUint32(out, uint32(n))
	return slices.Concat(out, ent.Bytes(), pcm.Bytes()), nil
}

// imaXbox unpacks IMA ADPCM in blocks of 36 bytes, one channel.
func imaXbox(b []byte) (out []byte) {
	step := []int{7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
		598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
		18500, 20350, 22385, 24623, 27086, 29794, 32767}
	move := []int{-1, -1, -1, -1, 2, 4, 6, 8}
	for ; len(b) >= 36; b = b[36:] {
		v, i := int(int16(gu16(b, 0))), min(int(b[2]), 88)
		out = binary.LittleEndian.AppendUint16(out, uint16(v))
		for k := range 63 {
			n, s := int(b[4+k/2]>>(4*(k&1))&15), step[i]
			d := s >> 3
			if n&1 != 0 {
				d += s >> 2
			}
			if n&2 != 0 {
				d += s >> 1
			}
			if n&4 != 0 {
				d += s
			}
			if n&8 != 0 {
				d = -d
			}
			v, i = max(-32768, min(32767, v+d)), max(0, min(88, i+move[n&7]))
			out = binary.LittleEndian.AppendUint16(out, uint16(v))
		}
	}
	return
}
