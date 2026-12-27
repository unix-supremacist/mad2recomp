package main

// Animations of the first game for the cheat "First Game Moves" (source/runtime/native_mad1pose.h). They are made on the player's computer from
// their own copy of Madagascar (2005): RenderWare animations out of Levels/*.stream, turned into local rotations for this game's skeletons.
// Format of moves1.bin and how the skeletons are matched: MAD1-PORT-NOTES.md. Without the file the moves work with this game's own poses.

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"io/fs"
	"math"
	"os"
	"path/filepath"
	"slices"
	"strings"
)

type mad1Joint struct {
	bone, parent, from int
	rest               [4]float64
}
type mad1Rig struct {
	bones, root int
	scale       float64
	pos         [3]float64
	joints      []mad1Joint
}
type mad1Aim struct { // a limb and where it points in this game's neutral pose
	to  int
	dir vec3
}
type mat3 [3][3]float64
type vec3 [3]float64
type mad1Bone struct {
	r mat3
	p vec3
}

// mad1Fix moves the body at a time of the clip: up and forward, in meters (arms and legs are not as long as in the first game).
type mad1Fix struct{ t, up, ahead float64 }

type mad1Clip struct {
	who, name, stream, model, anim, rest string
	fix                                  []mad1Fix
}

var mad1Clips = []mad1Clip{
	{"Marty", "grab", "lemurs", "marty", "marty_cliff_grab", "", []mad1Fix{{0, 0, 0}, {.13, .05, -.25}}},
	{"Marty", "climb", "lemurs", "marty", "marty_cliff_climb", "", []mad1Fix{{0, .05, -.25}, {.95, .05, -.25}, {1.4, .05, 0}, {1.83, .02, 0}}},
	{"Marty", "crawl", "lemurs", "marty", "marty_crawl", "", []mad1Fix{{0, .05, 0}}},
	{"Marty", "crawlidle", "lemurs", "marty", "marty_crawl_idle", "", []mad1Fix{{0, .05, 0}}},
	{"Marty", "slide", "lemurs", "marty", "marty_belly_slide", "", []mad1Fix{{0, .15, 0}}},
	{"Marty", "long", "lemurs", "marty", "marty_double_jump", "", []mad1Fix{{0, .03, 0}}},
	{"Marty", "spin", "lemurs", "marty", "marty_belly_spin", "", []mad1Fix{{0, 0, 0}}},
	{"Gloria", "grab", "beach", "gloria", "gloria_jump_to_cliff", "", []mad1Fix{{0, 0, 0}, {.33, -.03, 0}}},
	{"Gloria", "climb", "beach", "gloria", "gloria_climb_cliff", "", []mad1Fix{{0, -.03, 0}, {2.3, -.03, 0}, {3, .02, 0}}},
	{"Melman", "grab", "beach", "melman", "melman_jump_to_edge_grab", "melman_idle", []mad1Fix{{0, 0, 0}, {.21, .1, .42}, {.29, .3, .42}, {.36, .6, .42}, {.43, .6, .42}, {.5, .5, .42}}},
	{"Melman", "climb", "beach", "melman", "melman_edge_climb", "melman_idle", []mad1Fix{{0, .5, .42}, {.28, .42, .42}, {.42, .5, .42}, {.56, .3, .42}, {.7, .2, .42}, {.84, .2, .75}, {.98, 0, 1}}},
}

var errMad1 = errors.New("not a file of the first game as expected")

func (a mat3) mul(b mat3) (c mat3) {
	for i := range 3 {
		for j := range 3 {
			c[i][j] = a[i][0]*b[0][j] + a[i][1]*b[1][j] + a[i][2]*b[2][j]
		}
	}
	return
}
func (a mat3) t() (c mat3) {
	for i := range 3 {
		for j := range 3 {
			c[i][j] = a[j][i]
		}
	}
	return
}
func (v vec3) mul(a mat3) (c vec3) {
	for j := range 3 {
		c[j] = v[0]*a[0][j] + v[1]*a[1][j] + v[2]*a[2][j]
	}
	return
}

// quatMat gives the row-vector matrix of a quaternion x y z w.
func quatMat(q [4]float64) mat3 {
	x, y, z, w := q[0], q[1], q[2], q[3]
	return mat3{{1 - 2*(y*y+z*z), 2 * (x*y + w*z), 2 * (x*z - w*y)}, {2 * (x*y - w*z), 1 - 2*(x*x+z*z), 2 * (y*z + w*x)}, {2 * (x*z + w*y), 2 * (y*z - w*x), 1 - 2*(x*x+y*y)}}
}
func matQuat(a mat3) (q [4]float64) {
	m, t := a.t(), a[0][0]+a[1][1]+a[2][2]
	switch i := 0; {
	case t >= m[0][0] && t >= m[1][1] && t >= m[2][2]:
		q = [4]float64{m[2][1] - m[1][2], m[0][2] - m[2][0], m[1][0] - m[0][1], 1 + t}
	default:
		if m[1][1] > m[i][i] {
			i = 1
		}
		if m[2][2] > m[i][i] {
			i = 2
		}
		j, k := (i+1)%3, (i+2)%3
		q[i], q[j], q[k], q[3] = 1-t+2*m[i][i], m[j][i]+m[i][j], m[k][i]+m[i][k], m[k][j]-m[j][k]
	}
	n := math.Sqrt(q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3])
	for i := range q {
		q[i] /= n
	}
	return
}
func slerp(a, b [4]float64, u float64) (r [4]float64) {
	d := a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3]
	if d < 0 {
		d = -d
		for i := range b {
			b[i] = -b[i]
		}
	}
	x, y := 1-u, u
	if d <= .9995 {
		th := math.Acos(d)
		x, y = math.Sin((1-u)*th)/math.Sin(th), math.Sin(u*th)/math.Sin(th)
	}
	n := 0.
	for i := range r {
		r[i] = x*a[i] + y*b[i]
		n += r[i] * r[i]
	}
	for i := range r {
		r[i] /= math.Sqrt(n)
	}
	return
}

// mad1Find returns the resource called name out of a .stream file.
func mad1Find(d []byte, name string) ([]byte, error) {
	want := append([]byte(name), 0)
	for o := 0; o+12 <= len(d); {
		t, n := binary.LittleEndian.Uint32(d[o:]), int(binary.LittleEndian.Uint32(d[o+4:]))
		if n < 0 || n > len(d)-o-12 {
			break
		}
		if b := d[o+12 : o+12+n]; t == 0x716 && len(b) > 8 && bytes.HasPrefix(b[8:], want) {
			return b, nil
		}
		o += 12 + n
	}
	return nil, fmt.Errorf("%s: %w", name, fs.ErrNotExist)
}

type mad1Skel struct {
	parent []int
	rest   []mad1Bone
	frame  []int // the frame each joint is
}

// mad1Skeleton reads the joints of a character (RpClump: frame list and the HAnim hierarchy in the frames' extensions).
func mad1Skeleton(b []byte) (s mad1Skel, err error) {
	defer func() {
		if recover() != nil {
			err = errMad1
		}
	}()
	u := func(o int) int { return int(int32(binary.LittleEndian.Uint32(b[o:]))) }
	f := func(o int) float64 { return float64(math.Float32frombits(binary.LittleEndian.Uint32(b[o:]))) }
	fl := 200
	for !(u(fl) == 0xe && u(fl+12) == 1 && u(fl+8) == u(fl+20)) { // a clump of 14 parts has this number in its head too
		fl++
	}
	n := u(fl + 24)
	if n < 1 || n > 1000 {
		return s, errMad1
	}
	o := fl + 28
	frames, ids := make([]mad1Bone, n), map[int]int{}
	for i := range frames {
		for k := range 9 {
			frames[i].r[k/3][k%3] = f(o + 56*i + 4*k)
		}
		for k := range 3 {
			frames[i].p[k] = f(o + 56*i + 36 + 4*k)
		}
	}
	o += 56 * n
	type node struct{ id, flags int }
	var nodes []node
	for i := range n {
		end := o + 12 + u(o+4)
		for q := o + 12; q < end; q += 12 + u(q+4) {
			if u(q) == 0x11e {
				if _, dup := ids[u(q+16)]; !dup {
					ids[u(q+16)] = i
				}
				if c := u(q + 20); c > 0 && c < 1000 {
					nodes = make([]node, c)
					for k := range nodes {
						nodes[k] = node{u(q + 32 + 12*k), u(q + 40 + 12*k)}
					}
				}
			}
		}
		o = end
	}
	cur, stack := -1, []int(nil)
	for k, h := range nodes {
		fr, ok := ids[h.id]
		if !ok {
			return s, errMad1
		}
		s.parent = append(s.parent, cur)
		s.rest = append(s.rest, frames[fr])
		s.frame = append(s.frame, fr)
		if h.flags&2 != 0 {
			stack = append(stack, cur)
		}
		cur = k
		if h.flags&1 != 0 {
			cur = -1
			if len(stack) > 0 {
				cur, stack = stack[len(stack)-1], stack[:len(stack)-1]
			}
		}
	}
	if len(nodes) == 0 {
		return s, errMad1
	}
	s.chain(s.rest)
	return s, nil
}

// chain turns places relative to the parent into places in the world.
func (s mad1Skel) chain(w []mad1Bone) {
	for k, p := range s.parent {
		if p >= 0 {
			w[k].p = w[k].p.mul(w[p].r)
			for i := range 3 {
				w[k].p[i] += w[p].p[i]
			}
			w[k].r = w[k].r.mul(w[p].r)
		}
	}
}

type mad1Key struct {
	t float64
	q [4]float64
	p vec3
}

// mad1Tracks reads a compressed HAnim animation (type 2): keys of 22 bytes, each pointing at the one before it of the same joint.
func mad1Tracks(b []byte, joints int) (tr [][]mad1Key, length float64, err error) {
	defer func() {
		if recover() != nil {
			err = errMad1
		}
	}()
	le := binary.LittleEndian
	f := func(o int) float64 { return float64(math.Float32frombits(le.Uint32(b[o:]))) }
	half := func(o int) float64 { // RtCompressed: 1 sign, 4 exponent, 11 mantissa
		v := le.Uint16(b[o:])
		if v&0x7fff == 0 {
			return 0
		}
		x := math.Ldexp(1+float64(v&0x7ff)/2048, int(v>>11&15)-15)
		if v&0x8000 != 0 {
			return -x
		}
		return x
	}
	p := -1
	for i := 150; i+32 <= len(b); i++ {
		if le.Uint32(b[i:]) == 0x1b && le.Uint32(b[i+8:])>>16 == 0x1c02 && i+12+int(le.Uint32(b[i+4:])) <= len(b) {
			p = i + 12
			break
		}
	}
	if p < 0 {
		return nil, 0, errMad1
	}
	n, k0 := int(le.Uint32(b[p+8:])), p+20
	if le.Uint32(b[p+4:]) != 2 || n < 2*joints || k0+22*n+24 > len(b) {
		return nil, 0, errMad1
	}
	length = f(p + 16)
	of := make([]int, n)
	tr = make([][]mad1Key, joints)
	for i := range n {
		o := k0 + 22*i
		k := mad1Key{t: f(o)}
		for c := range 4 {
			k.q[c] = half(o + 4 + 2*c)
		}
		for c := range 3 {
			k.p[c] = f(k0+22*n+4*c) + f(k0+22*n+12+4*c)*half(o+12+2*c)
		}
		if of[i] = i; k.t != 0 || i >= joints {
			of[i] = of[le.Uint32(b[o+18:])/24]
		}
		tr[of[i]] = append(tr[of[i]], k)
	}
	return tr, length, nil
}

func (s mad1Skel) pose(tr [][]mad1Key, t float64) []mad1Bone {
	w := make([]mad1Bone, len(tr))
	for k, ks := range tr {
		i := 0
		for i+2 < len(ks) && ks[i+1].t <= t {
			i++
		}
		a, b, u := ks[i], ks[i+1], 0.
		if b.t > a.t {
			u = min(1, max(0, (t-a.t)/(b.t-a.t)))
		}
		w[k].r = quatMat(slerp(a.q, b.q, u))
		for c := range 3 {
			w[k].p[c] = a.p[c] + (b.p[c]-a.p[c])*u
		}
	}
	s.chain(w)
	return w
}

func mad1At(fix []mad1Fix, t float64) (up, ahead float64) {
	if t <= fix[0].t {
		return fix[0].up, fix[0].ahead
	}
	for i := 1; i < len(fix); i++ {
		if a, b := fix[i-1], fix[i]; t < b.t {
			u := (t - a.t) / (b.t - a.t)
			return a.up + (b.up-a.up)*u, a.ahead + (b.ahead-a.ahead)*u
		}
	}
	l := fix[len(fix)-1]
	return l.up, l.ahead
}

// mad1Turn is the shortest rotation from a to b.
func mad1Turn(a, b vec3) mat3 {
	a, b = a.scale(1/a.length()), b.scale(1/b.length())
	v, c := a.cross(b), a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
	if c < -.9999 {
		return mat3{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}
	}
	k := 1 / (1 + c)
	return mat3{{v[0]*v[0]*k + c, v[0]*v[1]*k + v[2], v[0]*v[2]*k - v[1]}, {v[0]*v[1]*k - v[2], v[1]*v[1]*k + c, v[1]*v[2]*k + v[0]}, {v[0]*v[2]*k + v[1], v[1]*v[2]*k - v[0], v[2]*v[2]*k + c}}
}

// mad1Moves makes the clip file from the folder that holds the first game's .stream files.
func mad1Moves(levels string) ([]byte, error) { return mad1ClipFile(levels, mad1Clips) }

func mad1ClipFile(levels string, clips []mad1Clip) ([]byte, error) {
	files := map[string][]byte{}
	get := func(stream, name string) ([]byte, error) {
		if files[stream] == nil {
			b, err := os.ReadFile(mad1File(levels, stream+".stream"))
			if err != nil {
				return nil, err
			}
			files[stream] = b
		}
		return mad1Find(files[stream], name)
	}
	var out bytes.Buffer
	put := func(v any) { _ = binary.Write(&out, binary.LittleEndian, v) }
	f32 := func(v float64) { put(float32(v)) }
	out.WriteString("M1AN")
	put([]uint32{1, uint32(len(clips))})
	for _, c := range clips {
		rig := mad1Rigs[c.who]
		b, err := get(c.stream, c.model+".dff")
		if err != nil {
			return nil, err
		}
		sk, err := mad1Skeleton(b)
		if err != nil {
			return nil, fmt.Errorf("%s: %w", c.model, err)
		}
		tracks := func(name string) ([][]mad1Key, float64, error) {
			b, err := get(c.stream, name+".anm")
			if err != nil {
				return nil, 0, err
			}
			tr, n, err := mad1Tracks(b, len(sk.parent))
			for _, k := range tr {
				if err == nil && len(k) < 2 {
					err = errMad1
				}
			}
			if err != nil {
				return nil, 0, fmt.Errorf("%s: %w", name, err)
			}
			return tr, n, nil
		}
		rest := sk.rest
		if c.rest != "" {
			tr, _, err := tracks(c.rest)
			if err != nil {
				return nil, err
			}
			rest = sk.pose(tr, 0)
		}
		if aims := mad1Aims[c.who]; aims != nil {
			now := slices.Clone(rest)
			for _, j := range rig.joints {
				if a, ok := aims[j.bone]; ok && a.to < len(rest) {
					now[j.from].r = rest[j.from].r.mul(mad1Turn(rest[a.to].p.sub(rest[j.from].p), a.dir))
				}
			}
			rest = now
		}
		tr, length, err := tracks(c.anim)
		if err != nil {
			return nil, err
		}
		for _, j := range rig.joints {
			if j.from >= len(rest) || length <= 0 || length > 60 {
				return nil, fmt.Errorf("%s: %w", c.anim, errMad1)
			}
		}
		n := max(2, int(math.RoundToEven(length*30))+1)
		var who [8]byte
		var name [16]byte
		copy(who[:], c.who)
		copy(name[:], c.name)
		put(who)
		put(name)
		put([]uint32{uint32(rig.bones), uint32(len(rig.joints)), uint32(n)})
		f32(float64(n-1) / length)
		put([3]float32{})
		for _, j := range rig.joints {
			out.WriteByte(byte(j.bone))
		}
		for out.Len()%4 != 0 {
			out.WriteByte(0)
		}
		last := make([][4]float64, len(rig.joints))
		for i := range n {
			t := length * float64(i) / float64(n-1)
			w := sk.pose(tr, t)
			up, ahead := mad1At(c.fix, t)
			for k, add := range [3]float64{0, up, ahead} {
				f32(rig.pos[k] + rig.scale*(w[rig.root].p[k]-rest[rig.root].p[k]) + add)
			}
			now := map[int]mat3{0: {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}
			for x, j := range rig.joints { // parents come first
				now[j.bone] = quatMat(j.rest).mul(rest[j.from].r.t().mul(w[j.from].r))
				q := matQuat(now[j.bone].mul(now[j.parent].t()))
				if l := last[x]; q[0]*l[0]+q[1]*l[1]+q[2]*l[2]+q[3]*l[3] < 0 {
					q = [4]float64{-q[0], -q[1], -q[2], -q[3]}
				}
				last[x] = q
				for _, v := range q {
					f32(v)
				}
			}
		}
	}
	return out.Bytes(), nil
}

// mad1File finds name in dir whatever its case.
func mad1File(dir, name string) string {
	es, _ := os.ReadDir(dir)
	for _, e := range es {
		if strings.EqualFold(e.Name(), name) {
			return filepath.Join(dir, e.Name())
		}
	}
	return filepath.Join(dir, name)
}

// mad1Levels finds the folder with the levels of the first game in or a little below dir, "" = it is not there.
func mad1Levels(dir string) string {
	found := ""
	if dir == "" {
		return ""
	}
	_ = filepath.WalkDir(dir, func(p string, e fs.DirEntry, err error) error {
		if err != nil {
			return fs.SkipDir
		}
		if rel, _ := filepath.Rel(dir, p); e.IsDir() && strings.Count(filepath.ToSlash(rel), "/") > 3 {
			return fs.SkipDir
		}
		if !e.IsDir() && strings.EqualFold(e.Name(), "beach.stream") && exists(mad1File(filepath.Dir(p), "lemurs.stream")) {
			found = filepath.Dir(p)
			return fs.SkipAll
		}
		return nil
	})
	return found
}

// mad1Path is the finished clip file; another name when the clips change, so that they are made again.
func mad1Path() string { return filepath.Join(stateDir(), "first-game-moves-1.bin") }

// makeMad1 writes the clip file from a copy of the first game.
func makeMad1(dir string) error {
	l := mad1Levels(dir)
	if l == "" {
		return errors.New("this is not the first Madagascar game for PC (no Levels/beach.stream in there)")
	}
	b, err := mad1Moves(l)
	if err != nil {
		return err
	}
	if err := os.MkdirAll(stateDir(), 0o755); err != nil {
		return err
	}
	tmp := mad1Path() + ".tmp"
	if err := os.WriteFile(tmp, b, 0o644); err != nil {
		return err
	}
	return os.Rename(tmp, mad1Path())
}
