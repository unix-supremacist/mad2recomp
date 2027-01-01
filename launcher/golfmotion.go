package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"slices"
	"strings"
)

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
