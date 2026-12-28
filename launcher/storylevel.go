package main

// Story levels of the first game, to walk around in: world, textures, collision and coins come from the player's own copy, characters, camera and
// display from this game's Waterhole, which it stands in for (source/runtime/native_mad1level.h, MAD2_MAD1LEVEL). The same thing for developers,
// with more explanation: tools/mad1/level.py. A level of the first game is made of areas far from each other; a gate near the start of each leads
// to the next one.

import (
	"bytes"
	"cmp"
	"encoding/hex"
	"errors"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"regexp"
	"slices"
	"sort"
	"strconv"
	"strings"
	"time"

	"mad2launcher/iga"
)

const (
	storyVersion = 14 // raise it when the result changes: it is made again
	storyBase    = "Content/Streams/win/Waterhole.bld"
	storyLeast   = 150 // triangles; smaller areas are leftovers of cutscenes
)

// levels whose result changed since the others' did: only these are made again (the numbers stay when storyVersion is raised)
var storyNewer = map[string]int{"shuffle": 2}

type storyLevel struct {
	key, name, stream string
	start, who        string // the object of the first game where the level begins, the character
	from, n           int    // first area and number of areas (0 = all) of a level too big for one file
}

var storyLevels = []storyLevel{ // in the first game's order
	{"kingofny", "King of New York", "kingofny", "Marty Actor", "Marty", 0, 0},
	{"escape", "Marty's Escape", "escape", "checkpoint_x_martys_pen", "Marty", 0, 0},
	{"street", "N.Y. Street Chase", "street", "Alex Actor", "Alex", 0, 0},
	{"mutiny", "Penguin Mutiny", "mutiny", "", "Marty", 0, 0},
	{"jungle", "Mysterious Jungle", "jungle", "Alex Actor", "Alex", 0, 0},
	{"lemurs", "Save the Lemurs", "lemurs", "Marty Actor", "Marty", 0, 0},
	{"banquet", "Jungle Banquet", "banquet", "Gloria Actor", "Gloria", 0, 0},
	{"coming2", "Coming of Age 1", "coming", "Melman Actor", "Melman", 2, 9}, // the hub, where it begins
	{"coming", "Coming of Age 2", "coming", "Marty Actor", "Marty", 0, 2},
	{"beach", "Back to the Beach", "beach", "Alex Actor", "Alex", 0, 0},
	{"rescue", "Marty to the Rescue", "rescue", "Alex Actor", "Alex", 0, 0},
	{"battle", "Final Battle", "battle", "Alex Actor", "Alex", 0, 0},
	{"kingofnyplay", "King of New York (story)", "kingofny", "Marty Actor", "Marty", 0, 0},
	{"escapeplay", "Marty's Escape (story)", "escape", "checkpoint_x_martys_pen", "Marty", 0, 0},
	{"streetplay", "N.Y. Street Chase (story)", "street", "Alex Actor", "Alex", 0, 0},
	{"mutinyplay", "Penguin Mutiny (story)", "mutiny", "", "Marty", 0, 0},
	{"jungleplay", "Mysterious Jungle (story)", "jungle", "Alex Actor", "Alex", 0, 0},
	{"lemursplay", "Save the Lemurs (story)", "lemurs", "Marty Actor", "Marty", 0, 0},
	{"banquetplay", "Jungle Banquet (story)", "banquet", "Gloria Actor", "Gloria", 0, 0},
	{"comingplay", "Coming of Age (story)", "coming", "Melman Actor", "Melman", 0, 0},
	{"beachplay", "Back to the Beach (story)", "beach", "Alex Actor", "Alex", 0, 0},
	{"rescueplay", "Marty to the Rescue (story)", "rescue", "Alex Actor", "Alex", 0, 0},
	{"battleplay", "Final Battle (story)", "battle", "Alex Actor", "Alex", 0, 0},
	{"rave", "Lemur Rave", "rave", "", "Marty", 0, 0},
	{"shuffle", "Shuffleboard", "shuffle", "", "Marty", 0, 0},
}

// mini: not a story level, it has an entry in the minigame menu.
func (l storyLevel) mini() bool { return l.key == "rave" || l.key == "shuffle" }

// play: the first game's own scripts run in it (native_mad1play.h) and draw their things themselves: no yellow gates, totems, coins or props of ours.
func (l storyLevel) play() bool { return strings.HasSuffix(l.key, "play") }

// of: the level itself or the way it is played
func (l storyLevel) of(key string) bool { return strings.TrimSuffix(l.key, "play") == key }

func storyOf(key string) *storyLevel {
	for i := range storyLevels {
		if storyLevels[i].key == key {
			return &storyLevels[i]
		}
	}
	return nil
}

// storyKind says what a material of Waterhole can be used for.
func storyKind(n string) string {
	for _, k := range [][2]string{{"ZebraTree_Bark", "solid"}, {"ZebrTree_Branches", "solid"}, {"ZebraTree_Leaves", "alpha"}, {"Base_DryGrass_", "blend"}, {"Base_HippoGrass", "blend"},
		{"Base_LionWall", "blend"}, {"Base_LionGrass", "blend"}, {"Base_BurmToGrass", "blend"}, {"Base_liongrass", "blend"}} {
		if strings.HasPrefix(n, k[0]) {
			return k[1]
		}
	}
	return ""
}

// pictures of Waterhole nobody sees any more: its land and the figures that are not in storyKeep; never those of the players, their clothes and portraits
var storyFree = regexp.MustCompile(`/Levels/|/Models/(Crocodile|CrocBoss|Elephant|Giraffe|Granny|Granny_Purse|Lion|MotoMoto|Jeep|Desk|Boulder|dutyfree|crane|rhino|Throne_Julian|Toad|Ostrich_Egg|BeeHive|Bee)/`)

var storyFlat = &rgba{16, 16, bytes.Repeat([]byte{0, 128, 0, 128}, 256)} // flat normal map: x in alpha, y in green
var storyLook = gLook{[]string{"Opaque", "NoShadow", "Trans", "YonIgnore", "Props", "Inst", "Gates"}, 5000 * 3, 0, 1, 0,
	map[int]gTex{1: {"n1", storyFlat}, 2: {"black", solid(0, 0, 0)}, 9: {"n9", storyFlat}, 10: {"black10", solid(0, 0, 0)}},
	map[int]gTex{4: {"n4", storyFlat}, 5: {"black5", solid(0, 0, 0)}, 6: {"lit6", solid(255, 255, 255)}, 11: {"n11", storyFlat}, 12: {"black12", solid(0, 0, 0)}}, true} // 6 = baked light

// actors of Waterhole that stay: the players and what belongs to them
var storyKeep = strings.Split("Alex|Gloria|Marty|Melman|Player Switcher|Player UI Controller|Camera Controller|Camera Shaker|Button_Icon_Manager|Clock Tick SFX Controller|Health Controller|Edge Climber|Attention Getter|"+
	"_SaveInfoManager|A Start of the Level|Mango_Thrown|Alex_MangoPickup|Melman_CopterBlur2|Gloria_BubbleShotProjectile|Gloria_AirBubble|Enemy Death Effects|Cam_SideToSide|Respawn_marker|Alex_RoarCone|"+
	"GenericTarget|Generic_MeasurementActor|scratch position actor|Home|DF_MelmanTarget", "|")
var storyKeepStart = regexp.MustCompile(`^(Clothing_|hurt |Hurt 0|viewportSettings_|Alex_Anims|Melman_Anims|Gloria_Anims|Marty_Anims|Button_)`)

// models of the first game that just stand there; what moves, talks or is picked up is not in here
var storyProps = strings.Split("HayBale|garbage_can|janitor_cart|fort|fort_wall|Kick_gate|PressurePlate|jumpRing|Horizontal_jumpRing|powerstone_stage_new|bucket|zoovenir_alex_glove|zoovenir_alex_crown|"+
	"zoovenir_gloria_flowers|zoovenir_marty_strawhat|zoovenir_marty_glasses|zoovenir_gloria_starfish|zoovenir_melman_clock|zoovenir_melman_tissuebox|rubba_ducky|stuffed_bear", "|")

// ---- the first game ----

type m1Actor struct {
	set         []byte // block 1: the settings of its script
	name, model string
	m           [16]float64
	clips       map[int]string // the model's animations
}

func (o m1Actor) at() vec3 { return vec3{o.m[12], o.m[13], o.m[14]} }

var m1GUID = regexp.MustCompile(`\{([0-9A-Fa-f]{8})-([0-9A-Fa-f]{4})-([0-9A-Fa-f]{4})-([0-9A-Fa-f]{4})-([0-9A-Fa-f]{12})\}`)

// m1Placed: the actors of a level with the model they show ("" = none).
func m1Placed(d []byte) (out []m1Actor) {
	guid := func(v []byte) string { // as it is stored: the first three numbers turned around
		m := m1GUID.FindSubmatch(v)
		if m == nil {
			return ""
		}
		var r []byte
		for i, x := range m[1:] {
			b, _ := hex.DecodeString(string(x))
			if i < 3 {
				slices.Reverse(b)
			}
			r = append(r, b...)
		}
		return string(r)
	}
	file, model, clips := map[string]string{}, map[string][]string{}, map[string]map[int]string{}
	type prop struct {
		class string
		key   int
	}
	type raw struct {
		a     m1Actor
		model []byte
	}
	var acts []raw
	for o := 0; o+12 <= len(d); {
		t, n := gu32(d, o), gu32(d, o+4)
		if o+12+n > len(d) {
			break
		}
		b := d[o+12 : o+12+n]
		o += 12 + n
		if t == 0x716 && len(b) > 8 {
			if k := gu32(b, 4); k < 200 && 28+k <= len(b) {
				at := 8 + k
				if gu32(b, at) == 16 {
					at += 4
				}
				file[string(b[at:at+16])] = cString(b[8 : 8+k])
			}
		}
		if t != 0x704 {
			continue
		}
		props := map[prop][]byte{}
		var c, class, id string
		var x raw
		has, moves := false, map[int]string{}
		var refs []string // the files it names: model and animations in any order
		for i := 4; i+8 <= len(b); {
			z, k := gu32(b, i), gu32(b, i+4)
			if z < 8 || i+z > len(b) {
				break
			}
			v := b[i+8 : i+z]
			i += z
			switch {
			case k == 0x20000000:
				class = cString(v)
			case k == 0x40000000:
				id = string(v)
			case k == 0x80000000:
				c = cString(v)
			case c == "CSystemCommands" && len(v) == 64:
				has = true
				for j := range x.a.m {
					x.a.m[j] = gf32(v, 4*j)
				}
			case c == "CTFBModel" && k == 3 && len(v) > 44:
				moves[gu32(v, 0)] = guid(v[4:])
			default:
				if c == "CSystemCommands" && k == 0 && len(v) >= 16 {
					refs = append(refs, string(v[:16]))
				}
				if _, ok := props[prop{c, k}]; !ok {
					props[prop{c, k}] = v
				}
			}
		}
		if class == "CTFBModel" {
			model[id], clips[id] = refs, moves
		} else if class == "CProtoActor" && has {
			x.a.name, x.a.set, x.model = cString(props[prop{"CProtoActor", 0}]), props[prop{"CProtoActor", 1}], props[prop{"CProtoActor", 2}]
			acts = append(acts, x)
		}
	}
	for _, x := range acts {
		id := guid(x.model)
		x.a.clips = map[int]string{}
		for _, g := range model[id] {
			if x.a.model == "" || !strings.HasSuffix(strings.ToLower(x.a.model), ".dff") && strings.HasSuffix(strings.ToLower(file[g]), ".dff") {
				x.a.model = file[g]
			}
		}
		for k, g := range clips[id] {
			x.a.clips[k] = file[g]
		}
		out = append(out, x.a)
	}
	return
}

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

// ---- Waterhole ----

// reach lists the objects an op of a script refers to (things with a name are included, not entered).
func (l *gLevel) reach(a int) map[int]bool {
	seen := map[int]bool{}
	shared := func(x int) bool {
		c := l.class(x)
		return strings.HasPrefix(c, "ig") || strings.HasPrefix(c, "Op") || strings.HasSuffix(c, "Info") || c == "ScriptSet" || l.fix4[x+8] && l.word(x+8) < len(l.str) && l.str[l.word(x+8)] != ""
	}
	var walk func(x, deep int)
	walk = func(x, deep int) {
		if x == 0 || l.class(x) == "" || seen[x] {
			return
		}
		seen[x] = true
		if deep >= 6 || deep > 0 && shared(x) {
			return
		}
		for o := 4; o < l.osize(x); o += 4 {
			walk(l.ptr(x+o), deep+1)
		}
		if arr := l.ptr(x + 0x14); arr != 0 && l.class(arr) == "" && l.osize(x) >= 0x18 && l.word(x+8) < 4096 {
			for i := range l.word(x + 8) {
				walk(l.ptr(arr+4*i), deep+1)
			}
		}
	}
	walk(a, 0)
	delete(seen, a)
	return seen
}

// storyNoSave keeps the player's save out of a minigame that borrows Waterhole. (1) The block of the start script that takes away what the story is done
// with: once the crocodile boss is beaten, the actors of the set "Croc Bombing" go, and six of the shuffleboard's figures are such actors: no pucks.
// Its first two ops become its last two, which only go on. (2) SaveInfoManager.ai, which removes what the lists of the level played before name and
// writes to them: its three lines "add to the set of things to go through" (mode +0x28 = 0) become "take out of it" (1), and the set stays empty.
func storyNoSave(l *gLevel, d []byte) {
	blocks, adds := 0, 0
	for _, s := range l.find("ScriptInfo") {
		list := l.ptr(s + 0x20)
		if list == 0 {
			continue
		}
		arr := l.ptr(list + 0x14)
		op := func(pc int) int { return l.resolve(l.word(arr + 4*pc)) }
		if strings.HasSuffix(l.name(s), "/Starting Cutscene.ai") {
			first := -1
			for pc := range l.word(list + 8) {
				o := op(pc)
				if l.class(o) == "OpUserBehavior" {
					first = pc
				}
				if l.class(o) != "OpForEach" || first < 0 || !l.reachName(o, "ScriptSet", "Croc Bombing") {
					continue
				}
				if l.class(op(pc+3)) == "OpSetBehavior" && l.class(op(pc+4)) == "OpFlowBehavior" {
					pu32(d, arr+4*(first+1), l.word(arr+4*(pc+3)))
					pu32(d, arr+4*(first+2), l.word(arr+4*(pc+4)))
					blocks++
				}
			}
		}
		if strings.HasSuffix(l.name(s), "/SaveInfoManager.ai") {
			for pc := 2; pc < 5; pc++ {
				if o := op(pc); l.class(o) == "OpChangeMembership" && l.word(o+0x28) == 0 {
					pu32(d, o+0x28, 1)
					adds++
				}
			}
		}
	}
	if blocks != 1 || adds != 3 {
		golfFail("Waterhole's story scripts are not as expected")
	}
}

// reachName: does this op refer to the thing of that class and name?
func (l *gLevel) reachName(o int, class, name string) bool {
	for x := range l.reach(o) {
		if l.class(x) == class && l.name(x) == name {
			return true
		}
	}
	return false
}

// storyStart makes the level's start script always put this character at the reset point. Nothing behind its first question runs any more, so
// three pointers of its list of ops are enough.
func storyStart(l *gLevel, d []byte, who, point int) {
	var ops []int
	arr := 0
	for _, s := range l.find("ScriptInfo") {
		if list := l.ptr(s + 0x20); strings.HasSuffix(l.name(s), "/Starting Cutscene.ai") && list != 0 {
			arr = l.ptr(list + 0x14)
			for i := range l.word(list + 8) {
				ops = append(ops, l.resolve(l.word(arr+4*i)))
			}
		}
	}
	isVar := func(x int) bool {
		if l.class(x) == "OpCreateVariable" {
			for o := 0xc; o < l.osize(x); o += 4 {
				if l.fix4[x+o] && l.word(x+o) < len(l.str) && l.str[l.word(x+o)] == "PLAYER TO SPAWN" {
					return true
				}
			}
		}
		return false
	}
	has := func(pc int, f func(x int) bool) bool {
		if pc < len(ops) {
			for x := range l.reach(ops[pc]) {
				if f(x) {
					return true
				}
			}
		}
		return false
	}
	actor := func(x int) bool { return l.class(x) == "ActorInfo" }
	var user []int
	block, sets, pick, at := -1, -1, -1, -1
	for pc, o := range ops {
		if l.class(o) == "OpUserBehavior" {
			user = append(user, pc)
			spawn, player := false, false
			for q := pc; q < min(pc+9, len(ops)); q++ {
				spawn = spawn || q < pc+4 && l.class(ops[q]) == "OpSpawn" && has(q, func(x int) bool { return x == point })
				player = player || has(q, isVar)
			}
			if block < 0 && spawn && player {
				block = pc
			}
		}
		if pick < 0 && l.class(o) == "OpSetReference" && has(pc, isVar) && has(pc, actor) {
			pick = pc
		}
	}
	for pc, o := range ops {
		if sets < 0 && block >= 0 && l.class(o) == "OpSetBehavior" && l.reach(o)[ops[block]] {
			sets = pc
		}
		if at < 0 && len(user) > 1 && pc >= user[0] && pc < user[1] && l.class(o) == "OpCheckValue" {
			at = pc
		}
	}
	if block < 0 || sets < 0 || pick < 0 || at < 0 || sets+1 >= len(ops) || l.class(ops[sets+1]) != "OpFlowBehavior" || at+3 > len(ops) {
		golfFail("Waterhole's start script is not as expected")
	}
	for k, pc := range []int{pick, sets, sets + 1} {
		pu32(d, arr+4*(at+k), l.word(arr+4*pc))
	}
	pu32(d, ops[sets+1]+0x24, 0xffffffff) // done for this frame
	// The list with the character in it is shared with the totem's menu (writing into it made "Alex" there give the start's character): another
	// step's list with the wanted one is used.
	holds := func(o int) (list, actor int) {
		if p := l.ptr(o + 0x28); p != 0 && l.class(p) == "ScriptGroupStack" {
			if a := l.ptr(p + 0x1c); a != 0 && l.class(a) == "ActorInfo" {
				return p, a
			}
		}
		return
	}
	if list, _ := holds(ops[pick]); list != 0 {
		for _, o := range l.find("OpSetReference") {
			if _, a := holds(o); a == who {
				pu32(d, ops[pick]+0x28, l.word(o+0x28))
				return
			}
		}
	}
	golfFail("Waterhole's start script: no list with the character")
}

// ---- the conversion ----

var (
	storyDigits = regexp.MustCompile(`\d+|\D+`)
	storyCheck0 = regexp.MustCompile(`^(Marty_|Alex_|Melman_|Gloria_)?Check ?[Pp]oint[ _]*0*[01]?$`)
	storyCheck  = regexp.MustCompile(`(?i)start|check ?point`)
	storyRipple = regexp.MustCompile(`(?i)^wripl`)
	storyCut    = regexp.MustCompile(`(?i)cutscene|starter|^(end)?cs_`)
)

func naturalCompare(a, b string) int {
	x, y := storyDigits.FindAllString(a, -1), storyDigits.FindAllString(b, -1)
	for i := range min(len(x), len(y)) {
		n, e1 := strconv.Atoi(x[i])
		m, e2 := strconv.Atoi(y[i])
		if c := cmp.Compare(n, m); e1 == nil && e2 == nil && c != 0 {
			return c
		} else if e1 != nil || e2 != nil {
			if c := strings.Compare(x[i], y[i]); c != 0 {
				return c
			}
		}
	}
	return cmp.Compare(len(x), len(y))
}

// convertStory builds the level; lines = what the game has to know about it; notes = numbers for tests.
func convertStory(raw, donor []byte, lv storyLevel) (out []byte, lines []string, notes string, err error) {
	defer golfCatch(&err)
	note := func(f string, a ...any) { notes += fmt.Sprintf(f+"\n", a...) }
	parts, _ := m1Read(raw)
	tex, acts := m1Textures(raw), m1Placed(raw)
	low := map[string]string{}
	for _, n := range slices.Sorted(mapKeys(tex)) {
		low[strings.ToLower(n)] = n
	}
	for _, w := range parts {
		for i, n := range w.mat {
			if k, ok := low[strings.ToLower(n)]; ok {
				w.mat[i] = k
			}
		}
	}
	flows := glassNames(parts, tex, storyRipple.MatchString)
	col := parts["Col"]
	if col == nil || parts["Opaque"] == nil || len(col.tri) == 0 {
		golfFail("%s.stream: %v", lv.stream, errMad1)
	}
	l, d := readLevel(donor), slices.Clone(donor)
	pl := storyAreas(col.p, col.tri, lv.from, lv.n)
	if lv.key == "shuffle" { // far apart, and none ahead of another: the camera looks along +z, and Tiki's dark hall stood next to the pool
		k := 0
		for i := range pl.areas {
			if a := &pl.areas[i]; a.used && k < 3 {
				b := min(2, max(0, int(math.Round(a.org[0]/60000))))
				a.to = []vec3{{-700, 0, 0}, {0, 0, -500}, {700, 0, 0}}[b]
				k++
			}
		}
	}

	// ground: equal corners become one
	g := &storyGround{}
	num, lowest := map[[3]int]int{}, map[int]float64{}
	for i, t := range col.tri {
		k := pl.of[i]
		if k < 0 || !pl.areas[k].used {
			continue
		}
		var q gTri
		for j := range q {
			p := pl.shift(col.p[t[j]], k).scale(golfScale)
			r := [3]int{}
			for c := range p {
				r[c] = int(math.RoundToEven(p[c] * 1000))
				p[c] = float64(r[c]) / 1000
			}
			n, ok := num[r]
			if !ok {
				n = len(g.v)
				num[r], g.v = n, append(g.v, p)
			}
			q[j] = n
			if y, ok := lowest[k]; !ok || p[1] < y {
				lowest[k] = p[1]
			}
		}
		if q[0] != q[1] && q[1] != q[2] && q[0] != q[2] {
			g.tri = append(g.tri, q)
		}
	}
	ground, at, gv, gt := d, 0, slices.Clip(g.v), slices.Clip(g.tri)
	var sets []solidSet
	if lv.play() {
		for _, t := range solidSets(raw, acts) {
			k := 0
			for i, p := range t.v {
				if i == 0 {
					k, _ = pl.near(p)
				}
				t.v[i] = pl.shift(p, k).scale(golfScale)
			}
			for _, q := range t.tri {
				gt = append(gt, gTri{q[0] + len(gv), q[1] + len(gv), q[2] + len(gv)})
			}
			gv, sets = append(gv, t.v...), append(sets, t)
		}
	}
	if hk := findHavok(d); 3*len(gv) > gu32(d, hk.shape+0x48) || 4*len(gt) > gu32(d, hk.shape+0x54) { // Coming of Age
		at, ground = roomierHavok(l, d, len(gv), len(gt))
	}
	lines = append(lines, solidLines(sets, len(g.v), gv, findHavok(ground).move)...)
	writeGolfGround(ground, gv, gt, make([]byte, len(gt)), storyTree)
	note("collision %d %d", len(gv), len(gt))
	place := func(p vec3, below float64) (k int, q vec3, h float64, ok bool) {
		k, far := pl.near(p)
		if far > 50 || !pl.areas[k].used {
			return
		}
		q = pl.shift(p, k).scale(golfScale)
		h, ok = g.floor(q, 1.5, below)
		return
	}

	// where each area begins
	type mark struct {
		class int
		name  string
		p     vec3
	}
	var marks []mark
	want := []string{lv.start, "Alex Actor", "Marty Actor", "Gloria Actor", "Melman Actor"}
	for _, a := range acts {
		m := mark{99, a.name, a.at()}
		switch i := slices.Index(want, a.name); {
		case i >= 0 && a.name != "":
			m.class = 1 + i
		case storyCheck0.MatchString(a.name):
			m.class = 10
		case storyCheck.MatchString(a.name):
			m.class = 20
		case strings.Contains(strings.ToLower(a.model), "coin"):
			m.class = 30
		case a.model != "":
			m.class = 40
		default:
			continue
		}
		marks = append(marks, m)
	}
	slices.SortStableFunc(marks, func(a, b mark) int { return cmp.Or(cmp.Compare(a.class, b.class), naturalCompare(a.name, b.name)) })
	type begin struct {
		at   vec3
		name string
	}
	start := map[int]begin{}
	var order []int // shuffleboard: the area of every board
	first := 0
	for turn := range 3 { // first without the cutscenes' own marks and with room for the camera (behind the player = -z)
		for _, m := range marks {
			k, at, h, ok := place(m.p, 8)
			if _, have := start[k]; !ok || have || m.class >= 10 && turn < 2 && storyCut.MatchString(m.name) {
				continue
			}
			at[1] = h
			if g.blocked(at.add(vec3{0, .3, 0}), at.add(vec3{0, 2.2, 0})) || m.class >= 10 && turn == 0 && g.blocked(at.add(vec3{0, 1.5, 0}), at.add(vec3{0, 2.3, -5})) {
				continue
			}
			if _, ok := g.beside(at, 6, 16); ok || turn == 2 {
				start[k] = begin{at, m.name}
			}
		}
	}
	shuffle := lv.key == "shuffle"
	if shuffle { // a board each, at the line the pucks start from
		clear(start)
		for i, b := range shuffleBoards {
			y, _ := shuffleFloor(col, vec3{b.x, 0, b.z})
			k, _ := pl.near(vec3{b.x, y, b.z})
			start[k] = begin{pl.shift(vec3{b.x, y, b.z}, k).scale(golfScale), b.name}
			order = append(order, k)
			if i == 0 {
				first = k
			}
		}
	}
	areas := slices.Sorted(mapKeys(start))
	if len(areas) == 0 {
		golfFail("%s: no place to start", lv.key)
	}
	for i, k := range areas {
		if lv.start != "" && start[k].name == lv.start {
			areas = append([]int{k}, slices.Delete(areas, i, i+1)...)
			break
		}
	}
	gate := map[int]vec3{}
	if shuffle {
		areas = order
	}
	first = areas[0]
	var doors []storyDoor
	if !shuffle {
		doors = storyDoors(lv.key, acts, g, place, note)
	}
	areas = slices.DeleteFunc(areas, func(k int) bool {
		if shuffle {
			return false
		}
		q, ok := g.beside(start[k].at, 6, 16)
		if !ok {
			q, ok = g.beside(start[k].at, 3, 6)
		}
		if ok {
			gate[k] = q
		}
		return !ok && k != first && !slices.ContainsFunc(doors, func(o storyDoor) bool { return o.area == k })
	})
	var join [][2]int
	for _, o := range doors {
		if o.to < 0 {
			continue
		}
		i, j := slices.Index(areas, o.area), slices.Index(areas, doors[o.to].area)
		if i >= 0 && j >= 0 {
			if o.both {
				join = append(join, [2]int{i, j})
			}
			if !lv.play() {
				lines = append(lines, o.line(doors, j))
			}
			note("door %s: area %d -> %d", o.name, i, j)
		}
	}
	group, groups := storyGroups(len(areas), join)

	// actors of Waterhole: the story away, then the ones that get a new job
	act := map[string]int{}
	for _, a := range l.find("ActorInfo") {
		act[l.name(a)] = a
	}
	names := slices.Sorted(mapKeys(act))
	by := func(script string) (r []int) {
		for _, n := range names {
			if s := l.ptr(act[n] + 0x104); s != 0 && l.name(s)[strings.LastIndexByte(l.name(s), '/')+1:] == script {
				r = append(r, act[n])
			}
		}
		return
	}
	for _, n := range names {
		if !slices.Contains(storyKeep, n) && !storyKeepStart.MatchString(n) {
			pv3(d, act[n]+0x50, vec3{3000, -2000, 3000})
		}
	}
	point, who := act["Reset Point_post_marty"], act[lv.who]
	if point == 0 || who == 0 {
		golfFail("this Waterhole has other actors")
	}
	pv3(d, point+0x50, start[first].at)
	totems := by("Switcher.ai")
	rings := &m1Part{mat: []string{"mad1_gate"}}
	ringed := map[int]bool{}
	for i, k := range areas {
		c := start[k].at
		away := []vec3{c}
		lines = append(lines, fmt.Sprintf("A %.2f %.2f %.2f %.1f %s", c[0], c[1], c[2], lowest[k]-12, start[k].name))
		// a yellow ring only where the first game changed the place with a scene or another animal: from each group of areas to the next one
		if q, ok := gate[k]; ok && groups > 1 && !ringed[group[i]] && !lv.play() {
			ringed[group[i]] = true
			away = append(away, q)
			rings.addRing(q, c)
			lines = append(lines, fmt.Sprintf("P %.2f %.2f %.2f %d", q[0], q[1], q[2], slices.Index(group, (group[i]+1)%groups)))
		}
		if lv.play() { // one, deep below and always awake: the runtime changes the character through its script
			if i == 0 && len(totems) > 0 {
				pv3(d, totems[0]+0x50, vec3{c[0], c[1] - 300, c[2]})
				pu32(d, totems[0]+0x128, int(math.Float32bits(20000)))
				pu32(d, totems[0]+0x12c, 0)
				if on := act["Treetop Switcher"]; on != 0 {
					copy(d[totems[0]+0x130:totems[0]+0x138], donor[on+0x130:])
				}
			}
			continue
		}
		if len(totems) > 0 && !shuffle {
			if t, ok := g.beside(c, 5, 16, away...); ok && lv.key != "rave" {
				pv3(d, totems[0]+0x50, t)
				if on := act["Treetop Switcher"]; on != 0 { // the other two only appear with the story: when and from where an actor is active as in this one
					copy(d[totems[0]+0x128:totems[0]+0x138], donor[on+0x128:])
				}
				note("totem %.2f %.2f %.2f", t[0], t[1], t[2])
				totems = totems[1:]
			}
		}
	}
	if next := storyNext(lv.key); next != nil && lv.play() { // its own scripts say when it is over
		lines = append(lines, "N "+next.key)
	} else if next != nil {
	ends:
		for _, n := range storyEnds[lv.key] {
			for _, a := range acts {
				if a.name != n {
					continue
				}
				if k, q, h, ok := place(a.at(), 25); ok && slices.Contains(areas, k) {
					q[1] = h
					rings.addRing(q, q.add(vec3{0, 0, -4}))
					lines = append(lines, fmt.Sprintf("E %.2f %.2f %.2f %s", q[0], q[1], q[2], next.key))
					note("end %s: area %d", n, slices.Index(areas, k))
					break ends
				}
				note("end %s: no ground", n)
			}
		}
	}
	var coins []vec3
	for _, a := range acts {
		if !lv.play() && strings.Contains(strings.ToLower(a.model), "coin") && strings.Contains(strings.ToLower(a.name), "coin") {
			if _, q, _, ok := place(a.at(), 12); ok {
				coins = append(coins, q)
			}
		}
	}
	slots := by("Generic_Coin.ai")
	step := max(1, float64(len(coins))/float64(max(1, len(slots))))
	for i := range min(len(coins), len(slots)) {
		pv3(d, slots[i]+0x50, coins[int(float64(i)*step)])
	}
	near, far := vec3{}, math.Inf(1)
	for i := range min(len(coins), len(slots)) {
		if c := coins[int(float64(i)*step)]; c.sub(start[first].at).length() < far {
			near, far = c, c.sub(start[first].at).length()
		}
	}
	note("coins %d, the first one at %.2f %.2f %.2f", len(coins), near[0], near[1], near[2])
	if len(coins) > 0 {
		note("coin 0 at %.2f %.2f %.2f", coins[0][0], coins[0][1], coins[0][2])
	}
	for _, a := range l.find("TFBGrassStaticParamsAttr") { // grass that grows without a mesh
		if v := l.ptr(a + 0x10); v != 0 && l.class(v) == "igShaderConstantVector" {
			pv3(d, v+0x20, vec3{3000, -2000, 3000})
		}
	}
	if host := act["Coin_Simple_S_0"]; lv.play() && host != 0 { // the friends in the scenes: doubles, figures 0 to 3 (mp_friends in native_mad1play.h)
		for k, n := range shuffleRiders {
			if a := act[n]; a != 0 {
				lines = append(lines, figureLine(l, d, host, a, k))
			}
		}
	}
	storyStart(l, d, who, point)
	if lv.key == "shuffle" || lv.key == "rave" {
		storyNoSave(l, d)
	}

	evenLight(l, d)
	for _, a := range l.find("DirectionalLightInfo") { // the light of leaves and figures: as strong as it was, without the orange
		if c, ok := map[string][3]uint8{"_worldLight1": {0x88, 0x48, 0xe0}, "_worldLight2": {0x20, 0, 0}, "_worldLight3": {0x30, 0, 0}}[l.name(a)]; ok {
			for i, v := range c {
				copy(d[a+0x20+4*i:], []byte{v, v, v, 255})
			}
		}
	}

	// what is seen: Waterhole's away
	dn := newDonor(l, d, true)
	if at > 0 {
		dn.ground(at, ground)
	}
	if dn.water = findWater(l, flows); dn.water == nil {
		golfFail("no water in Waterhole")
	}
	used := map[int]bool{}
	for _, s := range dn.slots {
		for _, x := range s {
			used[x.ib] = true
		}
	}
	hidden := 0
	for _, o := range l.find("igGeometry") { // water and foam have vertices of another make: judged by their boxes
		_, ib := dn.buffers(o)
		box := l.ptr(o + 0xc)
		if ib == 0 || box == 0 || used[ib] {
			continue
		}
		if s := gv3(donor, box+8).add(gv3(donor, box+20)); max(math.Abs(s[0]), math.Abs(s[1]), math.Abs(s[2])) > 12 {
			dn.hide(ib)
			hidden++
		}
	}

	// the first game's in: every triangle goes with the area it is nearest to, up to 500 m around it (skyline)
	props := &m1Part{}
	models := map[string]*m1Part{}
	for _, a := range acts {
		n := a.model
		if i := strings.LastIndexByte(n, '.'); i < 0 || lv.play() || !slices.Contains(storyProps, n[:i]) {
			continue
		}
		if models[n] == nil {
			models[n] = m1Model(raw, n)
		}
		m, base := models[n], len(props.p)
		r := mat3{{a.m[0], a.m[1], a.m[2]}, {a.m[4], a.m[5], a.m[6]}, {a.m[8], a.m[9], a.m[10]}}
		for i, p := range m.p {
			c := m.c[i]
			props.p, props.uv, props.c = append(props.p, p.mul(r).add(a.at())), append(props.uv, m.uv[i]), append(props.c, [4]uint8{c[0] / 2, c[1] / 2, c[2] / 2, c[3]})
		}
		var mats []int
		for _, x := range m.mat {
			if k, ok := low[strings.ToLower(x)]; ok {
				x = k
			}
			k := slices.Index(props.mat, x)
			if k < 0 {
				k, props.mat = len(props.mat), append(props.mat, x)
			}
			mats = append(mats, k)
		}
		for _, t := range m.tri {
			props.tri = append(props.tri, [4]int{t[0] + base, t[1] + base, t[2] + base, mats[t[3]]})
		}
	}
	if shuffle {
		shuffleDecals(parts)
	}
	if lv.of("rescue") {
		rescueSky(parts["NoShadow"])
	}
	sky := parts["Sky"]
	src := &golfSource{parts: map[string]*m1Part{}, tex: tex}
	parts["Props"] = props
	night := &m1Part{} // the starry dome around Mysterious Jungle's last scene: seen only from inside, for the waterfall is right beside it here
	area, light := 0., 0.
	for _, n := range storyLook.parts[:6] {
		w := parts[n]
		if w == nil {
			continue
		}
		shine := make([]float64, len(w.mat))
		for i, x := range w.mat {
			if shine[i] = 1; tex[x] != nil {
				s := 0
				for p := tex[x].p; len(p) >= 4; p = p[4:] {
					s += int(max(p[0], p[1], p[2]))
				}
				shine[i] = float64(s) / float64(len(tex[x].p)/4) / 128
			}
		}
		o := &m1Part{mat: w.mat}
		at := map[[2]int]int{}
		stars := lv.of("jungle") && n == "YonIgnore"
		if stars {
			night.mat = w.mat
		}
		for _, t := range w.tri {
			k, far := pl.near(w.p[t[0]])
			dome := stars && slices.Contains(storyNight, w.mat[t[3]])
			if far >= 20000 && !dome || !pl.areas[k].used {
				continue
			}
			if dome {
				b := len(night.p)
				for _, i := range t[:3] {
					night.p, night.uv, night.c = append(night.p, pl.shift(w.p[i], k)), append(night.uv, w.uv[i]), append(night.c, w.c[i])
				}
				night.tri = append(night.tri, [4]int{b, b + 1, b + 2, t[3]})
				continue
			}
			q := t
			for j, i := range t[:3] {
				n, ok := at[[2]int{i, k}]
				if !ok {
					n = len(o.p)
					at[[2]int{i, k}] = n
					o.p, o.uv, o.c = append(o.p, pl.shift(w.p[i], k)), append(o.uv, w.uv[i]), append(o.c, w.c[i])
				}
				q[j] = n
			}
			o.tri = append(o.tri, q)
			a, c := w.p[t[1]].sub(w.p[t[0]]).cross(w.p[t[2]].sub(w.p[t[0]])).length(), w.c[t[0]]
			area, light = area+a, light+a*float64(max(c[0], c[1], c[2]))*shine[t[3]]
		}
		src.parts[n] = o
	}
	src.parts["Gates"], tex["mad1_gate"] = rings, storyStripes()
	look := storyLook
	light /= max(area, 1)
	if lv.of("coming") { // its first cave is black otherwise
		look.lift = 26
	}
	note("light %.0f -> bright %.2f", light, look.bright)
	if sky != nil && len(sky.tri) > 0 {
		v, ix := storyDome(1250)
		dn.mesh("sky", map[int]gTex{0: {"sky", storySky(sky, tex)}}, v, ix)
	}
	if shuffle {
		lines = append(lines, dn.shuffleKit(raw, tex, act)...)
		lines = append(lines, shuffleLines(acts, col, func(p vec3) vec3 {
			k, _ := pl.near(p)
			return pl.shift(p, k).scale(golfScale)
		})...)
	}
	before := len(dn.slots["solid"]) + len(dn.slots["alpha"]) + len(dn.slots["blend"])
	all, meters := []gArea{{-1e9, 1e9, -1e9, 1e9}}, func(_ int, p vec3) vec3 { return p.scale(golfScale) }
	drawn := dn.fill(src, all, look, meters)
	if len(night.tri) > 0 {
		lo, hi := night.p[0], night.p[0]
		for _, p := range night.p {
			lo, hi = vmin(lo, p), vmax(hi, p)
		}
		mid, half := lo.add(hi).scale(golfScale/2), hi.sub(lo).scale(golfScale*storyNightIn/2)
		first := len(dn.made)
		dn.single = true
		drawn += dn.fill(&golfSource{parts: map[string]*m1Part{"YonIgnore": night}, tex: tex}, all, look, meters)
		for _, m := range dn.made[first:] {
			lines = append(lines, fmt.Sprintf("H %.1f %.1f %.1f %.1f %.1f %.1f %d %d", mid[0]-half[0], mid[1]-half[1], mid[2]-half[2], mid[0]+half[0], mid[1]+half[1], mid[2]+half[2], m[0], m[1]/3))
		}
	}
	note("drawn %d triangles in %d meshes; hidden %d; left %d %d %d, %d pictures", drawn, before-len(dn.slots["solid"])-len(dn.slots["alpha"])-len(dn.slots["blend"]), hidden,
		len(dn.slots["blend"]), len(dn.slots["alpha"]), len(dn.slots["solid"]), len(dn.free))
	if lv.key == "rave" || lv.play() { // where the machine's units are (native_mad1play.h); a V line = the first game's scripts run here
		for _, k := range areas {
			o, a := pl.shift(vec3{}, k).scale(golfScale), pl.areas[k]
			l := fmt.Sprintf("V %.5f %.5f %.5f %.5f", o[0], o[1], o[2], golfScale)
			if lv.key != "rave" {
				l += fmt.Sprintf(" %.0f %.0f %.0f %.0f %.0f %.0f", a.lo[0], a.lo[1], a.lo[2], a.hi[0], a.hi[1], a.hi[2])
			} else if k != areas[0] {
				continue
			}
			lines = append(lines, l)
		}
	}
	return dn.finish(), lines, notes, nil
}

func mapKeys[K comparable, V any](m map[K]V) func(func(K) bool) {
	return func(yield func(K) bool) {
		for k := range m {
			if !yield(k) {
				return
			}
		}
	}
}

// ---- files ----

// storyDir holds a folder for every level that is made; the runtime goes from one to its neighbour at the end of a level and writes the name of
// the one it is in to the file "now".
func storyDir() string { return filepath.Join(stateDir(), "first-game-level") }

func storyLevelDir(key string) string { return filepath.Join(storyDir(), key) }

// makeStory writes Waterhole.bld and Waterhole.area into dir; donor = Waterhole.bld as the game gets it (with the patches).
func makeStory(stream, donor, dir string, lv storyLevel) (string, error) {
	raw, err := os.ReadFile(stream)
	if err != nil {
		return "", err
	}
	arc, err := iga.Open(donor)
	if err != nil {
		return "", err
	}
	var level bytes.Buffer
	name := ""
	for i, e := range arc.Entries {
		if strings.EqualFold(filepath.Base(e.Name), "level.bld") {
			if name, err = e.Name, arc.ExtractFile(i, &level); err != nil {
				break
			}
		}
	}
	arc.Close()
	if err == nil && name == "" {
		err = errors.New("no level in it")
	}
	if err != nil {
		return "", fmt.Errorf("%s: %w", donor, err)
	}
	b, lines, notes, err := convertStory(raw, level.Bytes(), lv)
	if err != nil {
		return "", err
	}
	tmp := dir + ".new"
	os.RemoveAll(tmp)
	if err := os.MkdirAll(tmp, 0o755); err != nil {
		return "", err
	}
	defer os.RemoveAll(tmp)
	if err := iga.RepackFromArchive(donor, filepath.Join(tmp, "Waterhole.bld"), map[string][]byte{name: b}); err != nil {
		return "", err
	}
	if err := os.WriteFile(filepath.Join(tmp, "Waterhole.area"), []byte(strings.Join(lines, "\n")+"\n"), 0o644); err != nil {
		return "", err
	}
	if lv.key == "rave" || lv.play() {
		n, err := writeKit(raw, stream, tmp)
		if err != nil {
			return "", err
		}
		notes += n
	}
	if lv.key == "shuffle" {
		clips, err := mad1ClipFile(filepath.Dir(stream), shuffleClips())
		if err != nil {
			return "", err
		}
		hud, err := shuffleHUD(m1Textures(raw))
		if err != nil {
			return "", err
		}
		music, _ := os.ReadFile(filepath.Join(filepath.Dir(filepath.Dir(stream)), "Streams", "Music", "shuffleAudioStreamMU.rws")) // plays without it too
		speech, _ := os.ReadFile(mad1File(filepath.Join(filepath.Dir(filepath.Dir(stream)), "Streams", "US"), "shuffleAudioStreamUS.rws"))
		if kit, err := shuffleRiderKit(raw); err != nil { // the four friends play without the others too
			notes += fmt.Sprintf("no riders of the first game: %v\n", err)
		} else if err := os.WriteFile(filepath.Join(tmp, "Waterhole.riders"), kit, 0o644); err != nil {
			return "", err
		}
		if snd, err := shuffleSounds(raw, music, speech); err != nil {
			notes += fmt.Sprintf("no sounds: %v\n", err)
		} else if err := os.WriteFile(filepath.Join(tmp, "Waterhole.snd"), snd, 0o644); err != nil {
			return "", err
		}
		if err := errors.Join(os.WriteFile(filepath.Join(tmp, "Waterhole.anim"), clips, 0o644), os.WriteFile(filepath.Join(tmp, "Waterhole.hud"), hud, 0o644)); err != nil {
			return "", err
		}
	}
	if err := os.RemoveAll(dir); err != nil {
		return "", err
	}
	return notes, os.Rename(tmp, dir)
}

// story is the chosen level, nil = the usual game.
func (c Config) story() *storyLevel {
	if l := storyOf(c.Story); l == nil || l.mini() || c.FirstGame == "" || c.Variant != 1 || c.demo {
		return nil
	}
	return storyOf(c.Story)
}

func (c Config) storyReady() bool {
	return c.story() != nil && exists(filepath.Join(storyLevelDir(c.Story), golfStamp))
}

// makeStoryLevel makes one level when it is missing or made from other files.
func makeStoryLevel(root string, c Config, lv *storyLevel, say func(string)) error {
	return makeStoryIn(storyLevelDir(lv.key), root, c, lv, say)
}

// shuffleDir: the shuffleboard is not one of the story levels, it has an entry in the minigame menu (native_mad1level.h).
func shuffleDir() string { return filepath.Join(stateDir(), "first-game-shuffle") }

func prepareShuffle(root string, c Config, say func(string)) error {
	if c.demo || c.Variant != 1 {
		return nil
	}
	if !c.miniOn() {
		return os.RemoveAll(shuffleDir())
	}
	return makeStoryIn(shuffleDir(), root, c, storyOf("shuffle"), say)
}

// Lemur Rave, the same way; played by the first game's own scripts (native_mad1play.h).
func raveDir() string { return filepath.Join(stateDir(), "first-game-rave") }

func prepareRave(root string, c Config, say func(string)) error {
	if c.demo || c.Variant != 1 {
		return nil
	}
	if !c.miniOn() {
		return os.RemoveAll(raveDir())
	}
	return makeStoryIn(raveDir(), root, c, storyOf("rave"), say)
}

func makeStoryIn(dir, root string, c Config, lv *storyLevel, say func(string)) error {
	stream, donor := mad1File(mad1Levels(c.FirstGame), lv.stream+".stream"), filepath.Join(overrideDir(root, c), filepath.FromSlash(storyBase))
	if !exists(donor) {
		donor = filepath.Join(findGameDir(root, c), filepath.FromSlash(storyBase))
	}
	version, from := fmt.Sprintln("version", storyVersion+storyNewer[lv.key], lv.key), []string{stream, donor}
	if lv.key == "rave" { // with this game's songs (rave.go), where they are there
		if bld, arc := raveFiles(findGameDir(root, c)); existsArchive(bld) && existsArchive(arc) {
			version, from = version+"songs 1\n", append(from, bld, arc)
		}
	}
	stamp, ok, err := madeFrom(dir, version, from...)
	if ok || err != nil {
		return err
	}
	say("Making " + lv.name + " from the first game ...")
	if err := os.MkdirAll(filepath.Dir(dir), 0o755); err != nil {
		return err
	}
	if _, err := makeStory(stream, donor, dir, *lv); err != nil {
		return err
	}
	if len(from) > 2 {
		if err := addSongs(stream, findGameDir(root, c), filepath.Join(dir, "Waterhole.kit")); err != nil { // the rave plays without them
			say("Mad2's songs are not in " + lv.name + ": " + err.Error())
		}
	}
	return os.WriteFile(filepath.Join(dir, golfStamp), []byte(stamp), 0o644)
}

// storyKeepOnly removes the levels that are not in keep (and what older versions left): each one is 80 MB.
func storyKeepOnly(keep ...string) error {
	list, _ := os.ReadDir(storyDir())
	for _, e := range list {
		if !slices.Contains(keep, e.Name()) {
			if err := os.RemoveAll(filepath.Join(storyDir(), e.Name())); err != nil {
				return err
			}
		}
	}
	return nil
}

// prepareStory makes the chosen level and the one its end leads to.
func prepareStory(root string, c Config, say func(string)) error {
	if c.demo || c.Variant != 1 {
		return nil
	}
	lv := c.story()
	if lv == nil {
		return os.RemoveAll(storyDir())
	}
	keep, later := []string{lv.key}, make(chan error, 1)
	if next := storyNext(lv.key); next != nil {
		keep = append(keep, next.key)
		go func() { later <- makeStoryLevel(root, c, next, func(string) {}) }()
	} else {
		later <- nil
	}
	err := makeStoryLevel(root, c, lv, say)
	if err2 := <-later; err == nil && err2 != nil { // the level can be played without it
		say("The level after " + lv.name + " not made: " + err2.Error())
	}
	return errors.Join(err, storyKeepOnly(keep...))
}

// followStory runs while the game does: it always has the level after the one that is being played ready.
func followStory(root string, c Config, over <-chan struct{}) {
	if !c.storyReady() {
		return
	}
	tick := time.NewTicker(2 * time.Second)
	defer tick.Stop()
	done := c.Story
	for {
		select {
		case <-over:
			return
		case <-tick.C:
		}
		b, _ := os.ReadFile(filepath.Join(storyDir(), "now"))
		at := storyOf(strings.TrimSpace(string(b)))
		if at == nil || at.key == done {
			continue
		}
		done = at.key
		keep := []string{c.Story, at.key, "now"}
		if first := storyNext(c.Story); first != nil {
			keep = append(keep, first.key)
		}
		next := storyNext(at.key)
		if next != nil {
			keep = append(keep, next.key)
		}
		storyKeepOnly(keep...)
		if next != nil {
			makeStoryLevel(root, c, next, func(string) {}) // without it the end of the level leads nowhere
		}
	}
}

// evenLight: the first game's worlds are not lit, their colors have the light in them (picture * color * 2 is what one sees). The first light of the
// materials becomes white and the same from all sides, adding up to 1; about half of it is missing in a shadow.
func evenLight(l *gLevel, d []byte) {
	at := map[int]string{}
	for q := range l.fix6 {
		if a := l.ptr(q); a != 0 && (l.class(a) == "igVec3fValue" || l.class(a) == "igFloatValue") {
			for z := q - 12; z <= q+12; z += 4 {
				if l.fix4[z] && l.word(z) < len(l.str) && l.str[l.word(z)] != "" {
					at[a] = l.str[l.word(z)]
				}
			}
		}
	}
	for _, a := range l.find("igShaderConstantVector") { // every material has its own idea of light
		if l.name(a) == "TFBMulti.psp_normalMapFactors" {
			pf32(d, a+0x20, 0)
			pf32(d, a+0x24, 1)
		}
	}
	want := map[string]float64{"ambientLevel": 0, "contrast": 1, "lightColor": .72, "fillColor": .72, "fillAngle": 1, "ambientColor": .28}
	done := map[string]bool{}
	for _, a := range slices.Sorted(mapKeys(at)) { // the first of each name; later ones are other lights
		if v, ok := want[at[a]]; ok && !done[at[a]] {
			done[at[a]] = true
			for k := range map[string]int{"igFloatValue": 1, "igVec3fValue": 3}[l.class(a)] {
				pf32(d, a+8+4*k, v)
			}
		}
	}
	if len(done) != len(want) {
		golfFail("the light of the materials was not found")
	}
}
