package main

// Which file goes into which .arc of an install, so that the same bytes are not stored several times:
//   - an archive whose files are all in another one is dropped and redirected to it (checked by content),
//   - voice lines repeated in 4 or more levels move to global.arc (the engine looks in the level's own .arc, then in global.arc),
//   - packs may add files.
// Nothing here writes; see install.go.

import (
	"crypto/md5"
	"fmt"
	"hash/crc32"
	"io"
	"maps"
	"os"
	"path"
	"path/filepath"
	"slices"
	"sort"
	"strings"
	"sync"

	"mad2launcher/iga"
)

const (
	streamDir    = "Content/Streams/win/"
	poolCopies   = 4  // move a voice line to global.arc when at least this many levels have it
	maxRedirects = 64 // the recomp's table size (native_redirect.h); it ignores the rest without a word
)

// arcRedirects: whole archives that another one takes in (from, to): files it has already are not stored again, the others are added. Every golf_* course -> Golf_minigame comes on top.
var arcRedirects = [][2]string{
	{"DivingLocation_IslandFever", "IslandFever"},
	{"DivingLocation_PrepareToLaunch", "IslandFever"},
	{"DivingLocation_Waterhole", "IslandFever"},
	{"RoP_MusicalChairs", "RitesOfPassage"},
	{"Minigame_HotDurian", "RitesOfPassage"},
	{"Prepare2Launch", "Prepare2Launch_Plane"}, // the two halves of a story level: one archive with everything either has (the .bld files are different levels)
	{"penguins2", "penguins"},
	{"MartyRace", "Waterhole"}, // the race was cut out of Waterhole: each carries the other's cutscenes
	{"DivingLocation_RitesOfPassage", "RitesOfPassage"},
}

type arcPlan struct {
	arcs      map[string][]iga.StoredEntry // archive (Content/Streams/win/X.arc) -> its files
	version   map[string]uint32
	redirects []PatchRedirect
	moved     int // voice lines now only in global.arc
}

// hasher remembers content hashes: the same entry is compared against several others.
type hasher struct {
	mu   sync.Mutex
	seen map[string][16]byte
}

func (h *hasher) sum(e iga.StoredEntry) ([16]byte, error) {
	if e.Data != nil {
		return md5.Sum(e.Data), nil
	}
	k := fmt.Sprint(e.Src, "|", e.Offset, "|", e.Size)
	h.mu.Lock()
	v, ok := h.seen[k]
	h.mu.Unlock()
	if ok {
		return v, nil
	}
	f, err := os.Open(e.Src)
	if err != nil {
		return v, err
	}
	defer f.Close()
	m := md5.New()
	if n, err := io.Copy(m, io.NewSectionReader(f, e.Offset, int64(e.Size))); err != nil || n != int64(e.Size) {
		return v, fmt.Errorf("%s: cannot read %s (%v)", e.Src, e.Name, err)
	}
	copy(v[:], m.Sum(nil))
	h.mu.Lock()
	h.seen[k] = v
	h.mu.Unlock()
	return v, nil
}

func (h *hasher) same(a, b iga.StoredEntry) (bool, error) {
	if a.Size != b.Size || !strings.EqualFold(a.Name, b.Name) {
		return false, nil
	}
	x, err := h.sum(a)
	if err != nil {
		return false, err
	}
	y, err := h.sum(b)
	return x == y, err
}

// warm hashes many entries with a few readers at once.
func (h *hasher) warm(list []iga.StoredEntry, cancel func() bool) error {
	sort.Slice(list, func(i, j int) bool {
		return list[i].Src < list[j].Src || list[i].Src == list[j].Src && list[i].Offset < list[j].Offset
	})
	ch, errs := make(chan iga.StoredEntry), make(chan error, 4)
	var wg sync.WaitGroup
	for range 4 {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for e := range ch {
				if cancel() {
					continue
				}
				if _, err := h.sum(e); err != nil {
					select {
					case errs <- err:
					default:
					}
				}
			}
		}()
	}
	for _, e := range list {
		ch <- e
	}
	close(ch)
	wg.Wait()
	if cancel() {
		return iga.ErrCancelled
	}
	select {
	case err := <-errs:
		return err
	default:
		return nil
	}
}

func byHash(list []iga.StoredEntry) map[uint32]iga.StoredEntry {
	m := make(map[uint32]iga.StoredEntry, len(list))
	for _, e := range list {
		m[e.CRC] = e
	}
	return m
}

// planArcs works out every .arc of the install. files maps "Content/Streams/win/X.arc" to the original file.
func planArcs(files map[string]string, packs []PatchPack, langs []langSource, cancel func() bool) (*arcPlan, error) {
	p := &arcPlan{arcs: map[string][]iga.StoredEntry{}, version: map[string]uint32{}}
	for rel, f := range files {
		a, err := iga.Open(f)
		if err != nil {
			return nil, fmt.Errorf("%s: %w", rel, err)
		}
		list, ok := a.StoredEntries()
		p.version[rel] = a.Header.Version
		a.Close()
		if !ok {
			return nil, fmt.Errorf("%s has compressed files, which is not expected in an .arc", rel)
		}
		p.arcs[rel] = list
	}
	global := streamDir + "global.arc"
	if p.arcs[global] == nil {
		return nil, fmt.Errorf("global.arc is missing")
	}
	p.addVoices(langs)
	h := &hasher{seen: map[string][16]byte{}}

	// 1. archives another one replaces
	type red struct {
		from, to string
		fromPack bool
	}
	var reds []red
	for _, pk := range packs {
		for _, r := range pk.Redirects {
			if strings.HasSuffix(strings.ToLower(r.From), ".arc") && r.From != r.To && p.arcs[r.From] != nil {
				reds = append(reds, red{r.From, r.To, true})
			}
		}
	}
	for _, r := range arcRedirects {
		reds = append(reds, red{streamDir + r[0] + ".arc", streamDir + r[1] + ".arc", false})
	}
	for rel := range p.arcs {
		if strings.HasPrefix(path.Base(rel), "golf_") {
			reds = append(reds, red{rel, streamDir + "Golf_minigame.arc", false})
		}
	}
	sort.SliceStable(reds, func(i, j int) bool { return reds[i].from < reds[j].from })
	var warm []iga.StoredEntry
	for _, r := range reds {
		if p.arcs[r.from] == nil || p.arcs[r.to] == nil {
			continue
		}
		to, gl := byHash(p.arcs[r.to]), byHash(p.arcs[global])
		for _, e := range p.arcs[r.from] {
			if t, ok := to[e.CRC]; ok {
				warm = append(warm, e, t)
			} else if t, ok := gl[e.CRC]; ok {
				warm = append(warm, e, t)
			}
		}
	}
	if err := h.warm(warm, cancel); err != nil {
		return nil, err
	}
	gone := map[string]bool{}
	for _, r := range reds {
		if p.arcs[r.from] == nil || p.arcs[r.to] == nil || gone[r.from] {
			continue
		}
		to, gl := byHash(p.arcs[r.to]), byHash(p.arcs[global])
		var add []iga.StoredEntry
		clash := ""
		for _, e := range p.arcs[r.from] {
			t, ok := to[e.CRC]
			if !ok {
				t, ok = gl[e.CRC]
			}
			if !ok {
				add = append(add, e)
				continue
			}
			same, err := h.same(e, t)
			if err != nil {
				return nil, err
			}
			if !same {
				clash = e.Name
			}
		}
		if clash != "" {
			if r.fromPack {
				return nil, fmt.Errorf("%s cannot stand in for %s: %s is different", path.Base(r.to), path.Base(r.from), clash)
			}
			continue // keep the archive as it is
		}
		p.arcs[r.to] = append(p.arcs[r.to], add...)
		gone[r.from] = true
		delete(p.arcs, r.from)
		if !r.fromPack { // the packs' own redirects are taken over whole by the installer
			p.redirects = append(p.redirects, PatchRedirect{From: r.from, To: r.to})
		}
	}

	// 2. voice lines that many levels have
	own := map[uint32][]iga.StoredEntry{}
	for _, rel := range slices.Sorted(maps.Keys(p.arcs)) { // in a fixed order: the same files must give the same archive every time
		if rel == global {
			continue
		}
		for _, e := range p.arcs[rel] {
			if strings.HasSuffix(strings.ToLower(e.Name), ".snds") {
				own[e.CRC] = append(own[e.CRC], e)
			}
		}
	}
	warm = warm[:0]
	for _, l := range own {
		if len(l) >= poolCopies {
			warm = append(warm, l...)
		}
	}
	if err := h.warm(warm, cancel); err != nil {
		return nil, err
	}
	gl := byHash(p.arcs[global])
	move := map[uint32]bool{}
	for _, crc := range slices.Sorted(maps.Keys(own)) {
		l := own[crc]
		if len(l) < poolCopies {
			continue
		}
		ok := true
		g, inGlobal := gl[crc]
		if inGlobal {
			l = append(l, g)
		}
		for _, e := range l[1:] {
			same, err := h.same(l[0], e)
			if err != nil {
				return nil, err
			}
			ok = ok && same
		}
		if ok {
			move[crc] = true
			if !inGlobal {
				p.arcs[global] = append(p.arcs[global], l[0])
			}
		}
	}
	p.moved = len(move)
	for rel, list := range p.arcs {
		if rel == global {
			continue
		}
		var keep []iga.StoredEntry
		for _, e := range list {
			if !move[e.CRC] {
				keep = append(keep, e)
			}
		}
		if len(keep) == 0 && len(list) > 0 {
			keep = list[:1] // the engine still opens the archive
		}
		p.arcs[rel] = keep
	}

	// 3. files the packs add
	for i := range packs {
		if err := p.addPackFiles(&packs[i]); err != nil {
			return nil, err
		}
	}
	return p, nil
}

// markShared marks what several archives have, for the pool. By name and size: the pool compares the contents, a wrong guess only lands there unshared.
func (p *arcPlan) markShared() {
	type key struct{ crc, size uint32 }
	n := map[key]int{}
	for _, l := range p.arcs {
		for _, e := range l {
			if e.SameAs == 0 {
				n[key{e.CRC, e.Size}]++
			}
		}
	}
	for _, l := range p.arcs {
		for i := range l {
			l[i].Shared = l[i].SameAs == 0 && n[key{l[i].CRC, l[i].Size}] > 1
		}
	}
}

func (p *arcPlan) addPackFiles(pk *PatchPack) error {
	for _, ad := range pk.Add {
		list, ok := p.arcs[ad.Archive]
		if !ok {
			return fmt.Errorf("%s: no %s to add %s to", pk.Name, ad.Archive, ad.Name)
		}
		have := byHash(list)
		if _, dup := have[ad.Hash]; dup {
			return fmt.Errorf("%s: %s already has %s", pk.Name, ad.Archive, ad.Name)
		}
		e := iga.StoredEntry{Name: ad.Name, CRC: ad.Hash}
		if ad.SameAs != 0 {
			o, ok := have[ad.SameAs]
			if !ok {
				return fmt.Errorf("%s: %s lacks the file %s is a copy of", pk.Name, ad.Archive, ad.Name)
			}
			e.Size, e.SameAs = o.Size, o.CRC
			if o.SameAs != 0 {
				e.SameAs = o.SameAs
			}
		} else {
			base := []byte{}
			if ad.Base != 0 {
				o, ok := have[ad.Base]
				if !ok || o.SameAs != 0 {
					return fmt.Errorf("%s: %s lacks the file %s is made from", pk.Name, ad.Archive, ad.Name)
				}
				var err error
				if base, err = storedData(o); err != nil {
					return err
				}
			}
			d, err := os.ReadFile(filepath.Join(pk.dir, ad.Delta))
			if err != nil {
				return err
			}
			if e.Data, err = applyDelta(base, d); err != nil {
				return fmt.Errorf("%s: %w", ad.Name, err)
			}
			if crc32.ChecksumIEEE(e.Data) != ad.DstCRC32 {
				return fmt.Errorf("%s: wrong checksum", ad.Name)
			}
			e.Size = uint32(len(e.Data))
		}
		p.arcs[ad.Archive] = append(p.arcs[ad.Archive], e)
	}
	return nil
}

func storedData(e iga.StoredEntry) ([]byte, error) {
	if e.Data != nil {
		return e.Data, nil
	}
	f, err := os.Open(e.Src)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	b := make([]byte, e.Size)
	_, err = f.ReadAt(b, e.Offset)
	return b, err
}
