package main

import (
	"fmt"
	"math"
	"slices"
	"strings"
)

// The ways through a level of the first game: its teleporters (Teleporter.AI and its relatives: "teleporters work in pairs that share the same
// ID") and the place where the level ends.

type storyDoor struct {
	name     string
	area     int  // of storyPlaces
	at, side vec3 // middle of the threshold (meters), direction of the width
	h, w, l  float64
	out      vec3 // where somebody stands who comes out here
	to       int  // the door at the other end, -1 = only a way out
	both     bool // there and back
}

// pairs the ID does not tell
var storyPairs = [][3]string{{"escape", "teleporter_00", "teleporter_01"}}

// storyWays: ways in one direction (level, from, to), where the first game moved the player on with a scene. The yellow rings stay there: in case a
// place cannot be reached without the story's machines.
var storyWays = [][3]string{
	{"lemurs", "AlexArea_Exit", "Checkpoint_CaveAscent"}, {"lemurs", "EndofClimb_Teleport_1", "WindCave_EndBarrier1_Begin"}, {"lemurs", "WindCave_EndBarrier3_Teleport", "Checkpoint_Escort"},
	{"mutiny", "Transition Point to Crew Area", "Bathroom Controls"}, {"mutiny", "Transition to the Bridge", "Guard_Bridge_00"},
	{"street", "Alex_Checkpoint_04", "Gloria_Checkpoint_01"},
	{"rescue", "Forest_Webwall_01", "Checkpoint_03_Fruitgame"}, {"rescue", "slide1_finishline", "Checkpoint_05_spiderpit_1"},
	{"battle", "ArenaEndCutscene", "Checkpoint_Throne"},
}

// storyEnds: where a level is over, the first one that has ground. Found as the places of the scripts that set "Next Level Auto Load" or, where
// that is a cutscene far away, the last checkpoint. Final Battle has none: it is the last one.
var storyEnds = map[string][]string{
	"kingofny": {"PenguinSegmentend", "Marty_Checkpoint05"},
	"escape":   {"end_of_level", "Checkpoint_10_zoo_exit"},
	"street":   {"Melman_Checkpoint_35", "Melman_Checkpoint_34"},
	"mutiny":   {"CS_End_Of_Level", "ZooHunter_bridge"},
	"jungle":   {"CHeckpoint_Waterfall"},
	"lemurs":   {"EndCSPlacer", "Escort_Convoy"},
	"banquet":  {"Banquet_EndCS"},
	"coming2":  {"Teleport_To Crazy Alex Section"},
	"coming":   {"Crazy Alex Finish Line", "Checkpoint - Crazy Alex 4"},
	"beach":    {"Crockie_Checkpoint", "Race_Checkpoint_FinishLine"},
	"rescue":   {"croc_End_detector", "Checkpoint_13_CrocSlide_7XXX", "Checkpoint_12_CrocSlide_6XXX", "Checkpoint_11_CrocSlide_5"},
}

// storyNext is the level that follows in the story, nil = none.
func storyNext(key string) *storyLevel {
	for i := range storyLevels {
		if storyLevels[i].key == key && i+1 < len(storyLevels) && !storyLevels[i+1].mini() && !storyLevels[i].mini() && storyLevels[i+1].play() == storyLevels[i].play() {
			return &storyLevels[i+1]
		}
	}
	return nil
}

// storyDoors finds the teleporters whose two ends both lie on ground of this level.
func storyDoors(key string, acts []m1Actor, g *storyGround, place func(vec3, float64) (int, vec3, float64, bool), note func(string, ...any)) (doors []storyDoor) {
	type end struct {
		storyDoor
		id int
	}
	var ends []end
	seen := map[string]bool{}
	for _, a := range acts {
		way := slices.ContainsFunc(storyWays, func(w [3]string) bool { return w[0] == key && (w[1] == a.name || w[2] == a.name) })
		if !way && !(strings.Contains(strings.ToLower(a.name), "teleport") && !strings.Contains(a.name, "CS_") || strings.HasPrefix(a.name, "UppercavePort")) || seen[a.name] {
			continue
		}
		if len(a.set) < 0xdc { // a mark without settings
			a.set = make([]byte, 0xdc)
		}
		e := end{storyDoor{name: a.name, to: -1}, gu32(a.set, 0xd8)}
		if way {
			e.id = 0
		}
		e.h, e.w, e.l = gf32(a.set, 0x9c)*12*golfScale, gf32(a.set, 0xa0)*12*golfScale, gf32(a.set, 0xa4)*12*golfScale
		if way { // the size there is the reach of a scene, not of a doorway
			e.h, e.w, e.l = 3, min(max(e.w, 2.4), 5), min(max(e.l, 2.4), 5)
		}
		k, q, h, ok := place(a.at(), 12)
		if !ok {
			note("door %s: no ground", a.name)
			continue
		}
		seen[a.name] = true
		e.area, e.at, e.side = k, vec3{q[0], h, q[2]}, vec3{a.m[0], 0, a.m[2]}
		if n := e.side.length(); n > .1 {
			e.side = e.side.scale(1 / n)
		} else {
			e.side = vec3{1, 0, 0}
		}
		e.out = g.before(e.storyDoor)
		ends = append(ends, e)
	}
	used := map[int]bool{}
	link := func(i, j int) {
		used[i], used[j] = true, true
		a, b := ends[i].storyDoor, ends[j].storyDoor
		a.to, b.to, a.both, b.both = len(doors)+1, len(doors), true, true
		doors = append(doors, a, b)
	}
	for i := range ends {
		for j := i + 1; j < len(ends); j++ {
			if used[i] || used[j] {
				continue
			}
			pair := ends[i].id == ends[j].id && ends[i].id > 0 && ends[i].id != 0xffffffff
			for _, p := range storyPairs {
				pair = pair || p[0] == key && (p[1] == ends[i].name && p[2] == ends[j].name || p[2] == ends[i].name && p[1] == ends[j].name)
			}
			if pair {
				link(i, j)
			}
		}
	}
	for _, w := range storyWays {
		i, j := slices.IndexFunc(ends, func(e end) bool { return e.name == w[1] }), slices.IndexFunc(ends, func(e end) bool { return e.name == w[2] })
		if w[0] == key && i >= 0 && j >= 0 {
			used[i], used[j] = true, true
			a := ends[i].storyDoor
			a.to = len(doors) + 1
			doors = append(doors, a, ends[j].storyDoor)
		}
	}
	for i, e := range ends {
		if !used[i] {
			note("door %s (%d): no other end", e.name, e.id)
		}
	}
	return
}

// before is the place in front of a doorway where somebody comes out: outside its box, on the side with more room.
func (g *storyGround) before(o storyDoor) vec3 {
	best, room := o.at, -1.
	for _, turn := range []float64{0, .5, -.5} {
		for _, side := range []float64{1, -1} {
			s, c := math.Sincos(turn)
			n := vec3{(-o.side[2]*c + o.side[0]*s) * side, 0, (o.side[0]*c + o.side[2]*s) * side}
			for d := max(o.l, .3)/2 + 1; d < max(o.l, .3)/2+4; d += .75 {
				q := o.at.add(n.scale(d))
				h, ok := g.floor(q, 1.2, 2.5)
				if !ok {
					continue
				}
				q[1] = h
				if g.blocked(o.at.add(vec3{0, 1.2, 0}), q.add(vec3{0, 1.2, 0})) || g.blocked(q.add(vec3{0, .3, 0}), q.add(vec3{0, 2.2, 0})) {
					continue
				}
				r := 0.
				for r < 8 && !g.blocked(q.add(vec3{0, 1, 0}), q.add(vec3{0, 1, 0}).add(n.scale(r+1))) {
					if _, ok := g.floor(q.add(n.scale(r+1)), 1.5, 3); !ok {
						break
					}
					r++
				}
				if r-math.Abs(turn) > room {
					best, room = q, r-math.Abs(turn)
				}
				break
			}
		}
	}
	if room < 0 {
		if s, ok := g.beside(o.at, max(1, min(o.w, o.l)/2+.6), 8); ok {
			return s
		}
	}
	return best
}

// line is a door for native_mad1level.h: box (middle of the threshold, width direction, height, half width, half length), way out, area there.
func (o storyDoor) line(doors []storyDoor, area int) string {
	t := doors[o.to].out
	return fmt.Sprintf("D %.2f %.2f %.2f %.3f %.3f %.2f %.2f %.2f %.2f %.2f %.2f %d", o.at[0], o.at[1], o.at[2], o.side[0], o.side[2],
		max(o.h, 2), max(o.w, .3)/2, max(o.l, .3)/2, t[0], t[1], t[2], area)
}

// storyGroups joins areas that doors connect: the number of the group of each of the n areas, and how many there are.
func storyGroups(n int, join [][2]int) (of []int, count int) {
	of = make([]int, n)
	for i := range of {
		of[i] = i
	}
	for range n {
		for _, j := range join {
			m := min(of[j[0]], of[j[1]])
			of[j[0]], of[j[1]] = m, m
		}
	}
	num := map[int]int{}
	for i, r := range of {
		if _, ok := num[r]; !ok {
			num[r] = len(num)
		}
		of[i] = num[r]
	}
	return of, len(num)
}
