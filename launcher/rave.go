package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"strings"
)

// Mad2's dance songs for Lemur Rave (the first game's rave, native_mad1play.h). Charts and recordings come from the player's copy of Mad2; each chart
// becomes a script of the first game, made from its own first song: the frame stays, only the bars are new. tools/rave has the same for our own use
// (both ways, as text files), MAD1-PORT-NOTES.md "Songs" the rules.

// raveSongs in the order of the menu, the calm ones first.
var raveSongs = [5]struct{ track, file, title string }{
	{"IkoIko", "iko-iko_cropcrop.snds", "Iko Iko"},
	{"DanceLikeAnAfrican", "dancelikeanafrican_crop.snds", "Dance Like An African"},
	{"Angel", "angel-inst.snds", "Angel"},
	{"Hulelam", "hulelam.snds", "Hule Lam"},
	{"Shango", "aceyalone_shango.snds", "Shango"},
}

const (
	raveLead = 1.017 // a note is to be hit this long after the script makes it (one second after its picture is there)
	raveTail = 3.5   // from the last note to the end of the game, about as in the first game's songs
)

type raveChart struct {
	init, step float64         // note k is due when the music has init - k*step seconds left
	notes      map[int][3]byte // the button for easy, medium, hard; 0 = none
	last       int
}

// raveButton: where the hands go (left 6 low, 7 side, 8 high; right 4, 3, 2) -> one of four buttons.
func raveButton(v float64) byte {
	h := int(math.Round(v * 10))
	l, r := h/10-7, 3-h%10
	if l < -1 || l > 1 || r < -1 || r > 1 {
		return 0
	}
	switch s := l + r; {
	case s > 0:
		return 'T'
	case s < 0:
		return 'X'
	case l == 0:
		return 'O'
	}
	return 'S'
}

// refers: does a value of a script step lead to this named variable?
func (l *gLevel) refers(a int, name string) bool {
	seen, todo := map[int]bool{}, [][2]int{{a, 0}}
	for len(todo) > 0 {
		x, d := todo[0][0], todo[0][1]
		todo = todo[1:]
		if x == 0 || seen[x] {
			continue
		}
		seen[x] = true
		n := l.name(x)
		if n == name && l.class(x) == "ValueInfo" {
			return true
		}
		if d >= 6 || d > 0 && (n != "" || strings.HasPrefix(l.class(x), "Op")) {
			continue
		}
		for o := 4; o < l.osize(x); o += 4 {
			if p := l.ptr(x + o); p != 0 && l.class(p) != "" {
				todo = append(todo, [2]int{p, d + 1})
			}
		}
		for _, p := range l.list(x) {
			todo = append(todo, [2]int{p, d + 1})
		}
	}
	return false
}

// list is what a list object holds.
func (l *gLevel) list(x int) (r []int) {
	if l.osize(x) < 0x18 {
		return
	}
	arr, n := l.ptr(x+0x14), l.word(x+8)
	if arr == 0 || l.class(arr) != "" || n > 1<<16 || arr+4*n > len(l.d) {
		return
	}
	for i := range n {
		if p := l.ptr(arr + 4*i); p != 0 && l.class(p) != "" {
			r = append(r, p)
		}
	}
	return
}

// number is the constant behind a step's value; whole numbers and floats are both used, and all numbers here are small.
func (l *gLevel) number(a int) (float64, bool) {
	if p := l.ptr(a); p != 0 {
		if l.class(p) != "RHSValueStack" {
			p = l.child(p, "RHSValueStack")
		}
		if p != 0 {
			w := uint32(l.word(p + 0x20))
			if w < 1<<20 || w >= 0xffff0000 {
				return float64(int32(w)), true
			}
			return float64(math.Float32frombits(w)), true
		}
	}
	return 0, false
}

// raveRead follows a chart script (Rave_Track_NAME.ai) for every beat and each difficulty, the way the game does.
func raveRead(l *gLevel, track string, length float64) (c raveChart) {
	var ops []int
	for _, s := range l.find("ScriptInfo") {
		if strings.HasSuffix(l.name(s), "/Rave_Track_"+track+".ai") {
			ops = l.list(l.ptr(s + 0x20))
		}
	}
	loop := 0
	for loop < len(ops) && l.class(ops[loop]) != "OpLoopValue" {
		loop++
	}
	if loop == len(ops) {
		golfFail("Mad2's song %s is not as expected", track)
	}
	const next = 0x24 // where a step goes when it does not go on
	var times []float64
	count := 0
	for _, o := range ops[:loop] {
		if l.class(o) != "OpSetValue" {
			continue
		}
		v, ok := l.number(o + 0x28)
		if !ok {
			continue
		}
		if l.refers(l.ptr(o+0x24), "song beat val") {
			c.step = v
		} else if v > 60 && v != math.Trunc(v) {
			times = append(times, v)
		}
		count = int(v) // the last one is the number of beats
	}
	if len(times) < 2 || c.step < .1 || c.step > 2 || count < 50 || count > 5000 {
		golfFail("Mad2's song %s is not as expected (%v, %v, %d)", track, times, c.step, count)
	}
	c.notes = map[int][3]byte{}
	for _, v := range times[1:] { // the others: when the monkeys come, tempos
		if v < length {
			c.init = max(c.init, v)
		}
	}
	type step struct {
		kind byte // ? a question, = a value, > on to another place
		diff bool
		cmp  int
		v    float64
		to   int
	}
	end := l.word(ops[loop]+next) - 1
	if end <= loop || end > len(ops) {
		golfFail("Mad2's song %s is not as expected (%d of %d steps)", track, end, len(ops))
	}
	st := make([]step, end)
	for i := loop + 1; i < end; i++ {
		switch o := ops[i]; l.class(o) {
		case "OpCheckValue":
			v, _ := l.number(o + 0x30)
			st[i] = step{'?', l.refers(l.ptr(o+0x28), "Difficulty"), l.word(o + 0x2c), v, l.word(o + next)}
		case "OpSetValue":
			v, _ := l.number(o + 0x28)
			st[i] = step{kind: '=', v: v}
		case "OpFlow":
			st[i] = step{kind: '>', to: l.word(o + next)}
		}
	}
	for d := range 3 {
		for k := 1; k < count; k++ {
			v := 0.0
			for i, n := loop+1, 0; i < end && n < 2*len(st); n++ {
				switch s := st[i]; s.kind {
				case '?':
					a := 0.0 // what is neither the beat nor the difficulty asks for monkeys: none here
					if s.diff {
						a = float64(d)
					} else if s.cmp == 1 {
						a = float64(k)
					}
					if [...]bool{a <= s.v, a == s.v, a >= s.v, a < s.v, a > s.v, a != s.v}[min(s.cmp, 5)] {
						i++
					} else {
						i = s.to
					}
				case '>':
					i = s.to
				default:
					if s.kind == '=' {
						v = s.v
					}
					i++
				}
			}
			if v == -1 { // the end of the song
				break
			}
			if b := raveButton(v); v > 0 && b != 0 {
				n := c.notes[k]
				n[d] = b
				c.notes[k], c.last = n, max(c.last, k)
			}
		}
	}
	if len(c.notes) < 30 {
		golfFail("Mad2's song %s has only %d notes", track, len(c.notes))
	}
	return
}

// ---- scripts of the first game: three tables of names (steps, things of the level, things of the script), then the steps
type m1Step struct {
	op   byte
	fl   int // 0-2: how to go on, 11-: how many of the next steps belong to it
	data []byte
}
type m1Script struct {
	head []byte
	tab  [3][][]byte // each with the 4 bytes behind the name
	st   []m1Step
}

func readM1Script(b []byte) (s m1Script) {
	o := bytes.Index(b, []byte("TFB Script"))
	if o < 0 {
		golfFail("not a script of the first game")
	}
	o += 14
	s.head = b[:o]
	for t := range s.tab {
		n := gu32(b, o)
		o += 4
		for range n {
			k := 5 + int(b[o])
			s.tab[t], o = append(s.tab[t], b[o:o+k]), o+k
		}
	}
	n := gu32(b, o)
	o += 4
	for range n {
		k := int(b[o+5])
		s.st, o = append(s.st, m1Step{b[o], gu32(b, o+1), b[o+6 : o+6+k]}), o+6+k
	}
	return
}

func (s *m1Script) bytes() []byte {
	b := append([]byte{}, s.head...)
	for _, t := range s.tab {
		b = le32(b, len(t))
		for _, n := range t {
			b = append(b, n...)
		}
	}
	b = le32(b, len(s.st))
	for _, x := range s.st {
		b = append(append(le32(append(b, x.op), x.fl), byte(len(x.data))), x.data...)
	}
	return b
}

func (s *m1Script) name(t, i int) string { return string(s.tab[t][i][1 : len(s.tab[t][i])-4]) }

// ref is how a step names a thing.
func (s *m1Script) ref(name string) []byte {
	for t := 1; t < 3; t++ {
		for i := range s.tab[t] {
			if s.name(t, i) == name {
				return le32(nil, (i+(t-1)*0x3fc0d)<<14)
			}
		}
	}
	golfFail("a script of the first game has no %q", name)
	return nil
}
func (s *m1Script) op(name string) byte {
	for i := range s.tab[0] {
		if strings.HasPrefix(s.name(0, i), name+":") {
			return byte(i)
		}
	}
	golfFail("a script of the first game has no step %q", name)
	return 0
}

func cat(b ...[]byte) []byte { return bytes.Join(b, nil) }
func rf32(v float64) []byte {
	return binary.LittleEndian.AppendUint32(nil, math.Float32bits(float32(v)))
}

// raveScript: the chart as a song script of the first game. tmpl = its first song, number = the place in the menu, length = of the recording.
func raveScript(tmpl []byte, number int, c raveChart, length float64) []byte {
	s := readM1Script(tmpl)
	music := []byte("Rave_Music_01::sound")
	for i, n := range s.tab[1] {
		if bytes.Equal(n[1:len(n)-4], music) {
			s.tab[1][i] = cat(n[:1], []byte(fmt.Sprintf("Rave_Music_%02d::sound", number)), n[len(n)-4:])
		}
	}
	set, check, inc, beh, spawn, refer, send := s.op("set value"), s.op("check value"), s.op("inc value"), s.op("set behavior"), s.op("spawn actor"), s.op("set reference"), s.op("send message")
	timer, between, beat, total, diff, catcher := s.ref("timer::user::value"), s.ref("time between beats::user::value"), s.ref("beat number::user::value"), s.ref("total beat counter::user::value"), s.ref("GameDifficulty::user::value"), s.ref("my catcher::user::actor")
	button := map[byte][]byte{'X': s.ref("x::user::actor"), 'O': s.ref("circle::user::actor"), 'S': s.ref("square::user::actor"), 'T': s.ref("triangle::user::actor")}
	start := s.ref("SongStartTime::user::value")

	// the first beat whose note still can appear after the music began
	first := 1
	for c.init-float64(first)*c.step+raveLead > length-.3 {
		first++
	}
	// the blocks: PRESCRIPT, STARTUP, SHUTDOWN, then one for each behaviour; the ones called "01 - 0" and so on are the bars
	var bars []int
	for i := range s.tab[2] {
		if n := s.name(2, i); len(n) > 5 && n[2:5] == " - " && strings.HasSuffix(n, "::behavior") {
			bars = append(bars, i)
		}
	}
	// the song is over some time after its last note, but before the music ends: the steps wait for the music and would stand still then
	steps := min(c.last-first+1+int(math.Ceil(raveTail/c.step)), int((c.init+raveLead-.5)/c.step)-first+1)
	if steps < c.last-first+1 || float64(steps+first-1-c.last)*c.step < raveLead {
		golfFail("the last note comes too late in a song")
	}
	per := 12
	for per*len(bars) < steps {
		per += 4
	}
	var out, sendDone, spawnNote []m1Step
	for i, x := range s.st {
		if x.op == send && sendDone == nil {
			sendDone = s.st[i : i+1]
		}
		if x.op == spawn && spawnNote == nil {
			spawnNote = s.st[i : i+1+x.fl>>11]
		}
	}
	if sendDone == nil || spawnNote == nil || len(bars) < 10 {
		golfFail("the first game's song is not as expected")
	}
	when := func(what []byte, cmp byte, n, fl int, kids []m1Step) []m1Step { // a whole number behind it
		return append([]m1Step{{check, fl | len(kids)<<11, cat(what, []byte{cmp, 0}, le32(nil, n))}}, kids...)
	}
	bar := func(b int, head m1Step, now m1Step, less m1Step) []m1Step {
		in := []m1Step{{inc, 1, beat}, less}
		for q := 1; q <= per; q++ {
			var do []m1Step
			k := first + b*per + q - 1
			if q%4 == 1 {
				do = append(do, m1Step{inc, 1, total})
			}
			n := c.notes[k]
			play := func(x byte) []m1Step { return append([]m1Step{{refer, 1, cat(catcher, button[x])}}, spawnNote...) }
			if n[0] != 0 && n[0] == n[1] && n[1] == n[2] {
				do = append(do, play(n[0])...)
			} else {
				for d, x := range n {
					if x != 0 {
						do = append(do, when(diff, 1, d+1, 9, play(x))...)
					}
				}
			}
			if last := b*per+q == steps; last || q == per {
				do = append(do, m1Step{set, 1, cat(beat, []byte{0}, le32(nil, 0))})
				if last {
					do = append(append(do, m1Step{beh, 1, s.ref("nothing::behavior")}), sendDone...)
				} else if b+1 < len(bars) {
					do = append(do, m1Step{beh, 1, s.ref(s.name(2, bars[b+1]))})
				}
			}
			in = append(in, when(beat, 1, q, 8, do)...)
		}
		in = append([]m1Step{{now.op, now.fl&0x7ff | len(in)<<11, now.data}}, in...)
		return append([]m1Step{{head.op, head.fl&0x7ff | len(in)<<11, head.data}}, in...)
	}
	isBar := map[int]int{}
	for i, b := range bars {
		isBar[b+3] = i
	}
	block, tempo, begin := -1, false, false
	var now, less m1Step
	for i, x := range s.st { // the two steps every bar begins with
		if x.op == inc && bytes.Equal(x.data, beat) {
			now, less = s.st[i-1], s.st[i+1]
			break
		}
	}
	for i := 0; i < len(s.st); i++ {
		x := s.st[i]
		if x.op == 255 {
			block++
			if b, ok := isBar[block]; ok {
				if b*per < steps {
					out = append(out, bar(b, x, now, less)...)
				} else {
					out = append(out, m1Step{x.op, x.fl & 0x7ff, x.data})
				}
				i += x.fl >> 11
				continue
			}
		}
		if x.op == set && bytes.HasPrefix(x.data, cat(between, []byte{2}, between, []byte{3, 0x10})) { // a quarter beat = 60 / this / 4
			x.data, tempo = cat(x.data[:len(x.data)-4], rf32(15/c.step)), true
		}
		if x.op == set && bytes.Equal(x.data, cat(timer, []byte{2}, timer, []byte{1, 2}, start)) { // the time the music has left at the first beat
			x.data, begin = cat(timer, []byte{0x10}, rf32(c.init-float64(first)*c.step+raveLead)), true
		}
		out = append(out, x)
	}
	if !tempo || !begin || len(now.data) == 0 {
		golfFail("the first game's song is not as expected (%v, %v)", tempo, begin)
	}
	s.st = out
	return s.bytes()
}

// oggLength: samples, rate and channels of an Ogg Vorbis file.
func oggLength(b []byte) (samples, rate, ch int) {
	i, j := bytes.Index(b[:min(len(b), 200)], []byte("\x01vorbis")), bytes.LastIndex(b, []byte("OggS"))
	if !bytes.HasPrefix(b, []byte("OggS")) || i < 0 || j < 0 || j+14 > len(b) {
		golfFail("a song is no Ogg Vorbis file")
	}
	return int(binary.LittleEndian.Uint64(b[j+6:])), gu32(b, i+12), int(b[i+11])
}

func raveFiles(game string) (bld, arc string) {
	d := filepath.Join(game, "Content", "Streams", "win")
	return filepath.Join(d, "VolcanoRave.bld"), filepath.Join(d, "global.arc")
}

// raveKit makes the parts of the kit for Mad2's songs: "SCR " the script, "SND " kind 2 = samples, then the Ogg file, "TTL " the title.
func raveKit(raw []byte, game string) (kit []byte, notes string, err error) {
	defer golfCatch(&err)
	var tmpl []byte
	as, _ := m1Assets(raw)
	for _, a := range as {
		if a.kind == "SCRIPT" && strings.EqualFold(a.name, "DG_Rave_Song_01.AI") {
			tmpl = a.data
		}
	}
	if tmpl == nil {
		golfFail("the first game's song is missing")
	}
	bld, arc := raveFiles(game)
	b, err := readEntry(bld, "level.bld")
	if err != nil {
		return nil, "", err
	}
	l, w := readLevel(b), &kitWriter{}
	for i, s := range raveSongs {
		ogg, err := readEntry(arc, s.file)
		if err != nil {
			return nil, "", err
		}
		n, rate, ch := oggLength(ogg)
		c := raveRead(l, s.track, float64(n)/float64(rate))
		if at := float64(n)/float64(rate) - c.init; at < 0 || at > 8 { // the music's beginning
			golfFail("Mad2's song %s begins at %.1f s", s.track, at)
		}
		id := fmt.Sprintf("_%02d", i+1)
		w.part("SCR ", "Mad2_Song"+id, raveScript(tmpl, i+1, c, float64(n)/float64(rate)))
		w.part("SND ", "Mad2_Music"+id, append(le32(nil, rate, ch, 2, n), ogg...))
		w.part("TTL ", "Mad2_Song"+id, append([]byte(s.title), 0))
		var cnt [3]int
		for _, x := range c.notes {
			for d := range x {
				if x[d] != 0 {
					cnt[d]++
				}
			}
		}
		notes += fmt.Sprintf("song %s: %.1f s, first beat at %.2f s, %v notes\n", s.title, float64(n)/float64(rate), float64(n)/float64(rate)-c.init, cnt)
	}
	return w.Bytes(), notes, nil
}

// addSongs puts them at the end of the kit.
func addSongs(stream, game, kit string) error {
	raw, err := os.ReadFile(stream)
	if err != nil {
		return err
	}
	b, _, err := raveKit(raw, game)
	if err != nil {
		return err
	}
	f, err := os.OpenFile(kit, os.O_WRONLY|os.O_APPEND, 0)
	if err != nil {
		return err
	}
	_, err = f.Write(b)
	return errors.Join(err, f.Close())
}
