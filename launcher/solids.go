package main

import (
	"fmt"
	"maps"
	"math"
	"slices"
	"strings"
)

// Solid figures of the first game that stay in their place, as part of the level's ground: Madagascar 2's animals bump into them and stand on them.
// Each gets its faces for every pose its animations hold, all of them at their real places (the search tree is made for these). The game shows the set that fits and moves the
// others far down (source/runtime/native_mad1solid.h).
//
// The figure's settings decide, as in the original: bit 0 = solid (scripts switch it), bit 9 = with the faces of its model instead of its box.

const (
	solidBit   = 1
	solidWalls = 4 // walls stop it
	solidFaces = 0x200
	solidEnd   = 1000 // added to an animation's number: the pose it ends with
	solidMost  = 1500 // triangles
)

type solidSet struct {
	name string
	clip int    // number of the animation (+ solidEnd), -1: any that has no set of its own
	v    []vec3 // in the first game's units; none: nothing is there
	tri  []gTri
	same int // the same faces as in the set so many before this one
}

// kitFaces: the points and faces of a model (as kitModel wrote it), posed by the first or the last moment of an animation (as kitAnim wrote it; nil = as it was built, the only one for a model with a skin).
func kitFaces(m, a []byte, last bool) (v []vec3, tri []gTri) {
	nj, nm, np, nt, bones, skin := gu32(m, 0), gu32(m, 4), gu32(m, 8), gu32(m, 12), gu32(m, 16)>>8, gu32(m, 16)&1 != 0
	if a != nil && (gu32(a, 0) != bones || skin) {
		a = nil
	}
	b := make([]mad1Bone, nj)
	key := 8 + 4*bones
	for j := range b {
		o := 20 + 100*j
		b[j] = mad1Bone{mat3{gv3(m, o+4), gv3(m, o+16), gv3(m, o+28)}, gv3(m, o+40)}
		if up := int(int32(gu32(m, o))); a != nil && j < bones {
			n := gu32(a, 8+4*j)
			q := key
			if key += 32 * n; last {
				q = key - 32
			}
			b[j] = mad1Bone{quatMat([4]float64{gf32(a, q+4), gf32(a, q+8), gf32(a, q+12), gf32(a, q+16)}), gv3(a, q+20)}
			if up >= 0 {
				b[j] = mad1Bone{b[j].r.mul(b[up].r), b[j].p.mul(b[up].r).add(b[up].p)}
			}
		}
	}
	o := 20 + 100*nj + 44*nm
	num, at := map[[3]int]int{}, make([]int, np) // equal corners become one
	for i := range at {
		q := o + 56*i
		x := b[m[q+36]]
		p := gv3(m, q)
		if !skin {
			p = p.mul(x.r).add(x.p)
		}
		k := [3]int{int(math.Round(p[0] * 50)), int(math.Round(p[1] * 50)), int(math.Round(p[2] * 50))}
		n, ok := num[k]
		if !ok {
			n = len(v)
			num[k], v = n, append(v, p)
		}
		at[i] = n
	}
	for i := range nt {
		q := o + 56*np + 6*i
		if t := (gTri{at[gu16(m, q)], at[gu16(m, q+2)], at[gu16(m, q+4)]}); t[0] != t[1] && t[1] != t[2] && t[0] != t[2] {
			tri = append(tri, t)
		}
	}
	return
}

// solidMoves: how far the points of a stiff model get from where they are at the start of an animation, at most and at its end (in the first game's units).
func solidMoves(m, a []byte) (most, end float64) {
	if gu32(a, 0) != gu32(m, 16)>>8 {
		return
	}
	n, key := gu32(a, 0), 8+4*gu32(a, 0)
	for j := range n {
		c := gu32(a, 8+4*j)
		way := func(i int) float64 {
			p, q := key, key+32*i
			turn := 0.
			for k := 4; k < 20; k += 4 {
				turn += gf32(a, p+k) * gf32(a, q+k)
			}
			return gv3(a, q+20).sub(gv3(a, p+20)).length() + 100*math.Acos(math.Min(1, math.Abs(turn)))
		}
		for i := range c {
			most = math.Max(most, way(i))
		}
		end = math.Max(end, way(c-1))
		key += 32 * c
	}
	return
}

// solidBox: the box of a figure's settings: middle, then half its size, in its own directions; feet there, units here.
func solidBox(set []byte) (v []vec3, tri []gTri) {
	f := func(o int) float64 { return gf32(set, 0x40+o) }
	c, h := vec3{f(0x68) * 12, f(0x70) * 12, f(0x6c) * 12}, vec3{f(0x60) * 6, f(0x5c) * 6, f(0x64) * 6}
	if h[0] <= 0 || h[1] <= 0 || h[2] <= 0 {
		return
	}
	for i := range 8 {
		p := c
		for k := range 3 {
			p[k] += h[k] * float64(i>>k&1*2-1)
		}
		v = append(v, p)
	}
	return v, []gTri{{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}}
}

func solidAlike(a, b []vec3) bool {
	if len(a) != len(b) {
		return false
	}
	for i := range a {
		if a[i].sub(b[i]).length() > 6 {
			return false
		}
	}
	return true
}

// solidSets finds these figures in a level.
func solidSets(raw []byte, acts []m1Actor) (out []solidSet) {
	models, anims := map[string][]byte{}, map[string][]byte{}
	as, _ := m1Assets(raw)
	for _, x := range as {
		n := strings.ToLower(x.name)
		if x.kind == "rwID_CLUMP" && models[n] == nil {
			models[n], _ = kitModel(x.data)
		}
		if x.kind == "rwID_HANIMANIMATION" && anims[n] == nil {
			anims[n], _ = kitAnim(x.data)
		}
	}
	for _, a := range acts {
		if a.name == "" || len(a.set) < 0x10c {
			continue
		}
		flags, m := gu32(a.set, 4), models[strings.ToLower(a.model)]
		faces := flags&solidFaces != 0 && m != nil && gu32(m, 12) <= solidMost
		if m == nil || strings.HasSuffix(a.name, " Actor") || !faces && (flags&solidBit == 0 || gu32(m, 16)&1 != 0) {
			continue // the players; figures with a skin walk about; those without a model are only for the scripts
		}
		if flags&solidWalls != 0 && !faces || strings.EqualFold(a.model, "tank.dff") || strings.HasPrefix(a.name, "mini_") {
			continue // made to be moved: garbage to kick, tanks, the arcade machine's own figures
		}
		h := math.Atan2(a.m[8], a.m[10])
		w := mat3{{math.Cos(h), 0, -math.Sin(h)}, {0, 1, 0}, {math.Sin(h), 0, math.Cos(h)}}
		from := len(out)
		add := func(clip int, v []vec3, tri []gTri) {
			t := solidSet{name: a.name, clip: clip, tri: tri}
			for _, p := range v {
				t.v = append(t.v, p.mul(w).add(a.at()))
			}
			for i := from; i < len(out); i++ {
				if len(t.v) > 0 && solidAlike(t.v, out[i].v) {
					t.v, t.tri, t.same = nil, nil, len(out)-i
					break
				}
			}
			out = append(out, t)
		}
		if !faces {
			if v, tri := solidBox(a.set); v != nil {
				add(-1, v, tri)
			}
			continue
		}
		v, tri := kitFaces(m, anims[strings.ToLower(a.clips[0])], false)
		add(-1, v, tri)
		if gu32(m, 16)&1 != 0 {
			continue
		}
		for _, k := range slices.Sorted(maps.Keys(a.clips)) {
			c := anims[strings.ToLower(a.clips[k])]
			if c == nil || gu32(c, 0) != gu32(m, 16)>>8 {
				continue
			}
			if most, end := solidMoves(m, c); most > 15 && end > 15 { // it goes somewhere: nothing is in the way until it is there
				add(k, nil, nil)
				v, tri := kitFaces(m, c, true)
				add(solidEnd+k, v, tri)
			} else {
				v, tri := kitFaces(m, c, false)
				add(k, v, tri)
			}
		}
	}
	return
}

// solidLines: "S first count clip name" for each set, and before them "G first" with the first three points as they stand in the file (bits), by which the game finds them.
func solidLines(sets []solidSet, first int, v []vec3, move vec3) (out []string) {
	if len(sets) == 0 || first+2 >= len(v) {
		return
	}
	l := fmt.Sprintf("G %d", first)
	for i := range 9 {
		l += fmt.Sprintf(" %08x", math.Float32bits(float32(v[first+i/3][i%3]-move[i%3])))
	}
	out = append(out, l)
	at := make([][2]int, len(sets))
	for i, s := range sets {
		if at[i] = [2]int{first, len(s.v)}; s.same > 0 {
			at[i] = at[i-s.same]
		}
		out = append(out, fmt.Sprintf("S %d %d %d %s", at[i][0], at[i][1], s.clip, s.name))
		first += len(s.v)
	}
	return
}
