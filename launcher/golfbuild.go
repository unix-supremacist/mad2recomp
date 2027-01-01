package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"runtime"
	"slices"
	"strings"
	"sync"
	"unicode/utf16"

	"mad2launcher/iga"
)

// ---- files ----

func golfDir() string { return filepath.Join(stateDir(), "first-game-golf") }

// golfNames writes the names of holes 1 to 9 into a text file of the donor: UTF-16, one string after the other. The game counts them, so what
// follows moves up and the bytes that are left over stand at the end of the block (nothing behind it may move).
func golfNames(pak []byte) []byte {
	const one, first = 8, 23 // numbers of the names of hole 1 and hole 2, the same in every language
	at := gu32(pak, 0x20)
	at += gu32(pak, at+0x1c)
	size := gu32(pak, at+0x18) & 0x7fffffff
	at += 0x20
	units := make([]uint16, size/2)
	for i := range units {
		units[i] = uint16(gu16(pak, at+2*i))
	}
	text := strings.Split(string(utf16.Decode(units)), "\x00")
	if len(text) < first+len(golfHoles)+2 {
		return pak
	}
	for h, x := range golfHoles {
		if h == 0 {
			text[one] = x.name
		} else {
			text[first+h-1] = x.name
		}
	}
	units = utf16.Encode([]rune(strings.Join(text, "\x00")))
	if 2*len(units) > size {
		return pak
	}
	out := slices.Clone(pak)
	clear(out[at : at+size])
	for i, c := range units {
		binary.LittleEndian.PutUint16(out[at+2*i:], c)
	}
	return out
}

var golfPak = regexp.MustCompile(`(?i)\.pak$`)

// makeGolf converts the nine holes; donor = golf_foosaBall.bld as the game gets it (with the patches).
func makeGolf(stream, donor, dir string, say func(string)) error {
	src, err := readGolfSource(stream)
	if err != nil {
		return err
	}
	arc, err := iga.Open(donor)
	if err != nil {
		return err
	}
	texts := map[string][]byte{}
	var level []byte
	var levelName string
	for i, e := range arc.Entries {
		var b bytes.Buffer
		if isLevel := strings.EqualFold(filepath.Base(e.Name), "level.bld"); isLevel || golfPak.MatchString(e.Name) {
			if err := arc.ExtractFile(i, &b); err != nil {
				arc.Close()
				return err
			}
			if isLevel {
				level, levelName = b.Bytes(), e.Name
			} else if b.Len() > 0x28 {
				texts[e.Name] = golfNames(b.Bytes())
			}
		}
	}
	arc.Close()
	if level == nil {
		return fmt.Errorf("%s: no level in it", donor)
	}
	tmp := dir + ".new"
	os.RemoveAll(tmp)
	if err := os.MkdirAll(tmp, 0o755); err != nil {
		return err
	}
	defer os.RemoveAll(tmp)
	var wg sync.WaitGroup
	errs := make([]error, len(golfHoles))
	room := make(chan bool, max(1, min(4, runtime.NumCPU()/2)))
	for h := range golfHoles {
		wg.Add(1)
		go func() {
			defer wg.Done()
			room <- true
			defer func() { <-room }()
			say(fmt.Sprintf("Minigolf of the first game: hole %d ...", h+1))
			b, lines, err := convertGolf(src, level, h)
			if err == nil {
				files := map[string][]byte{levelName: b}
				for n, t := range texts {
					files[n] = t
				}
				err = iga.RepackFromArchive(donor, filepath.Join(tmp, golfHoles[h].level+".bld"), files)
			}
			if err == nil {
				err = os.WriteFile(filepath.Join(tmp, golfHoles[h].level+".golf"), []byte(strings.Join(lines, "\n")+"\n"), 0o644)
			}
			if err != nil {
				errs[h] = fmt.Errorf("hole %d: %w", h+1, err)
			}
		}()
	}
	wg.Wait()
	for _, e := range errs {
		if e != nil {
			return e
		}
	}
	if err := os.RemoveAll(dir); err != nil {
		return err
	}
	return os.Rename(tmp, dir)
}

const golfStamp = "made-from.txt"

// miniOn: the minigame menu of the title gets the golf holes and the shuffleboard of the first game as entries of their own (tools/content/build_title.py).
func (c Config) miniOn() bool { return c.FirstGame != "" && c.Variant == 1 && !c.demo }

// prepareGolf makes the holes when they are wanted and missing or made from other files, and removes them when they are switched off.
func prepareGolf(root string, c Config, say func(string)) error {
	dir := golfDir()
	if c.demo || c.Variant != 1 {
		return nil
	}
	if !c.miniOn() {
		return os.RemoveAll(dir)
	}
	stream, donor := mad1File(mad1Levels(c.FirstGame), "golf.stream"), filepath.Join(overrideDir(root, c), filepath.FromSlash(golfBase))
	if !exists(donor) {
		donor = filepath.Join(findGameDir(root, c), filepath.FromSlash(golfBase))
	}
	want, ok, err := madeFrom(dir, fmt.Sprintln("version", golfVersion), stream, donor)
	if ok || err != nil {
		return err
	}
	if err := makeGolf(stream, donor, dir, say); err != nil {
		return err
	}
	return os.WriteFile(filepath.Join(dir, golfStamp), []byte(want), 0o644)
}

// madeFrom tells whether the folder dir was made from these files; if not, its stamp is gone and has to be written again when dir is done.
func madeFrom(dir, version string, files ...string) (stamp string, ok bool, err error) {
	stamp = version
	for _, f := range files {
		st, err := iga.Stat(f)
		if err != nil {
			os.Remove(filepath.Join(dir, golfStamp))
			return "", false, err
		}
		stamp += fmt.Sprintln(f, st.Size(), st.ModTime().UnixNano())
	}
	if b, _ := os.ReadFile(filepath.Join(dir, golfStamp)); string(b) == stamp {
		return stamp, true, nil
	}
	os.Remove(filepath.Join(dir, golfStamp))
	return stamp, false, nil
}

// dome is the picture of the sky, the same for all holes.
func (s *golfSource) dome(w *m1Part) *rgba {
	if s.sky == nil {
		s.sky = storySky(w, s.tex)
	}
	return s.sky
}

// props are the models that stand around: a part of the world of their own, and boxes to bounce off.
func (s *golfSource) props() {
	low := map[string]string{}
	for _, n := range slices.Sorted(mapKeys(s.tex)) {
		low[strings.ToLower(n)] = n
	}
	w := &m1Part{}
	for _, a := range m1Placed(s.raw) {
		if a.model != "lemur_bus.dff" && a.model != "const_horse1.dff" && a.model != "toad.dff" {
			continue
		}
		m, base, mat := m1Model(s.raw, a.model), len(w.p), len(w.mat)
		r := mat3{{a.m[0], a.m[1], a.m[2]}, {a.m[4], a.m[5], a.m[6]}, {a.m[8], a.m[9], a.m[10]}}
		lo, hi := vec3{1e9, 1e9, 1e9}, vec3{-1e9, -1e9, -1e9}
		for i, p := range m.p {
			c := m.c[i]
			lo, hi = vmin(lo, p), vmax(hi, p)
			w.p, w.uv, w.c = append(w.p, p.mul(r).add(a.at())), append(w.uv, m.uv[i]), append(w.c, [4]uint8{c[0] / 2, c[1] / 2, c[2] / 2, c[3]})
		}
		for _, n := range m.mat {
			if k, ok := low[strings.ToLower(n)]; ok {
				n = k
			}
			w.mat = append(w.mat, n)
		}
		for _, t := range m.tri {
			w.tri = append(w.tri, [4]int{t[0] + base, t[1] + base, t[2] + base, t[3] + mat})
		}
		if a.model != "toad.dff" {
			var c [8]vec3
			for i := range c {
				p := lo
				for k, bit := range []int{1, 4, 2} { // x, y (up), z
					if i&bit != 0 {
						p[k] = hi[k]
					}
				}
				c[i] = p.mul(r).add(a.at())
			}
			s.solid = append(s.solid, c)
		}
	}
	s.parts["Props"] = w
}
