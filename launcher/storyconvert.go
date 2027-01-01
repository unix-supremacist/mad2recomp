package main

import (
	"cmp"
	"fmt"
	"math"
	"regexp"
	"slices"
	"strconv"
	"strings"
)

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
	if host := act["Coin_Simple_S_0"]; lv.play() && host != 0 { // the friends in the scenes: doubles, figures 0 to 7 (storyFriends in shuffle.go, mp_friends in native_mad1play.h)
		for k, f := range storyFriends {
			if a, m := act[f.actor], act[f.model]; a != 0 && m != 0 {
				pu32(d, a+0x144, l.word(m+0x144))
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
