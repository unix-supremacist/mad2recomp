package main

import (
	"math"
	"math/rand"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"testing"
	"time"
)

// With MAD1_GAME (first game) and MAD2_WATERHOLE (Waterhole.bld): converts every story level (MAD2_STORY_ONLY: one) into MAD2_STORY_OUT/<key>.
func TestStoryConvert(t *testing.T) {
	dir, donor, out := os.Getenv("MAD1_GAME"), os.Getenv("MAD2_WATERHOLE"), os.Getenv("MAD2_STORY_OUT")
	if dir == "" || donor == "" {
		t.Skip("no games given")
	}
	if out == "" {
		out = t.TempDir()
	}
	var wg sync.WaitGroup
	room := make(chan bool, 4)
	for _, lv := range storyLevels {
		if only := os.Getenv("MAD2_STORY_ONLY"); only != "" && only != lv.key {
			continue
		}
		wg.Add(1)
		go func() {
			defer wg.Done()
			room <- true
			defer func() { <-room }()
			t0 := time.Now()
			notes, err := makeStory(mad1File(mad1Levels(dir), lv.stream+".stream"), donor, filepath.Join(out, lv.key), lv)
			if err != nil {
				t.Errorf("%s: %v", lv.key, err)
				return
			}
			t.Logf("%s %.1fs\n%s", lv.key, time.Since(t0).Seconds(), notes)
		}()
	}
	wg.Wait()
}

// Every triangle must be in the search tree exactly once and inside the boxes on the way to it, also in trees with far jumps.
func TestMoppFine(t *testing.T) {
	r := rand.New(rand.NewSource(1))
	var v []vec3
	var tri [][3]int
	for range 30000 {
		p, n := vec3{r.Float64() * 1500, r.Float64() * 60, r.Float64() * 900}, len(v)
		v = append(v, p, p.add(vec3{r.Float64() * 4, r.Float64(), 0}), p.add(vec3{0, r.Float64(), r.Float64() * 4}))
		tri = append(tri, [3]int{n, n + 1, n + 2})
	}
	for _, slack := range []float64{0, .3} {
		code, org, scale := moppFine(v, tri, slack)
		if len(code) < 1<<17 {
			t.Fatal("too small to test the far jumps")
		}
		seen := make([]int, len(tri))
		var walk func(pc int, o vec3, st float64, lo, hi vec3)
		walk = func(pc int, o vec3, st float64, lo, hi vec3) {
			for {
				switch c := int(code[pc]); {
				case c >= 1 && c <= 4:
					for k := range 3 {
						o[k] += float64(code[pc+1+k]) * st
					}
					st /= float64(int(1) << c)
					pc += 4
				case c == 7:
					pc += 4 + int(code[pc+1])<<16 + int(code[pc+2])<<8 + int(code[pc+3])
				case c >= 0x26 && c <= 0x28:
					k := c - 0x26
					lo[k], hi[k] = max(lo[k], o[k]+st*float64(code[pc+1])), min(hi[k], o[k]+st*float64(code[pc+2]))
					pc += 3
				case c >= 0x10 && c <= 0x12 || c >= 0x23 && c <= 0x25:
					k, a, b := c&3, pc+4, pc+4+int(code[pc+3])
					if c >= 0x23 {
						k, a, b = c-0x23, pc+7+int(code[pc+3])<<8+int(code[pc+4]), pc+7+int(code[pc+5])<<8+int(code[pc+6])
					}
					l2, h2 := lo, hi
					h2[k], l2[k] = min(hi[k], o[k]+st*float64(code[pc+1])), max(lo[k], o[k]+st*float64(code[pc+2]))
					walk(b, o, st, l2, hi)
					pc, hi = a, h2
				case c >= 0x30 && c <= 0x4f || c == 0x51:
					i := c - 0x30
					if c == 0x51 {
						i = int(code[pc+1])<<8 + int(code[pc+2])
					}
					seen[i]++
					for _, j := range tri[i] {
						for k := range 3 {
							if v[j][k] < lo[k] || v[j][k] > hi[k] {
								t.Fatalf("triangle %d sticks out of its box", i)
							}
						}
					}
					return
				default:
					t.Fatalf("code %02x at %d", c, pc)
				}
			}
		}
		walk(0, org, 65536/scale, vec3{math.Inf(-1), math.Inf(-1), math.Inf(-1)}, vec3{math.Inf(1), math.Inf(1), math.Inf(1)})
		for i, n := range seen {
			if n != 1 {
				t.Fatalf("triangle %d found %d times", i, n)
			}
		}
	}
}

func TestStoryBadFiles(t *testing.T) {
	if _, _, _, err := convertStory(make([]byte, 5000), make([]byte, 5000), storyLevels[0]); err == nil {
		t.Fatal("empty files were taken")
	}
}

// The row goes through all levels and back to Off, needs the first game's folder, and only a finished level changes how the game starts.
func TestStorySwitch(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	t.Setenv("MAD2_MAD1LEVEL", "")
	t.Setenv("MAD2_SAVE_DIR", "")
	u := newTestUI(t, "#!/bin/sh\n")
	if u.adjust(rStory, 1); u.cfg.Story != "" || u.value(rStory) != "Off" {
		t.Fatal("on without a first game")
	}
	first := t.TempDir()
	for _, f := range []string{"beach.stream", "lemurs.stream", "kingofny.stream"} {
		os.WriteFile(filepath.Join(first, f), make([]byte, 5000), 0o644)
	}
	u.cfg.FirstGame, u.cfg.Variant, u.cfg.GameDir = first, 1, t.TempDir()
	if u.adjust(rStory, -1); u.cfg.Story != storyLevels[len(storyLevels)-3].key || !storyLevels[len(storyLevels)-3].play() {
		t.Fatalf("left of Off is %q", u.cfg.Story)
	}
	u.adjust(rStory, 1)
	if u.adjust(rStory, 1); u.value(rStory) != "King of New York" {
		t.Fatal(u.value(rStory))
	}
	donor := filepath.Join(u.cfg.GameDir, filepath.FromSlash(storyBase))
	os.MkdirAll(filepath.Dir(donor), 0o755)
	os.WriteFile(donor, []byte("nothing"), 0o644)
	if err := prepareStory(u.root, u.cfg, func(string) {}); err == nil || u.cfg.storyReady() {
		t.Fatal("broken files were taken")
	}
	look := func() string {
		env, err := launchEnv(u.root, u.cfg)
		if err != nil {
			t.Fatal(err)
		}
		return strings.Join(env, "\n") + "\n"
	}
	if e := look(); strings.Contains(e, "MAD2_MAD1LEVEL="+storyDir()) || strings.Contains(e, "first-game-saves") {
		t.Fatal("a level that is not there is used")
	}
	os.MkdirAll(storyLevelDir("kingofny"), 0o755)
	os.WriteFile(filepath.Join(storyLevelDir("kingofny"), golfStamp), nil, 0o644)
	if e := look(); !strings.Contains(e, "MAD2_MAD1LEVEL="+storyLevelDir("kingofny")+"\n") || !strings.Contains(e, "MAD2_SAVE_DIR="+filepath.Join(stateDir(), "first-game-saves", "kingofny")+"\n") {
		t.Fatal("the level is not used")
	}
	u.cfg.Story = ""
	if err := prepareStory(u.root, u.cfg, func(string) {}); err != nil || exists(storyDir()) {
		t.Fatal("still there after switching it off", err)
	}
}

// The story goes on in order, the end of the last level and the boards lead nowhere; only the levels in use stay on the disk.
func TestStoryFollows(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	n, k := 1, "kingofny"
	for ; storyNext(k) != nil; n++ {
		if _, ok := storyEnds[k]; !ok {
			t.Fatalf("%s has no end", k)
		}
		k = storyNext(k).key
	}
	if n != 12 || k != "battle" || storyNext("shuffle") != nil {
		t.Fatal(n, k)
	}
	for n, k = 1, "kingofnyplay"; storyNext(k) != nil; n++ {
		if k = storyNext(k).key; !storyOf(k).play() {
			t.Fatal("from a played level to one for exploring:", k)
		}
	}
	if n != 11 || k != "battleplay" {
		t.Fatal(n, k)
	}
	for _, d := range []string{"beach", "rescue", "Waterhole.bld"} {
		os.MkdirAll(storyLevelDir(d), 0o755)
	}
	if err := storyKeepOnly("beach"); err != nil || !exists(storyLevelDir("beach")) || exists(storyLevelDir("rescue")) || exists(storyLevelDir("Waterhole.bld")) {
		t.Fatal("wrong ones removed", err)
	}
	if of, n := storyGroups(5, [][2]int{{3, 1}, {4, 3}}); n != 3 || of[1] != of[3] || of[4] != of[1] || of[0] == of[1] {
		t.Fatal(of, n)
	}
}
