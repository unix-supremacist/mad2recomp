package main

import (
	"fmt"
	"math"
	"strings"
)

// Solid figures of the first game that never leave their place, as part of the level's ground: Madagascar 2's animals bump into them and stand on them.
// Each gets its faces for every pose that counts, all of them at their real places (the search tree is made for these). The game shows the set that fits and moves the
// others far down (source/runtime/native_mad1solid.h).

type storySolid struct {
	model string // as in the level
	poses []storyPose
}

// storyPose: the faces while animation number `clip` runs (-1: any that has no set of its own); anim = the file whose first moment is the pose ("" = as it was built, "-" = none: nothing there).
type storyPose struct {
	clip int
	anim string
}

var storySolids = []storySolid{
	{"bridge_kickable.dff", []storyPose{{-1, "bridge_kickable_idle.anm"}, {11, "-"}, {12, "bridge_kickable_fall_idle.anm"}}}, // Save the Lemurs: 11 = it falls
}

type solidSet struct {
	name string
	clip int
	v    []vec3 // in the first game's units
	tri  []gTri
}

// kitFaces: the points and faces of a stiff model (as kitModel wrote it), posed by the first moment of an animation (as kitAnim wrote it; nil = as it was built).
func kitFaces(m, a []byte) (v []vec3, tri []gTri) {
	nj, nm, np, nt, bones := gu32(m, 0), gu32(m, 4), gu32(m, 8), gu32(m, 12), gu32(m, 16)>>8
	if a != nil && gu32(a, 0) != bones {
		golfFail("an animation of %d joints for a model of %d", gu32(a, 0), bones)
	}
	b := make([]mad1Bone, nj)
	key := 8 + 4*bones
	for j := range b {
		o := 20 + 100*j
		b[j] = mad1Bone{mat3{gv3(m, o+4), gv3(m, o+16), gv3(m, o+28)}, gv3(m, o+40)}
		if up := int(int32(gu32(m, o))); a != nil && j < bones {
			b[j] = mad1Bone{quatMat([4]float64{gf32(a, key+4), gf32(a, key+8), gf32(a, key+12), gf32(a, key+16)}), gv3(a, key+20)}
			key += 32 * gu32(a, 8+4*j)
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
		p := gv3(m, q).mul(x.r).add(x.p)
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
	for _, s := range storySolids {
		for _, a := range acts {
			if !strings.EqualFold(a.model, s.model) || a.name == "" {
				continue
			}
			for _, p := range s.poses {
				t := solidSet{name: a.name, clip: p.clip}
				if p.anim != "-" {
					if models[s.model] == nil || p.anim != "" && anims[p.anim] == nil {
						golfFail("%s: no %s %s", a.name, s.model, p.anim)
					}
					t.v, t.tri = kitFaces(models[s.model], anims[p.anim])
					h := math.Atan2(a.m[8], a.m[10])
					w := mat3{{math.Cos(h), 0, -math.Sin(h)}, {0, 1, 0}, {math.Sin(h), 0, math.Cos(h)}}
					for i := range t.v {
						t.v[i] = t.v[i].mul(w).add(a.at())
					}
				}
				out = append(out, t)
			}
		}
	}
	return
}

// solidLines: "S first count clip name" for each set, and before them "G first" with the first three points as they stand in the file (bits), by which the game finds them.
func solidLines(sets []solidSet, first int, v []vec3, move vec3) (out []string) {
	for _, s := range sets {
		if out == nil && len(s.v) > 2 {
			l := fmt.Sprintf("G %d", first)
			for i := range 9 {
				l += fmt.Sprintf(" %08x", math.Float32bits(float32(v[first+i/3][i%3]-move[i%3])))
			}
			out = append(out, l)
		}
		out = append(out, fmt.Sprintf("S %d %d %d %s", first, len(s.v), s.clip, s.name))
		first += len(s.v)
	}
	return
}
