package main

// Install: writes a compact game folder of the user's choice from an original retail copy. The patch packs are built in, voice lines
// repeated in many levels are stored once, minigames and golf courses that another file already contains are left out (redirects), and
// the demo's levels are rebuilt from the retail ones. The original folder is only read.
//
// <folder>/mad2-install.json lists the finished files, so an interrupted install continues where it stopped and an update only
// rewrites what changed. It also carries the redirects, which the launcher hands to the recomp at every start.

import (
	"encoding/json"
	"errors"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path"
	"path/filepath"
	"slices"
	"sort"
	"strings"
	"sync"

	"mad2launcher/iga"
)

const installFile = "mad2-install.json"

// retailLevels are the files a retail copy has in Content/Streams/win, without extension
// (the 11 golf_* courses come on top). Anything else in that folder (backups,
// demo files, mod leftovers) is not copied.
var retailLevels = strings.Fields(`animal_chess BraveNewWild Card_Match_Game ConvoyChase Credits Dam_Busters DivingLocation_IslandFever
DivingLocation_PrepareToLaunch DivingLocation_RitesOfPassage DivingLocation_Waterhole DrMelman DutyFree FixThePlane global
Golf_minigame HungryHippo IslandFever map MartyRace Minigame_Diving_Location_Menu Minigame_HotDurian Morts_Adventure
MultiplayerTourneyFinish penguins penguins2 Prepare2Launch Prepare2Launch_Plane RitesOfPassage RoP_MusicalChairs Soccer title
VolcanoRave Watercaves Waterhole Wooing_Gloria`)

const noArcLevel = "MultiplayerTourneyFinish" // the one level without an .arc

// looseFiles: the game lists the two plugin folders at start and crashes when their files are not there (the recomp has the code itself).
var looseFiles = strings.Fields(`rtplugins/ActorRTLib.dll rtplugins/animalChessRTLib.dll rtplugins/LightRTLib.dll rtplugins/PlacementRTLib.dll
rtplugins/SpriteRTLib.dll rtplugins/ViewportRTLib.dll commonplugins/havokLinkCommonLib.dll commonplugins/ParticleRTLib.dll
commonplugins/SoundRTLib.dll shaders/black.png shaders/checker.png shaders/gray.png shaders/normalflat.png shaders/white.png`)

type installedFile struct {
	Size  int64  `json:"size"`
	Stamp string `json:"stamp"` // what it was made from
}

type installInfo struct {
	Source    string                   `json:"source"`
	Complete  bool                     `json:"complete"`
	Packs     []string                 `json:"packs"`
	Redirects []PatchRedirect          `json:"redirects"`
	Files     map[string]installedFile `json:"files"`
	Languages []string                 `json:"languages,omitempty"` // languages added to retail's seven (tags), and the copies they came from
}

// readInstall returns nil when dir is not an install made by this launcher.
func readInstall(dir string) *installInfo {
	if dir == "" {
		return nil
	}
	b, err := os.ReadFile(filepath.Join(dir, installFile))
	if err != nil {
		return nil
	}
	var in installInfo
	if json.Unmarshal(b, &in) != nil {
		return nil
	}
	if in.Files == nil {
		in.Files = map[string]installedFile{}
	}
	return &in
}

func (in *installInfo) write(dir string) error {
	b, err := json.MarshalIndent(in, "", " ")
	if err != nil {
		return err
	}
	f := filepath.Join(dir, installFile)
	if err := os.WriteFile(f+".part", b, 0o644); err != nil {
		return err
	}
	return finishFile(f+".part", f)
}

func (in *installInfo) hasDemo() bool {
	_, ok := in.Files[streamDir+"title_Demo.bld"+iga.PiecesExt]
	_, old := in.Files[streamDir+"title_Demo.bld"]
	return ok || old
}

// finishFile puts a completely written file under its real name.
func finishFile(tmp, dst string) error {
	f, err := os.OpenFile(tmp, os.O_RDWR, 0)
	if err != nil {
		return err
	}
	err = f.Sync()
	if e := f.Close(); err == nil {
		err = e
	}
	if err != nil {
		return err
	}
	return os.Rename(tmp, dst)
}

func installPacks(root string) []PatchPack {
	var out []PatchPack
	for _, p := range loadPacks(root) {
		if p.Game == "" || strings.EqualFold(p.Game, "retail") {
			out = append(out, p)
		}
	}
	return out
}

func isEmptyDir(d string) bool {
	e, err := os.ReadDir(d)
	return err != nil && os.IsNotExist(err) || err == nil && len(e) == 0
}

// installTarget is where an install really goes when the user picks dir: a folder with other things in it gets a subfolder.
func installTarget(dir string) string {
	if dir == "" || isEmptyDir(dir) || readInstall(dir) != nil {
		return dir
	}
	return filepath.Join(dir, "Madagascar 2 Recomp")
}

func realPath(p string) string {
	a, err := filepath.Abs(p)
	if err != nil {
		return p
	}
	for d, rest := a, ""; ; { // the folder may not exist yet: resolve the part that does
		if r, err := filepath.EvalSymlinks(d); err == nil {
			return filepath.Join(r, rest)
		}
		up := filepath.Dir(d)
		if up == d {
			return a
		}
		d, rest = up, filepath.Join(filepath.Base(d), rest)
	}
}

func inside(dir, parent string) bool {
	r, err := filepath.Rel(parent, dir)
	return err == nil && r != ".." && !strings.HasPrefix(r, ".."+string(filepath.Separator))
}

// installSource is the original retail folder for an install: the configured one, or what the configured install was made from.
func installSource(root string, c Config) string {
	c.Variant = 1
	gd := findGameDir(root, c)
	if in := readInstall(gd); in != nil {
		return in.Source
	}
	return gd
}

// installTask makes one file. size is the expected size (for progress and the free-space check).
type installTask struct {
	rel   string
	stamp string
	size  int64
	run   func(tmp string, pool *iga.Pool) error
	first bool // patched files go first: they check that this is the right game version
}

type installProgress func(done, total int64, now string)

// sourceFiles maps the names retailLevels stands for to the real files (whatever their case), and names what is missing.
func sourceFiles(src string) (map[string]string, error) {
	dir := src
	for _, want := range strings.Split(strings.Trim(streamDir, "/"), "/") {
		next := ""
		ents, _ := os.ReadDir(dir)
		for _, e := range ents {
			if strings.EqualFold(e.Name(), want) {
				next = filepath.Join(dir, e.Name())
			}
		}
		if next == "" {
			return nil, fmt.Errorf("%s has no %s folder: choose the folder of an original retail copy", src, strings.Trim(streamDir, "/"))
		}
		dir = next
	}
	return streamFiles(src, dir)
}

// streamFiles is sourceFiles for the folder that holds the .bld and .arc files; src is only named in errors.
func streamFiles(src, dir string) (map[string]string, error) {
	ents, err := os.ReadDir(dir)
	if err != nil {
		return nil, err
	}
	have := map[string]string{}
	var golf []string
	for _, e := range ents {
		l := strings.ToLower(e.Name())
		have[l] = e.Name()
		if strings.HasPrefix(l, "golf_") && strings.HasSuffix(l, ".bld") && l != "golf_minigame.bld" {
			golf = append(golf, strings.TrimSuffix(e.Name(), filepath.Ext(e.Name())))
		}
	}
	out := map[string]string{}
	var missing []string
	if len(golf) != 11 {
		missing = append(missing, fmt.Sprintf("golf courses (%d of 11 found)", len(golf)))
	}
	for _, l := range append(append([]string{}, retailLevels...), golf...) {
		for _, x := range []string{".bld", ".arc"} {
			if l == noArcLevel && x == ".arc" {
				continue
			}
			n, ok := have[strings.ToLower(l+x)]
			if !ok {
				missing = append(missing, l+x)
				continue
			}
			out[streamDir+l+x] = filepath.Join(dir, n)
		}
	}
	if len(missing) > 0 {
		if len(missing) > 4 {
			missing = append(missing[:4], fmt.Sprintf("and %d more", len(missing)-4))
		}
		return nil, fmt.Errorf("%s is not a complete retail copy, missing: %s", src, strings.Join(missing, ", "))
	}
	return out, nil
}

func fileStamp(f string) (string, int64, error) {
	st, err := os.Stat(f)
	if err != nil {
		return "", 0, err
	}
	return fmt.Sprint(filepath.Base(f), st.Size(), st.ModTime().UnixNano()), st.Size(), nil
}

func stampOf(parts ...string) string {
	return fmt.Sprintf("%08x", crc32.ChecksumIEEE([]byte(strings.Join(parts, "|"))))
}

// planInstall lists every file of the install and the redirects that go with it.
func planInstall(root, src string, langs []langSource, cancel func() bool) ([]installTask, []PatchRedirect, []string, error) {
	fail := func(err error) ([]installTask, []PatchRedirect, []string, error) { return nil, nil, nil, err }
	files, err := sourceFiles(src)
	if err != nil {
		return fail(err)
	}
	packs := installPacks(root)
	if len(packs) == 0 {
		return fail(fmt.Errorf("the patches folder is missing next to the recomp (%s)", filepath.Join(root, "patches")))
	}
	var langPack *PatchPack
	if i := slices.IndexFunc(packs, func(p PatchPack) bool { return p.Name == langPackName }); i >= 0 {
		lp := packs[i]
		langPack, packs = &lp, slices.Delete(slices.Clone(packs), i, i+1)
	}
	if len(langs) > 0 {
		if langPack == nil {
			return fail(fmt.Errorf("patches/%s has no patch.json", langPackName))
		}
		if err := checkLangPack(langPack, packs); err != nil {
			return fail(err)
		}
	}
	var tasks []installTask
	var redirects []PatchRedirect
	var packNames []string
	drop := map[string]bool{} // levels a pack folded into another one
	edits := map[string]map[string][]packFile{}
	for i := range packs {
		p := &packs[i]
		packNames = append(packNames, p.Name)
		for _, r := range p.Redirects {
			redirects = append(redirects, r)
			if r.From != r.To && strings.HasSuffix(strings.ToLower(r.From), ".bld") {
				drop[r.From] = true
			}
		}
		for _, f := range p.Files {
			if files[f.Archive] == "" {
				return fail(fmt.Errorf("%s changes %s, which a retail copy does not have", p.Name, f.Archive))
			}
			if edits[f.Archive] == nil {
				edits[f.Archive] = map[string][]packFile{}
			}
			edits[f.Archive][f.Entry] = append(edits[f.Archive][f.Entry], packFile{f, p})
		}
	}

	// levels
	arcs := map[string]string{}
	for rel, f := range files {
		if strings.HasSuffix(rel, ".arc") {
			arcs[rel] = f
			continue
		}
		if drop[rel] {
			continue
		}
		st, size, err := fileStamp(f)
		if err != nil {
			return fail(err)
		}
		ed := edits[rel]
		texts, textStamp, err := textsFor(rel, rel, langs, langPack)
		if err != nil {
			return fail(err)
		}
		if ed == nil && len(texts) == 0 {
			tasks = append(tasks, installTask{rel: rel + iga.PiecesExt, stamp: stampOf("copy", st), size: size, run: func(tmp string, pool *iga.Pool) error { return piecesArchive(f, tmp, nil, nil, pool, cancel) }})
			continue
		}
		tasks = append(tasks, installTask{rel: rel + iga.PiecesExt, stamp: stampOf("patch", st, editStamp(ed)+textStamp), first: ed != nil, size: size, run: func(tmp string, pool *iga.Pool) error {
			repl, err := patchedEntries(src, f, rel, ed)
			if err != nil {
				return err
			}
			add, err := loadTexts(texts)
			if err != nil {
				return err
			}
			return piecesArchive(f, tmp, repl, add, pool, cancel)
		}})
	}
	for i := range packs {
		p := &packs[i]
		for _, c := range p.Create {
			f := files[c.Container]
			if f == "" {
				return fail(fmt.Errorf("%s needs %s", p.Name, c.Container))
			}
			st, size, err := fileStamp(f)
			if err != nil {
				return fail(err)
			}
			ed := map[string][]packFile{}
			for _, x := range c.Files {
				ed[x.Entry] = append(ed[x.Entry], packFile{x, p})
			}
			texts, textStamp, err := textsFor(c.Archive, c.Container, langs, langPack)
			if err != nil {
				return fail(err)
			}
			tasks = append(tasks, installTask{rel: c.Archive + iga.PiecesExt, stamp: stampOf("create", st, editStamp(ed)+textStamp), first: true, size: size, run: func(tmp string, pool *iga.Pool) error {
				a, err := iga.Open(f)
				if err != nil {
					return err
				}
				n := len(a.Entries)
				a.Close()
				repl, err := patchedEntries(src, f, c.Container, ed)
				if err != nil {
					return err
				}
				if len(repl) != n {
					return fmt.Errorf("the pack makes %d of the %d files", len(repl), n)
				}
				add, err := loadTexts(texts)
				if err != nil {
					return err
				}
				return piecesArchive(f, tmp, repl, add, pool, cancel)
			}})
		}
	}

	// streamed files
	plan, err := planArcs(arcs, packs, langs, cancel)
	if err != nil {
		return fail(err)
	}
	redirects = append(redirects, plan.redirects...)
	if len(redirects) > maxRedirects {
		return fail(fmt.Errorf("%d redirects are needed, the recomp takes %d", len(redirects), maxRedirects))
	}
	plan.markShared()
	for rel, list := range plan.arcs {
		h := crc32.NewIEEE()
		stamps := map[string]string{}
		for _, e := range list {
			if i := slices.IndexFunc(langs, func(l langSource) bool { return l.path == e.Src }); i >= 0 {
				stamps[e.Src] = fmt.Sprint(langs[i].tag, langs[i].sum)
			} else if e.Src != "" && stamps[e.Src] == "" {
				if stamps[e.Src], _, err = fileStamp(e.Src); err != nil {
					return fail(err)
				}
			}
			fmt.Fprintln(h, e.Name, e.CRC, e.Size, stamps[e.Src], e.Offset, e.SameAs, crc32.ChecksumIEEE(e.Data))
		}
		v := plan.version[rel]
		tasks = append(tasks, installTask{rel: rel + iga.PiecesExt, stamp: stampOf("arc", fmt.Sprint(v, h.Sum32())), size: iga.StoredSize(list), run: func(tmp string, pool *iga.Pool) error {
			return pool.WriteArc(tmp, v, list, cancel)
		}})
	}

	// loose files
	for i := range packs {
		p := &packs[i]
		for _, m := range p.Make {
			var b []byte // no source: the pack has all of it (any Mad2.exe will do, also a no-CD one)
			if m.From != "" {
				if b, err = os.ReadFile(filepath.Join(src, m.From)); err != nil {
					return fail(fmt.Errorf("%s is missing from %s", m.From, src))
				}
			}
			out, err := p.patch(src, m.Path, b, PatchFile{SrcCRC32: m.SrcCRC32, DstCRC32: m.DstCRC32, Delta: m.Delta})
			if err != nil {
				return fail(err)
			}
			tasks = append(tasks, installTask{rel: m.Path, stamp: stampOf("make", fmt.Sprint(m.DstCRC32)), size: int64(len(out)), run: func(tmp string, pool *iga.Pool) error {
				return os.WriteFile(tmp, out, 0o755)
			}})
		}
	}
	for _, rel := range looseFiles {
		f := filepath.Join(src, filepath.FromSlash(rel))
		st, size, err := fileStamp(f)
		if err != nil {
			return fail(fmt.Errorf("%s is not a complete retail copy, missing: %s", src, rel))
		}
		tasks = append(tasks, installTask{rel: rel, stamp: stampOf("copy", st), size: size, run: func(tmp string, pool *iga.Pool) error { return copyChecked(f, tmp, cancel) }})
	}
	sort.Slice(tasks, func(i, j int) bool {
		if tasks[i].first != tasks[j].first {
			return tasks[i].first
		}
		return tasks[i].size > tasks[j].size
	})
	return tasks, redirects, packNames, nil
}

func editStamp(ed map[string][]packFile) string {
	var parts []string
	for entry, l := range ed {
		for _, f := range l {
			parts = append(parts, fmt.Sprint(entry, f.SrcCRC32, f.DstCRC32))
		}
	}
	sort.Strings(parts)
	return strings.Join(parts, ",")
}

// copyChecked copies in pieces so that a cancel does not have to wait for a big file.
func copyChecked(src, dst string, cancel func() bool) error {
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	st, err := in.Stat()
	if err != nil {
		return err
	}
	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	var n int64
	for n < st.Size() && err == nil {
		if cancel() {
			err = iga.ErrCancelled
			break
		}
		var k int64
		k, err = io.CopyN(out, in, min(64<<20, st.Size()-n))
		n += k
	}
	if e := out.Close(); err == nil {
		err = e
	}
	return err
}

// installGame makes or continues or updates the install in dst.
func installGame(root, src, dst string, progress installProgress, cancel func() bool) error {
	if src == "" {
		return fmt.Errorf("set Game folder to your original retail copy first")
	}
	if dst == "" {
		return fmt.Errorf("choose a folder to install to")
	}
	if readInstall(src) != nil {
		return fmt.Errorf("%s is itself an install; the original retail copy is needed", src)
	}
	rs, rd := realPath(src), realPath(dst)
	if inside(rd, rs) || inside(rs, rd) {
		return fmt.Errorf("the install folder and the original game folder must not be inside each other")
	}
	info := readInstall(dst)
	if info == nil {
		if !isEmptyDir(dst) {
			return fmt.Errorf("%s is not empty", dst)
		}
		info = &installInfo{Files: map[string]installedFile{}}
	}
	progress(0, 1, "Comparing files")
	langs, err := installLanguages(root)
	if err != nil {
		return err
	}
	tasks, redirects, packs, err := planInstall(root, rs, langs, cancel)
	if err != nil {
		return err
	}
	pools := map[string]*iga.Pool{}
	for _, kind := range []string{iga.Levels, iga.Streams} { // (deletes the lists of files whose data is damaged)
		p, err := iga.OpenPool(filepath.Join(dst, filepath.FromSlash(streamDir)), kind, cancel)
		if err != nil {
			return err
		}
		defer p.Close()
		pools[kind] = p
	}
	var todo []installTask
	var total, done, need int64
	keep := map[string]bool{}
	for _, t := range tasks {
		keep[t.rel] = true
		total += t.size
		if f, ok := info.Files[t.rel]; ok && f.Stamp == t.stamp {
			if st, err := os.Stat(filepath.Join(dst, filepath.FromSlash(t.rel))); err == nil && st.Size() == f.Size {
				done += t.size
				continue
			}
		}
		need += t.size
		todo = append(todo, t)
	}
	if err := os.MkdirAll(dst, 0o755); err != nil {
		return err
	}
	var goes int64 // what an update deletes before it writes
	for rel, f := range info.Files {
		if !keep[rel] {
			goes += f.Size
		}
	}
	if free, err := freeSpace(dst); err == nil && need > 0 && free+goes < need+need/50+(256<<20) {
		return fmt.Errorf("not enough space in %s: %.1f GB needed, %.1f GB free", dst, float64(need+need/50+(256<<20))/1e9, float64(free)/1e9)
	}
	info.Source, info.Complete = rs, false
	if err := info.write(dst); err != nil {
		return err
	}
	// files of an earlier version of the install that are not part of it any more (only ones listed as ours)
	for rel := range info.Files {
		if !keep[rel] {
			if err := os.Remove(filepath.Join(dst, filepath.FromSlash(rel))); err != nil && !os.IsNotExist(err) {
				return err
			}
			delete(info.Files, rel)
		}
	}

	iga.CompressChunk = compressChunk // smaller archives than the game's own
	defer func() { iga.CompressChunk = nil }()
	var mu sync.Mutex
	var firstErr error
	var wg sync.WaitGroup
	next := make(chan installTask)
	for range 3 {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for t := range next {
				mu.Lock()
				stop := firstErr != nil
				if !stop {
					progress(done, total, path.Base(t.rel))
				}
				mu.Unlock()
				if stop {
					continue
				}
				size, err := runInstallTask(t, dst, pools[iga.PoolKind(t.rel)], cancel)
				mu.Lock()
				if err == nil {
					done += t.size
					info.Files[t.rel] = installedFile{size, t.stamp}
					err = info.write(dst)
					progress(done, total, path.Base(t.rel))
				}
				if err != nil && firstErr == nil {
					firstErr = err
					if !errors.Is(err, iga.ErrCancelled) {
						firstErr = fmt.Errorf("%s: %w", path.Base(t.rel), err)
					}
				}
				mu.Unlock()
			}
		}()
	}
	for _, t := range todo {
		next <- t
	}
	close(next)
	wg.Wait()
	if firstErr != nil {
		return firstErr
	}
	for _, p := range pools {
		if free, err := freeSpace(dst); err == nil {
			if err := p.Tidy(uint64(max(free, 0)), cancel); err != nil {
				return err
			}
		}
	}
	for rel, f := range info.Files { // (Tidy may have written lists again)
		if st, err := os.Stat(filepath.Join(dst, filepath.FromSlash(rel))); err == nil && strings.HasSuffix(rel, iga.PiecesExt) {
			info.Files[rel] = installedFile{st.Size(), f.Stamp}
		}
	}
	if err := copySaves(rs, dst); err != nil {
		return err
	}
	info.Complete, info.Redirects, info.Packs, info.Languages = true, redirects, packs, nil
	for _, l := range langs {
		info.Languages = append(info.Languages, l.tag)
	}
	progress(total, total, "")
	return info.write(dst)
}

func runInstallTask(t installTask, dst string, pool *iga.Pool, cancel func() bool) (int64, error) {
	if cancel() {
		return 0, iga.ErrCancelled
	}
	out := filepath.Join(dst, filepath.FromSlash(t.rel))
	if err := os.MkdirAll(filepath.Dir(out), 0o755); err != nil {
		return 0, err
	}
	tmp := out + ".part"
	err := t.run(tmp, pool)
	var st os.FileInfo
	if err == nil {
		st, err = os.Stat(tmp)
	}
	if plain, ok := strings.CutSuffix(out, iga.PiecesExt); ok && err == nil { // an older install's file would come first
		if err = os.Remove(plain); os.IsNotExist(err) {
			err = nil
		}
	}
	if err == nil {
		err = finishFile(tmp, out)
	}
	if err != nil {
		os.Remove(tmp)
		return 0, err
	}
	return st.Size(), nil
}

// copySaves brings the original folder's saves along; a save the install already has is never replaced.
func copySaves(src, dst string) error {
	ents, err := os.ReadDir(filepath.Join(src, "saves"))
	if err != nil {
		return nil // no saves yet
	}
	for _, e := range ents {
		to := filepath.Join(dst, "saves", e.Name())
		if !e.Type().IsRegular() {
			continue
		}
		if _, err := os.Lstat(to); err == nil {
			continue
		}
		if err := copyFile(filepath.Join(src, "saves", e.Name()), to+".part"); err != nil {
			return err
		}
		if err := finishFile(to+".part", to); err != nil {
			return err
		}
	}
	return nil
}

// useInstall readies the override folder for an installed copy: nothing to patch, only the redirects.
func useInstall(in *installInfo, dir, ov string) error {
	if !in.Complete {
		return fmt.Errorf("the install is not finished; press Install to continue it")
	}
	for rel := range in.Files {
		if strings.HasSuffix(rel, iga.PiecesExt) {
			if err := iga.CheckPieces(filepath.Join(dir, filepath.FromSlash(rel))); err != nil {
				return fmt.Errorf("%w; press Install to repair it", err)
			}
		}
	}
	_, err := writeRedirects([]PatchPack{{Name: "install", Redirects: in.Redirects}}, func(string) bool { return true }, ov)
	return err
}

func copyFile(src, dst string) error {
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return err
	}
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	if _, err := io.Copy(out, in); err != nil {
		out.Close()
		return err
	}
	return out.Close()
}

// installOutdated compares a finished install with what this copy of the launcher would make now.
func installOutdated(root string, in *installInfo) (bool, error) {
	if in == nil || !in.Complete {
		return false, nil
	}
	langs, err := installLanguages(root)
	if err != nil {
		return false, err
	}
	tasks, _, _, err := planInstall(root, in.Source, langs, func() bool { return false })
	if err != nil {
		return false, err
	}
	for _, t := range tasks {
		if f, ok := in.Files[t.rel]; !ok || f.Stamp != t.stamp {
			return true, nil
		}
	}
	return len(tasks) != len(in.Files), nil
}

// staleCheck runs a slow question once per key and remembers the answer.
type staleCheck struct {
	mu  sync.Mutex
	key string
	yes bool
}

// ask returns the answer for key as far as it is known (false until then); found is called when it turns out to be yes.
func (s *staleCheck) ask(key string, check func() (bool, error), found func()) bool {
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.key != key {
		s.key, s.yes = key, false
		go func() {
			yes, err := check()
			s.mu.Lock()
			hit := err == nil && yes && s.key == key
			if hit {
				s.yes = true
			}
			s.mu.Unlock()
			if hit {
				found()
			}
		}()
	}
	return s.yes
}
