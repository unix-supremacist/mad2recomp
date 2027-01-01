package main

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"time"

	"mad2launcher/iga"
)

// ---- files ----

// storyDir holds a folder for every level that is made; the runtime goes from one to its neighbour at the end of a level and writes the name of
// the one it is in to the file "now".
func storyDir() string { return filepath.Join(stateDir(), "first-game-level") }

func storyLevelDir(key string) string { return filepath.Join(storyDir(), key) }

// makeStory writes Waterhole.bld and Waterhole.area into dir; donor = Waterhole.bld as the game gets it (with the patches).
func makeStory(stream, donor, dir string, lv storyLevel) (string, error) {
	raw, err := os.ReadFile(stream)
	if err != nil {
		return "", err
	}
	arc, err := iga.Open(donor)
	if err != nil {
		return "", err
	}
	var level bytes.Buffer
	name := ""
	for i, e := range arc.Entries {
		if strings.EqualFold(filepath.Base(e.Name), "level.bld") {
			if name, err = e.Name, arc.ExtractFile(i, &level); err != nil {
				break
			}
		}
	}
	arc.Close()
	if err == nil && name == "" {
		err = errors.New("no level in it")
	}
	if err != nil {
		return "", fmt.Errorf("%s: %w", donor, err)
	}
	b, lines, notes, err := convertStory(raw, level.Bytes(), lv)
	if err != nil {
		return "", err
	}
	tmp := dir + ".new"
	os.RemoveAll(tmp)
	if err := os.MkdirAll(tmp, 0o755); err != nil {
		return "", err
	}
	defer os.RemoveAll(tmp)
	if err := iga.RepackFromArchive(donor, filepath.Join(tmp, "Waterhole.bld"), map[string][]byte{name: b}); err != nil {
		return "", err
	}
	if err := os.WriteFile(filepath.Join(tmp, "Waterhole.area"), []byte(strings.Join(lines, "\n")+"\n"), 0o644); err != nil {
		return "", err
	}
	if lv.key == "rave" || lv.play() {
		n, err := writeKit(raw, stream, tmp)
		if err != nil {
			return "", err
		}
		notes += n
	}
	if lv.key == "shuffle" {
		clips, err := mad1ClipFile(filepath.Dir(stream), shuffleClips())
		if err != nil {
			return "", err
		}
		hud, err := shuffleHUD(m1Textures(raw))
		if err != nil {
			return "", err
		}
		music, _ := os.ReadFile(filepath.Join(filepath.Dir(filepath.Dir(stream)), "Streams", "Music", "shuffleAudioStreamMU.rws")) // plays without it too
		speech, _ := os.ReadFile(mad1File(filepath.Join(filepath.Dir(filepath.Dir(stream)), "Streams", "US"), "shuffleAudioStreamUS.rws"))
		if kit, err := shuffleRiderKit(raw); err != nil { // the four friends play without the others too
			notes += fmt.Sprintf("no riders of the first game: %v\n", err)
		} else if err := os.WriteFile(filepath.Join(tmp, "Waterhole.riders"), kit, 0o644); err != nil {
			return "", err
		}
		if snd, err := shuffleSounds(raw, music, speech); err != nil {
			notes += fmt.Sprintf("no sounds: %v\n", err)
		} else if err := os.WriteFile(filepath.Join(tmp, "Waterhole.snd"), snd, 0o644); err != nil {
			return "", err
		}
		if err := errors.Join(os.WriteFile(filepath.Join(tmp, "Waterhole.anim"), clips, 0o644), os.WriteFile(filepath.Join(tmp, "Waterhole.hud"), hud, 0o644)); err != nil {
			return "", err
		}
	}
	if err := os.RemoveAll(dir); err != nil {
		return "", err
	}
	return notes, os.Rename(tmp, dir)
}

// story is the chosen level, nil = the usual game.
func (c Config) story() *storyLevel {
	if l := storyOf(c.Story); l == nil || l.mini() || c.FirstGame == "" || c.Variant != 1 || c.demo {
		return nil
	}
	return storyOf(c.Story)
}

func (c Config) storyReady() bool {
	return c.story() != nil && exists(filepath.Join(storyLevelDir(c.Story), golfStamp))
}

// makeStoryLevel makes one level when it is missing or made from other files.
func makeStoryLevel(root string, c Config, lv *storyLevel, say func(string)) error {
	return makeStoryIn(storyLevelDir(lv.key), root, c, lv, say)
}

// shuffleDir: the shuffleboard is not one of the story levels, it has an entry in the minigame menu (native_mad1level.h).
func shuffleDir() string { return filepath.Join(stateDir(), "first-game-shuffle") }

func prepareShuffle(root string, c Config, say func(string)) error {
	if c.demo || c.Variant != 1 {
		return nil
	}
	if !c.miniOn() {
		return os.RemoveAll(shuffleDir())
	}
	return makeStoryIn(shuffleDir(), root, c, storyOf("shuffle"), say)
}

// Lemur Rave, the same way; played by the first game's own scripts (native_mad1play.h).
func raveDir() string { return filepath.Join(stateDir(), "first-game-rave") }

func prepareRave(root string, c Config, say func(string)) error {
	if c.demo || c.Variant != 1 {
		return nil
	}
	if !c.miniOn() {
		return os.RemoveAll(raveDir())
	}
	return makeStoryIn(raveDir(), root, c, storyOf("rave"), say)
}

func makeStoryIn(dir, root string, c Config, lv *storyLevel, say func(string)) error {
	stream, donor := mad1File(mad1Levels(c.FirstGame), lv.stream+".stream"), filepath.Join(overrideDir(root, c), filepath.FromSlash(storyBase))
	if !exists(donor) {
		donor = filepath.Join(findGameDir(root, c), filepath.FromSlash(storyBase))
	}
	version, from := fmt.Sprintln("version", storyVersion+storyNewer[lv.key], lv.key), []string{stream, donor}
	if lv.key == "rave" { // with this game's songs (rave.go), where they are there
		if bld, arc := raveFiles(findGameDir(root, c)); existsArchive(bld) && existsArchive(arc) {
			version, from = version+"songs 1\n", append(from, bld, arc)
		}
	}
	stamp, ok, err := madeFrom(dir, version, from...)
	if ok || err != nil {
		return err
	}
	say("Making " + lv.name + " from the first game ...")
	if err := os.MkdirAll(filepath.Dir(dir), 0o755); err != nil {
		return err
	}
	if _, err := makeStory(stream, donor, dir, *lv); err != nil {
		return err
	}
	if len(from) > 2 {
		if err := addSongs(stream, findGameDir(root, c), filepath.Join(dir, "Waterhole.kit")); err != nil { // the rave plays without them
			say("Mad2's songs are not in " + lv.name + ": " + err.Error())
		}
	}
	return os.WriteFile(filepath.Join(dir, golfStamp), []byte(stamp), 0o644)
}

// storyKeepOnly removes the levels that are not in keep (and what older versions left): each one is 80 MB.
func storyKeepOnly(keep ...string) error {
	list, _ := os.ReadDir(storyDir())
	for _, e := range list {
		if !slices.Contains(keep, e.Name()) {
			if err := os.RemoveAll(filepath.Join(storyDir(), e.Name())); err != nil {
				return err
			}
		}
	}
	return nil
}

// prepareStory makes the chosen level and the one its end leads to.
func prepareStory(root string, c Config, say func(string)) error {
	if c.demo || c.Variant != 1 {
		return nil
	}
	lv := c.story()
	if lv == nil {
		return os.RemoveAll(storyDir())
	}
	keep, later := []string{lv.key}, make(chan error, 1)
	if next := storyNext(lv.key); next != nil {
		keep = append(keep, next.key)
		go func() { later <- makeStoryLevel(root, c, next, func(string) {}) }()
	} else {
		later <- nil
	}
	err := makeStoryLevel(root, c, lv, say)
	if err2 := <-later; err == nil && err2 != nil { // the level can be played without it
		say("The level after " + lv.name + " not made: " + err2.Error())
	}
	return errors.Join(err, storyKeepOnly(keep...))
}

// followStory runs while the game does: it always has the level after the one that is being played ready.
func followStory(root string, c Config, over <-chan struct{}) {
	if !c.storyReady() {
		return
	}
	tick := time.NewTicker(2 * time.Second)
	defer tick.Stop()
	done := c.Story
	for {
		select {
		case <-over:
			return
		case <-tick.C:
		}
		b, _ := os.ReadFile(filepath.Join(storyDir(), "now"))
		at := storyOf(strings.TrimSpace(string(b)))
		if at == nil || at.key == done {
			continue
		}
		done = at.key
		keep := []string{c.Story, at.key, "now"}
		if first := storyNext(c.Story); first != nil {
			keep = append(keep, first.key)
		}
		next := storyNext(at.key)
		if next != nil {
			keep = append(keep, next.key)
		}
		storyKeepOnly(keep...)
		if next != nil {
			makeStoryLevel(root, c, next, func(string) {}) // without it the end of the level leads nowhere
		}
	}
}

// evenLight: the first game's worlds are not lit, their colors have the light in them (picture * color * 2 is what one sees). The first light of the
// materials becomes white and the same from all sides, adding up to 1; about half of it is missing in a shadow.
func evenLight(l *gLevel, d []byte) {
	at := map[int]string{}
	for q := range l.fix6 {
		if a := l.ptr(q); a != 0 && (l.class(a) == "igVec3fValue" || l.class(a) == "igFloatValue") {
			for z := q - 12; z <= q+12; z += 4 {
				if l.fix4[z] && l.word(z) < len(l.str) && l.str[l.word(z)] != "" {
					at[a] = l.str[l.word(z)]
				}
			}
		}
	}
	for _, a := range l.find("igShaderConstantVector") { // every material has its own idea of light
		if l.name(a) == "TFBMulti.psp_normalMapFactors" {
			pf32(d, a+0x20, 0)
			pf32(d, a+0x24, 1)
		}
	}
	want := map[string]float64{"ambientLevel": 0, "contrast": 1, "lightColor": .72, "fillColor": .72, "fillAngle": 1, "ambientColor": .28}
	done := map[string]bool{}
	for _, a := range slices.Sorted(mapKeys(at)) { // the first of each name; later ones are other lights
		if v, ok := want[at[a]]; ok && !done[at[a]] {
			done[at[a]] = true
			for k := range map[string]int{"igFloatValue": 1, "igVec3fValue": 3}[l.class(a)] {
				pf32(d, a+8+4*k, v)
			}
		}
	}
	if len(done) != len(want) {
		golfFail("the light of the materials was not found")
	}
}
