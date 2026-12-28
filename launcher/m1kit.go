package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

// The kit of a first-game level for the script machine in the runtime (source/runtime/native_mad1vm.h, native_mad1kit.h): what its scripts show and play.
// Two files next to Waterhole.bld: Waterhole.stream = the level's objects and scripts as they are (the big files in it emptied), Waterhole.kit = models with their
// joints, animations, pictures, fonts, texts, sounds. Kit: "M1KT", version, then parts of {tag [4], size u32, name [48], data}, numbers little endian.

const kitVersion = 1

type m1Asset struct {
	name, kind string
	guid       []byte
	data       []byte
}

// m1Assets: the files in a .stream; strip = the stream without the contents of everything that is not a script.
func m1Assets(d []byte) (out []m1Asset, strip []byte) {
	for o := 0; o+12 <= len(d); {
		t, n := gu32(d, o), gu32(d, o+4)
		if o+12+n > len(d) {
			break
		}
		b, head := d[o+12:o+12+n], d[o:o+12]
		o += 12 + n
		if t != 0x716 {
			strip = append(append(strip, head...), b...)
			continue
		}
		h, a := gu32(b, 0), gu32(b, 4)
		if h+8 > n || a+32 > h {
			continue
		}
		x := m1Asset{cString(b[8 : 8+a]), cString(b[28+a : 8+h]), b[8+a : 24+a], b[8+h:]}
		if k := gu32(b, 4+h); k <= len(x.data) {
			x.data = x.data[:k]
		}
		out = append(out, x)
		if x.kind == "SCRIPT" {
			strip = append(append(strip, head...), b...)
			continue
		}
		s := binary.LittleEndian.AppendUint32(nil, uint32(t))
		s = binary.LittleEndian.AppendUint32(s, uint32(8+h))
		s = append(append(s, head[8:12]...), b[:4+h]...)
		strip = append(append(strip, s...), 0, 0, 0, 0)
	}
	return
}

type kitWriter struct{ bytes.Buffer }

func (w *kitWriter) part(tag, name string, data []byte) {
	var n [48]byte
	copy(n[:47], name)
	w.WriteString(tag)
	_ = binary.Write(w, binary.LittleEndian, uint32(len(data)))
	w.Write(n[:])
	w.Write(data)
}
func le32(b []byte, v ...int) []byte {
	for _, x := range v {
		b = binary.LittleEndian.AppendUint32(b, uint32(x))
	}
	return b
}
func lef(b []byte, v ...float64) []byte {
	for _, x := range v {
		b = binary.LittleEndian.AppendUint32(b, math.Float32bits(float32(x)))
	}
	return b
}

// kitModel: joints, points with up to four joints each, triangles sorted by material. A stiff model gets its frames as joints of one weight: those of its joint list come first and in
// the list's order (an animation has one track for each of them), then the ones without a number that carry something (mostly the topmost frame).
func kitModel(b []byte) (out []byte, err error) {
	defer golfCatch(&err)
	at := 0
	for at+36 < len(b) && (gu32(b, at) != 0x10 || gu32(b, at+12) != 1 || at+12+gu32(b, at+4) > len(b)) {
		at++
	}
	if at+36 >= len(b) {
		golfFail("no model")
	}
	a, z := at+12, at+12+gu32(b, at+4)
	var joints []mad1Bone // in the model
	var parent []int
	var inv [][]float64
	skel, serr := mad1Skeleton(append(make([]byte, 200), b...))
	p, q := m1kid(b, a, z, 0xE)
	p, _ = m1kid(b, p, q, 1)
	var frames []mad1Bone
	var up []int
	for k := range gu32(b, p) {
		o := p + 4 + 56*k
		f := mad1Bone{mat3{[3]float64(gv3(b, o)), [3]float64(gv3(b, o+12)), [3]float64(gv3(b, o+24))}, gv3(b, o+36)}
		u := int(int32(gu32(b, o+48)))
		if u >= 0 {
			f = mad1Bone{f.r.mul(frames[u].r), f.p.mul(frames[u].r).add(frames[u].p)}
		} else { // the topmost frame is where the game puts the figure: its own place in the file does not count (rings hung 19 feet too high)
			f = mad1Bone{r: mat3{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}
		}
		frames, up = append(frames, f), append(up, u)
	}
	type point struct {
		p, n vec3
		uv   [2]float64
		c    [4]uint8
		j    [4]uint8
		w    [4]float64
	}
	type tri struct {
		v [3]int
		m int
	}
	type mat struct {
		tex string
		col [4]uint8
	}
	type geom struct {
		pt   []point
		tr   []tri
		inv  [][]float64
		skin bool
	}
	var geo []geom
	var mats []mat
	gp, gq := m1kid(b, a, z, 0x1A)
	m1kids(b, gp, gq, func(t, p, q int) bool {
		if t != 0xF {
			return true
		}
		g := geom{}
		s, _ := m1kid(b, p, q, 1)
		fm, nt, nv := gu32(b, s), gu32(b, s+4), gu32(b, s+8)
		s += 16
		g.pt = make([]point, nv)
		if fm&0x1000000 != 0 {
			golfFail("a model in the console's own form")
		}
		for i := range g.pt {
			g.pt[i].c = [4]uint8{255, 255, 255, 255}
			if fm&8 != 0 {
				g.pt[i].c = [4]uint8(b[s+4*i:])
			}
		}
		if fm&8 != 0 {
			s += 4 * nv
		}
		sets := fm >> 16 & 255
		if sets == 0 && fm&0x80 != 0 {
			sets = 2
		} else if sets == 0 && fm&4 != 0 {
			sets = 1
		}
		for i := range g.pt {
			if sets > 0 {
				g.pt[i].uv = [2]float64{gf32(b, s+8*i), gf32(b, s+8*i+4)}
			}
		}
		s += 8 * nv * sets
		mp, mq := m1kid(b, p, q, 8)
		var own []int
		m1kids(b, mp, mq, func(t, p, q int) bool {
			if t == 7 {
				k, _ := m1kid(b, p, q, 1)
				x := mat{m1texture(b, p, q), [4]uint8(b[k+4 : k+8])}
				if fm&0x40 == 0 { // the material's color and opacity count only with this flag; an opacity of 0 is how the first game hides walls and hulls
					x.col = [4]uint8{255, 255, 255, 255}
				}
				own = append(own, len(mats))
				for i := range mats {
					if mats[i] == x {
						own[len(own)-1] = i
						return true
					}
				}
				mats = append(mats, x)
			}
			return true
		})
		for i := range nt {
			g.tr = append(g.tr, tri{[3]int{gu16(b, s+8*i+2), gu16(b, s+8*i), gu16(b, s+8*i+6)}, own[gu16(b, s+8*i+4)]})
		}
		s += 8*nt + 24
		for i := range g.pt {
			g.pt[i].p = gv3(b, s+12*i)
			if fm&0x30 == 0x30 { // 0x20: shaded; without it the stored colors are the picture
				g.pt[i].n = gv3(b, s+12*(nv+i))
			}
		}
		if ep, eq := m1kid(b, p, q, 3); eq > ep {
			if k, e := m1kid(b, ep, eq, 0x116); e > k && e-k >= 4+20*nv {
				nb, used := int(b[k]), int(b[k+1])
				w := k + 4 + used
				for _, off := range []int{w, k + 4} { // older files have no list of the used joints
					if off+20*nv+64*nb <= e {
						w = off
						break
					}
				}
				g.skin = true
				for i := range g.pt {
					copy(g.pt[i].j[:], b[w+4*i:])
					for c := range 4 {
						g.pt[i].w[c] = gf32(b, w+4*nv+16*i+4*c)
					}
				}
				m := w + 20*nv
				if (e-m)/64 < nb {
					golfFail("the joints are cut off")
				}
				step := 64
				if w == k+4 && (e-m)/nb == 68 { // the older files again; with three joints the 12 bytes at the end of the newer ones look the same
					step = 68
				}
				for j := range nb {
					o, f := m+step*j, make([]float64, 12)
					for r := range 4 {
						for c := range 3 {
							f[3*r+c] = gf32(b, o+16*r+4*c)
						}
					}
					g.inv = append(g.inv, f)
				}
			}
		}
		geo = append(geo, g)
		return true
	})
	if len(geo) > 255 {
		golfFail("too many parts")
	}
	var pts []point
	var trs []tri
	skinned, bones, jointOf := false, 0, map[int]int{}
	for _, g := range geo {
		skinned = skinned || g.skin
	}
	if skinned && serr == nil {
		joints, parent = skel.rest, skel.parent
	} else {
		skinned = false
		joints, parent = frames, up
		if serr == nil {
			joints, parent = nil, skel.parent
			for j, f := range skel.frame {
				joints, jointOf[f] = append(joints, frames[f]), j
			}
		}
		if bones = len(joints); bones > 255 {
			golfFail("too many frames")
		}
	}
	inv = make([][]float64, len(joints))
	m1kids(b, a, z, func(t, p, q int) bool {
		if t != 0x14 {
			return true
		}
		s, _ := m1kid(b, p, q, 1)
		fr, g, n := gu32(b, s), geo[gu32(b, s+4)], len(pts)
		stiff, hung := fr, mad1Bone{r: mat3{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}
		if !skinned && serr == nil {
			k := fr
			for k >= 0 {
				if _, ok := jointOf[k]; ok {
					break
				}
				k = up[k]
			}
			if k < 0 { // above all joints: stays where it is
				k = fr
				jointOf[fr] = len(joints)
				joints, parent, inv = append(joints, frames[fr]), append(parent, -1), append(inv, nil)
			}
			if stiff = jointOf[k]; k != fr {
				t := frames[k].r.t()
				hung = mad1Bone{frames[fr].r.mul(t), frames[fr].p.sub(frames[k].p).mul(t)}
			}
			if stiff > 255 {
				golfFail("too many frames")
			}
		}
		for i := range g.pt {
			x := g.pt[i]
			if !skinned {
				x.p, x.n = x.p.mul(hung.r).add(hung.p), x.n.mul(hung.r)
				x.j, x.w = [4]uint8{uint8(stiff)}, [4]float64{1}
			} else if !g.skin { // a stiff part of a model with joints: to the joint whose place is that of its frame
				best, far := 0, 1e30
				for j := range joints {
					if d := joints[j].p.sub(frames[fr].p).length(); d < far {
						best, far = j, d
					}
				}
				x.p, x.n = x.p.mul(frames[fr].r).add(frames[fr].p), x.n.mul(frames[fr].r)
				x.j, x.w = [4]uint8{uint8(best)}, [4]float64{1}
			}
			pts = append(pts, x)
		}
		if g.skin && skinned {
			for j := range g.inv {
				if j < len(inv) {
					inv[j] = g.inv[j]
				}
			}
		}
		for _, x := range g.tr {
			trs = append(trs, tri{[3]int{x.v[0] + n, x.v[1] + n, x.v[2] + n}, x.m})
		}
		return true
	})
	for j := range inv {
		if inv[j] != nil {
			continue
		}
		if !skinned { // the points are in the frame's own space
			inv[j] = []float64{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}
			continue
		}
		t := joints[j].r.t()
		o := joints[j].p.scale(-1).mul(t)
		inv[j] = []float64{t[0][0], t[0][1], t[0][2], t[1][0], t[1][1], t[1][2], t[2][0], t[2][1], t[2][2], o[0], o[1], o[2]}
	}
	if len(pts) > 65535 {
		golfFail("too many points")
	}
	sort.SliceStable(trs, func(i, j int) bool { return trs[i].m < trs[j].m })
	out = le32(nil, len(joints), len(mats), len(pts), len(trs), map[bool]int{true: 1}[skinned]|bones<<8)
	for j, x := range joints {
		out = le32(out, parent[j])
		out = lef(out, x.r[0][0], x.r[0][1], x.r[0][2], x.r[1][0], x.r[1][1], x.r[1][2], x.r[2][0], x.r[2][1], x.r[2][2], x.p[0], x.p[1], x.p[2])
		out = lef(out, inv[j]...)
	}
	for i, m := range mats {
		var n [32]byte
		copy(n[:31], m.tex)
		first, count := sort.Search(len(trs), func(k int) bool { return trs[k].m >= i }), 0
		for k := first; k < len(trs) && trs[k].m == i; k++ {
			count++
		}
		out = append(append(out, n[:]...), m.col[:]...)
		out = le32(out, first, count)
	}
	for _, x := range pts {
		out = lef(out, x.p[0], x.p[1], x.p[2], x.n[0], x.n[1], x.n[2], x.uv[0], x.uv[1])
		out = append(append(out, x.c[:]...), x.j[:]...)
		out = lef(out, x.w[:]...)
	}
	for _, x := range trs {
		out = binary.LittleEndian.AppendUint16(out, uint16(x.v[0]))
		out = binary.LittleEndian.AppendUint16(out, uint16(x.v[1]))
		out = binary.LittleEndian.AppendUint16(out, uint16(x.v[2]))
	}
	return
}

// kitAnim: for every joint its keys (time, turn, place). The number of joints is the number of keys at time 0.
func kitAnim(b []byte) (out []byte, err error) {
	defer golfCatch(&err)
	b = append(make([]byte, 160), b...)
	p := -1
	for i := 150; i+32 <= len(b); i++ {
		if gu32(b, i) == 0x1b && gu32(b, i+8)>>16 == 0x1c02 {
			p = i + 12
			break
		}
	}
	if p < 0 {
		golfFail("no animation")
	}
	n, kind := gu32(b, p+8), gu32(b, p+4)
	step := map[int]int{1: 36, 2: 22}[kind]
	if step == 0 || p+20+step*n > len(b) {
		golfFail("animation of kind %d", kind)
	}
	j := 0
	for j < n && gf32(b, p+20+step*j) == 0 {
		j++
	}
	var tr [][]mad1Key
	length := gf32(b, p+16)
	if kind == 1 { // whole numbers: time, turn, place, the key before this one
		tr = make([][]mad1Key, j)
		of := make([]int, n)
		for i := range n {
			o := p + 20 + 36*i
			k := mad1Key{t: gf32(b, o), q: [4]float64{gf32(b, o+4), gf32(b, o+8), gf32(b, o+12), gf32(b, o+16)}, p: gv3(b, o+20)}
			if of[i] = i; i >= j {
				of[i] = of[gu32(b, o+32)/36]
			}
			tr[of[i]] = append(tr[of[i]], k)
		}
	} else if tr, length, err = mad1Tracks(b, j); err != nil {
		golfFail("%d joints: %v", j, err)
	}
	out = lef(le32(nil, j), length)
	for _, t := range tr {
		out = le32(out, len(t))
	}
	for _, t := range tr {
		for _, k := range t {
			out = lef(out, k.t, k.q[0], k.q[1], k.q[2], k.q[3], k.p[0], k.p[1], k.p[2])
		}
	}
	return
}

// kitFont: height, the letter pictures' numbers for 256 codes, then per letter its place in the picture and its width (as a part of the height).
func kitFont(b []byte) (out []byte, err error) {
	defer golfCatch(&err)
	if gu32(b, 0) != 0x199 {
		golfFail("no font")
	}
	h, n := gf32(b, 20), 0
	for i := 0; i < 20; i++ { // the number of letters stands right before the table (all of its first 32 entries are unused)
		if o := 24 + 2*i; bytes.Equal(b[o+8:o+72], bytes.Repeat([]byte{255}, 64)) {
			n = gu32(b, o)
			out = append(le32(lef(nil, h), n), b[o+8:o+8+512]...)
			q := o + 8 + 512
			for k := range n {
				out = append(out, b[q+21*k:q+21*k+20]...)
			}
			q += 21 * n
			var tex [32]byte
			copy(tex[:31], strings.TrimLeft(cString(b[q+4:min(len(b), q+68)]), "\x00"))
			return append(out, tex[:]...), nil
		}
	}
	golfFail("a font of another kind")
	return
}

// kitWaves: the sounds in the level (16 bit).
func kitWaves(raw []byte, put func(name string, rate, ch, adpcm int, s []byte)) (err error) {
	defer golfCatch(&err)
	for i := 0; i+24 < min(len(raw), 400); i++ {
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
			size, bits, ch, d := gu32(raw, h+12), int(raw[h+16]), int(raw[h+17]), h+gu32(raw, o+16)
			if gu32(raw, o) != 0x802 || gu32(raw, d) != 0x804 || ch < 1 || ch > 2 {
				golfFail("the sounds are not as expected")
			}
			kind := 0
			if bits != 16 {
				kind = 1
			}
			put(cString(raw[h+0x70:h+0x70+40]), gu32(raw, h+4), ch, kind, raw[d+12:d+12+size])
			o += 12 + gu32(raw, o+4)
		}
		return
	}
	return
}

// kitMusic: the pieces of a sound stream (Streams/*/xAudioStream*.rws): blocks that are not used to their end, IMA ADPCM of 36 bytes = 64 samples.
func kitMusic(b []byte, put func(name string, rate, ch, adpcm int, s []byte)) (err error) {
	defer golfCatch(&err)
	if len(b) < 0x800 || gu32(b, 0) != 0x80d || gu32(b, 12) != 0x80e {
		golfFail("not a sound stream")
	}
	segs, data := gu32(b, 0x38), 24+gu32(b, 16)+12
	table := 0x88
	sizes := table + 0x20*segs
	o, names := sizes+20*segs, []string{}
	for range segs {
		names = append(names, cString(b[o:o+64]))
		o += (len(names[len(names)-1]) + 16) / 16 * 16
	}
	block, used, rate := gu32(b, o+0x10), gu32(b, o+0x20), gu32(b, o+0x28)
	if used == 0 || used > block || rate < 8000 || rate > 48000 {
		golfFail("a sound stream of another kind (%x %x %d)", block, used, rate)
	}
	for i, n := range names {
		if strings.HasSuffix(n, "_ngc") || strings.HasSuffix(n, "_ps2") || n == "demomusicvolume" {
			continue
		}
		var pack []byte
		for at, size := data+gu32(b, table+0x20*i+0x1c), gu32(b, sizes+4*i); len(pack) < size && at < len(b); at += block {
			pack = append(pack, b[at:min(len(b), at+min(used, size-len(pack)))]...)
		}
		put(n, rate, 1, 1, pack)
	}
	return
}

// faceTriggers: the triangles of the collision whose number has bit 0 set (water, slippery ground): whoever stands on one hears "hit face trigger". Nine numbers each.
func faceTriggers(raw []byte) (b []byte) {
	parts, _ := m1Read(raw)
	w := parts["Col"]
	if w == nil {
		return nil
	}
	for _, t := range w.tri {
		if t[3]&1 != 0 {
			for _, v := range t[:3] {
				b = lef(b, w.p[v][:]...)
			}
		}
	}
	return
}

// farGround: the triangles of the collision that are in no area of the level (storyLeast), the "ground" 230 feet below the plane of the arcade game for one: scripts ask how high they are. Nine numbers each.
func farGround(raw []byte) (b []byte) {
	parts, _ := m1Read(raw)
	w := parts["Col"]
	if w == nil {
		return nil
	}
	pl := storyAreas(w.p, w.tri, 0, 0)
	for i, t := range w.tri {
		if pl.of[i] < 0 {
			for _, v := range t[:3] {
				b = lef(b, w.p[v][:]...)
			}
		}
	}
	return
}

func kitPicture(m *rgba) []byte {
	b, clear := make([]byte, len(m.p)), 0
	for i := 0; i < len(b); i += 4 {
		b[i], b[i+1], b[i+2], b[i+3] = m.p[i+2], m.p[i+1], m.p[i], m.p[i+3]
	}
	if m.clear() {
		clear = 1
	}
	return append(le32(nil, m.w, m.h, clear), b...)
}

// makeKit: raw = the .stream, streams = its sound streams (may be missing: silence then).
func makeKit(raw []byte, streams ...[]byte) (kit []byte, notes string, err error) {
	defer golfCatch(&err)
	w := &kitWriter{}
	w.WriteString("M1KT")
	_ = binary.Write(w, binary.LittleEndian, uint32(kitVersion))
	var sb strings.Builder
	n := map[string]int{}
	as, _ := m1Assets(raw)
	if b := faceTriggers(raw); len(b) > 0 {
		w.part("FACE", "", b)
	}
	if b := farGround(raw); len(b) > 0 {
		w.part("GRND", "", b)
	}
	put := func(name string, rate, ch, kind int, s []byte) {
		w.part("SND ", name, append(le32(nil, rate, ch, kind), s...))
		n["sounds"]++
	}
	for _, x := range as {
		switch x.kind {
		case "rwID_TEXDICTIONARY":
			for name, m := range m1Textures(x.data) {
				w.part("TEX ", name, kitPicture(m))
				n["pictures"]++
			}
		case "rwID_CLUMP":
			if b, e := kitModel(x.data); e != nil {
				fmt.Fprintf(&sb, "model %s: %v\n", x.name, e)
			} else {
				w.part("MDL ", x.name, b)
				n["models"]++
			}
		case "rwID_HANIMANIMATION":
			if b, e := kitAnim(x.data); e != nil {
				fmt.Fprintf(&sb, "animation %s: %v\n", x.name, e)
			} else {
				w.part("ANM ", x.name, b)
				n["animations"]++
			}
		case "rwID_2DFONT":
			if b, e := kitFont(x.data); e != nil {
				fmt.Fprintf(&sb, "font %s: %v\n", x.name, e)
			} else {
				w.part("FNT ", x.name, b)
				n["fonts"]++
			}
		case "TextStringDict":
			w.part("TXT ", x.name, x.data)
		case "rwaID_WAVEDICT":
			if e := kitWaves(x.data, put); e != nil {
				fmt.Fprintf(&sb, "sounds: %v\n", e)
			}
		}
	}
	for _, m := range streams {
		if e := kitMusic(m, put); e != nil {
			fmt.Fprintf(&sb, "sound stream: %v\n", e)
		}
	}
	fmt.Fprintf(&sb, "kit: %v, %d bytes\n", n, w.Len())
	return w.Bytes(), sb.String(), nil
}

// writeKit puts everything the script machine needs next to a level: Waterhole.kit, Waterhole.stream and global.stream (objects and scripts).
func writeKit(raw []byte, stream, dir string) (string, error) {
	levels, name := filepath.Dir(stream), strings.TrimSuffix(filepath.Base(stream), filepath.Ext(stream))
	var snd [][]byte
	for _, k := range []string{"Music", "US"} { // plays without them too
		if m, err := os.ReadFile(mad1File(filepath.Join(filepath.Dir(levels), "Streams", k), name+"AudioStream"+map[string]string{"Music": "MU", "US": "US"}[k]+".rws")); err == nil {
			snd = append(snd, m)
		}
	}
	global, err := os.ReadFile(mad1File(levels, "global.stream"))
	if err != nil {
		return "", err
	}
	kit, notes, err := makeKit(raw, snd...)
	if err != nil {
		return "", err
	}
	_, objs := m1Assets(raw)
	_, all := m1Assets(global)
	return notes, errors.Join(os.WriteFile(filepath.Join(dir, "Waterhole.kit"), kit, 0o644), os.WriteFile(filepath.Join(dir, "Waterhole.stream"), objs, 0o644), os.WriteFile(filepath.Join(dir, "global.stream"), all, 0o644))
}
