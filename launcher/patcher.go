package main

// Patch packs and writing archives.
//
//	<root>/patches/<name>/patch.json   {"name","description","files":[{"archive","entry","src_crc32","dst_crc32","delta"}]}
//	<root>/patches/<name>/*.delta      binary delta of one file inside one IGA archive (see makeDelta)
//
// Patched archives are written into the launcher's private override dir (Content/Streams/win/...), so the
// game's own files are never touched. Archives are written zlib-chunked, like the originals.

import (
	"bytes"
	"compress/zlib"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"hash/crc32"
	"io"
	"math"
	"os"
	"path"
	"path/filepath"
	"regexp"
	"runtime"
	"sort"
	"strings"
	"sync"

	"mad2launcher/iga"
	"slices"
)

type PatchFile struct {
	Archive  string `json:"archive"`   // relative to the game dir, e.g. Content/Streams/win/title.bld
	Entry    string `json:"entry"`     // base name of the file inside the archive, e.g. level.bld
	SrcCRC32 uint32 `json:"src_crc32"` // expected CRC32 of the ORIGINAL entry (refuses other game versions)
	DstCRC32 uint32 `json:"dst_crc32"`
	Delta    string `json:"delta"`
	// Also: more original entries the delta copies from (a level put together from two). Its source is the entry itself followed by these.
	Also []PatchSource `json:"also,omitempty"`
}

// PatchSource names an ORIGINAL file inside an archive of the game.
type PatchSource struct {
	Archive string `json:"archive"`
	Entry   string `json:"entry"`
	CRC32   uint32 `json:"crc32"`
	// Moved lists of this file follow it, so that nothing of the game has to be in the delta only because a number was added to it.
	Moved []PatchMoved `json:"moved,omitempty"`
}

// PatchMoved is a list in a file with something added: Corners = N points (3 floats) taken from the origin From to the origin To,
// otherwise N triangles (4 16-bit numbers, the first three are corners) with By added to the corners.
type PatchMoved struct {
	Off     int        `json:"off"`
	N       int        `json:"n"`
	Corners bool       `json:"corners,omitempty"`
	From    [3]float64 `json:"from,omitzero"`
	To      [3]float64 `json:"to,omitzero"`
	By      uint16     `json:"by,omitempty"`
}

func (m PatchMoved) make(b []byte) ([]byte, error) {
	size := 8 * m.N
	if m.Corners {
		size = 12 * m.N
	}
	if m.Off < 0 || m.N < 0 || m.N > len(b) || m.Off > len(b)-size {
		return nil, fmt.Errorf("a moved list is outside the file")
	}
	out := slices.Clone(b[m.Off : m.Off+size])
	le := binary.LittleEndian
	for i := range m.N {
		for k := range 3 {
			if m.Corners {
				p := out[12*i+4*k:]
				le.PutUint32(p, math.Float32bits(float32(float64(math.Float32frombits(le.Uint32(p)))+m.From[k]-m.To[k])))
			} else {
				p := out[8*i+2*k:]
				le.PutUint16(p, le.Uint16(p)+m.By)
			}
		}
	}
	return out, nil
}

// PatchRedirect makes the native recomp open To whenever the game opens From (both relative to the game dir,
// case-insensitive), e.g. a level folded into another one. Var/Value, when set, is a global ValueInfo the recomp writes
// on that open (From == To is allowed for just the write). Written to <override>/redirects.txt; the recomp still reports
// the open under From to its mods.
type PatchRedirect struct {
	From  string `json:"from"`
	To    string `json:"to"`
	Var   string `json:"var,omitempty"`
	Value int    `json:"value,omitempty"`
}

// PatchCreate is a new archive built from Container (an ORIGINAL archive of the game): each file is a delta of the entry with the
// same name in it. Entries of the container that are not listed are an error, so nothing of the wrong level slips in.
type PatchCreate struct {
	Archive   string      `json:"archive"`
	Container string      `json:"container"`
	Files     []PatchFile `json:"files"` // Archive is not used here
}

// PatchAdd puts one more file into an uncompressed .arc: either the same data as an entry the archive already has (SameAs), or a delta
// of another entry / earlier added file (Base; 0 = of nothing).
type PatchAdd struct {
	Archive  string `json:"archive"`
	Name     string `json:"name"`
	Hash     uint32 `json:"hash"` // the archive's name hash
	SameAs   uint32 `json:"same_as,omitempty"`
	Base     uint32 `json:"base,omitempty"`
	DstCRC32 uint32 `json:"dst_crc32,omitempty"`
	Delta    string `json:"delta,omitempty"`
}

// PatchMake makes a loose file (relative to the game dir) from another one.
type PatchMake struct {
	Path     string `json:"path"`
	From     string `json:"from,omitempty"` // empty: made from nothing
	SrcCRC32 uint32 `json:"src_crc32,omitempty"`
	DstCRC32 uint32 `json:"dst_crc32"`
	Delta    string `json:"delta"`
}

type PatchPack struct {
	Name      string          `json:"name"`
	Desc      string          `json:"description"`
	Game      string          `json:"game"` // "retail", "demo" or "" (both)
	Files     []PatchFile     `json:"files"`
	Redirects []PatchRedirect `json:"redirects,omitempty"`
	// The rest is only for installs (see install.go). InstallOnly packs are never applied through the override folder.
	InstallOnly bool              `json:"install_only,omitempty"`
	Create      []PatchCreate     `json:"create,omitempty"`
	Add         []PatchAdd        `json:"add,omitempty"`
	Make        []PatchMake       `json:"make,omitempty"`
	BuiltOn     map[string]uint32 `json:"built_on,omitempty"` // patches/languages: archive/entry -> checksum it has after the other packs
	dir         string
}

// withSources returns data with the other files a delta copies from behind it.
func withSources(gameDir string, data []byte, also []PatchSource) ([]byte, error) {
	for i, s := range also {
		b, err := readEntry(filepath.Join(gameDir, filepath.FromSlash(s.Archive)), s.Entry)
		if err != nil {
			return nil, err
		}
		if got := crc32.ChecksumIEEE(b); got != s.CRC32 {
			return nil, fmt.Errorf("%s/%s is not the game version this patch was made for (crc %08x, want %08x)", s.Archive, s.Entry, got, s.CRC32)
		}
		if i == 0 {
			data = slices.Clip(data) // (the caller's array stays as it is)
		}
		data = append(data, b...)
		for _, m := range s.Moved {
			l, err := m.make(b)
			if err != nil {
				return nil, fmt.Errorf("%s: %w", s.Archive, err)
			}
			data = append(data, l...)
		}
	}
	return data, nil
}

// patch applies one delta. gameDir is the original game, for deltas that copy from more than the entry itself.
func (p *PatchPack) patch(gameDir, what string, data []byte, f PatchFile) ([]byte, error) {
	if got := crc32.ChecksumIEEE(data); got != f.SrcCRC32 {
		return nil, fmt.Errorf("%s is not the game version this patch was made for (crc %08x, want %08x)", what, got, f.SrcCRC32)
	}
	delta, err := os.ReadFile(filepath.Join(p.dir, f.Delta))
	if err != nil {
		return nil, err
	}
	if data, err = withSources(gameDir, data, f.Also); err != nil {
		return nil, fmt.Errorf("%s: %w", what, err)
	}
	out, err := applyDelta(data, delta)
	if err != nil {
		return nil, fmt.Errorf("%s: %w", what, err)
	}
	if crc32.ChecksumIEEE(out) != f.DstCRC32 {
		return nil, fmt.Errorf("%s: patched result has the wrong checksum", what)
	}
	return out, nil
}

// packFile is one delta together with the pack it belongs to.
type packFile struct {
	PatchFile
	pack *PatchPack
}

// patchChain applies every delta for one entry. Packs may build on each other: each step takes the delta made for what the data is
// right now, whatever order the packs are listed in.
func patchChain(gameDir, what string, data []byte, files []packFile) ([]byte, error) {
	left := append([]packFile{}, files...)
	for len(left) > 0 {
		crc, next := crc32.ChecksumIEEE(data), -1
		for i, f := range left {
			if f.SrcCRC32 == crc {
				if next >= 0 {
					return nil, fmt.Errorf("two patch packs both change %s", what)
				}
				next = i
			}
		}
		if next < 0 {
			if len(left) < len(files) {
				return nil, fmt.Errorf("two patch packs both change %s, and %s does not build on the other", what, left[0].pack.Name)
			}
			next = 0 // patch() reports the version mismatch
		}
		f := left[next]
		left = append(left[:next], left[next+1:]...)
		out, err := f.pack.patch(gameDir, what, data, f.PatchFile)
		if err != nil {
			return nil, err
		}
		data = out
	}
	return data, nil
}

const redirectsFile = "redirects.txt"

// writeRedirects writes the enabled packs' redirects (tab separated: from, to[, var, value]); false when there are none.
func writeRedirects(packs []PatchPack, enabled func(string) bool, outDir string) (bool, error) {
	var b strings.Builder
	for _, p := range packs {
		if !enabled(p.Name) {
			continue
		}
		for _, r := range p.Redirects {
			if strings.ContainsAny(r.From+r.To+r.Var, "\t\n") || r.From == "" || r.To == "" {
				return false, fmt.Errorf("%s: bad redirect %q -> %q", p.Name, r.From, r.To)
			}
			b.WriteString(r.From + "\t" + r.To)
			if r.Var != "" {
				fmt.Fprintf(&b, "\t%s\t%d", r.Var, r.Value)
			}
			b.WriteString("\n")
		}
	}
	if b.Len() == 0 {
		return false, nil
	}
	return true, os.WriteFile(filepath.Join(outDir, redirectsFile), []byte(b.String()), 0o644)
}

func loadPacks(root string) []PatchPack {
	var out []PatchPack
	ents, _ := os.ReadDir(filepath.Join(root, "patches"))
	for _, e := range ents {
		if !e.IsDir() {
			continue
		}
		b, err := os.ReadFile(filepath.Join(root, "patches", e.Name(), "patch.json"))
		if err != nil {
			continue
		}
		var p PatchPack
		if json.Unmarshal(b, &p) != nil || len(p.Files) == 0 {
			continue
		}
		p.dir = filepath.Join(root, "patches", e.Name())
		if p.Name == "" {
			p.Name = e.Name()
		}
		out = append(out, p)
	}
	return out
}

// ---- binary delta -----------------------------------------------------------------------------------------
// Stream (zlib-compressed): "MD2D", uvarint srcLen, uvarint dstLen, then ops: 0 COPY uvarint off, uvarint len |
// 1 ADD uvarint len, bytes. Copies are found with a rolling hash over 32-byte windows (source indexed every 16 bytes).

const dWin = 32

func rollPow() uint64 {
	p := uint64(1)
	for i := 0; i < dWin-1; i++ {
		p *= 1099511628211
	}
	return p
}

func makeDelta(src, dst []byte) []byte {
	const B = 1099511628211
	pow := rollPow()
	idx := make(map[uint64]uint32, len(src)/16+1)
	hashAt := func(b []byte) uint64 {
		var h uint64
		for _, c := range b[:dWin] {
			h = h*B + uint64(c) + 1
		}
		return h
	}
	for i := 0; i+dWin <= len(src); i += 16 {
		h := hashAt(src[i:])
		if _, ok := idx[h]; !ok {
			idx[h] = uint32(i)
		}
	}
	var ops bytes.Buffer
	uv := func(v uint64) { var t [10]byte; ops.Write(t[:binary.PutUvarint(t[:], v)]) }
	addStart, expect := 0, 0 // expect: source offset right after the last copy
	flush := func(end int) {
		if end > addStart {
			ops.WriteByte(1)
			uv(uint64(end - addStart))
			ops.Write(dst[addStart:end])
		}
	}
	match := func(s, d int) int { // common length of src[s:] and dst[d:]
		n := 0
		for s+n < len(src) && d+n < len(dst) && src[s+n] == dst[d+n] {
			n++
		}
		return n
	}
	emit := func(i, s, n int) {
		// extend backwards over pending ADD bytes
		for i > addStart && s > 0 && src[s-1] == dst[i-1] {
			i--
			s--
			n++
		}
		flush(i)
		ops.WriteByte(0)
		uv(uint64(s))
		uv(uint64(n))
		addStart, expect = i+n, s+n
	}
	var h uint64
	have := false
	for i := 0; i+dWin <= len(dst); {
		if !have {
			h = hashAt(dst[i:])
			have = true
		}
		s := -1
		if expect+dWin <= len(src) && bytes.Equal(src[expect:expect+dWin], dst[i:i+dWin]) {
			s = expect
		} else if o, ok := idx[h]; ok && bytes.Equal(src[o:int(o)+dWin], dst[i:i+dWin]) {
			s = int(o)
		}
		if s >= 0 {
			n := match(s, i)
			emit(i, s, n)
			i = addStart
			have = false
			continue
		}
		if i+dWin < len(dst) {
			h = (h-(uint64(dst[i])+1)*pow)*B + uint64(dst[i+dWin]) + 1
		}
		i++
	}
	flush(len(dst))
	var out bytes.Buffer
	zw, _ := zlib.NewWriterLevel(&out, zlib.BestCompression)
	zw.Write([]byte("MD2D"))
	var t [10]byte
	zw.Write(t[:binary.PutUvarint(t[:], uint64(len(src)))])
	zw.Write(t[:binary.PutUvarint(t[:], uint64(len(dst)))])
	zw.Write(ops.Bytes())
	zw.Close()
	return out.Bytes()
}

func applyDelta(src, delta []byte) ([]byte, error) {
	zr, err := zlib.NewReader(bytes.NewReader(delta))
	if err != nil {
		return nil, err
	}
	all, err := io.ReadAll(zr)
	if err != nil {
		return nil, err
	}
	if len(all) < 4 || string(all[:4]) != "MD2D" {
		return nil, fmt.Errorf("not a delta file")
	}
	r := bytes.NewReader(all[4:])
	sl, _ := binary.ReadUvarint(r)
	dl, err := binary.ReadUvarint(r)
	if err != nil || int(sl) != len(src) {
		return nil, fmt.Errorf("delta is for a %d-byte source, this one is %d bytes", sl, len(src))
	}
	out := make([]byte, 0, dl)
	for r.Len() > 0 {
		op, _ := r.ReadByte()
		switch op {
		case 0:
			o, _ := binary.ReadUvarint(r)
			n, _ := binary.ReadUvarint(r)
			if o+n > uint64(len(src)) {
				return nil, fmt.Errorf("corrupt delta (copy out of range)")
			}
			out = append(out, src[o:o+n]...)
		case 1:
			n, _ := binary.ReadUvarint(r)
			if n > uint64(r.Len()) {
				return nil, fmt.Errorf("corrupt delta (add out of range)")
			}
			b := make([]byte, n)
			r.Read(b)
			out = append(out, b...)
		default:
			return nil, fmt.Errorf("corrupt delta (op %d)", op)
		}
	}
	if uint64(len(out)) != dl {
		return nil, fmt.Errorf("corrupt delta (size)")
	}
	return out, nil
}

// ---- archives ---------------------------------------------------------------------------------------------

func entryIndex(a *iga.Archive, base string) int {
	for i, e := range a.Entries {
		if strings.EqualFold(path.Base(strings.ReplaceAll(e.Name, "\\", "/")), base) {
			return i
		}
	}
	return -1
}

func readEntry(archive, base string) ([]byte, error) {
	a, err := iga.Open(archive)
	if err != nil {
		return nil, err
	}
	defer a.Close()
	i := entryIndex(a, base)
	if i < 0 {
		return nil, fmt.Errorf("%s has no %s", filepath.Base(archive), base)
	}
	var b bytes.Buffer
	if err := a.ExtractFile(i, &b); err != nil {
		return nil, err
	}
	return b.Bytes(), nil
}

// writeArchive rewrites src into dst with the given entry replacements (name -> data); the others keep their bytes.
func writeArchive(src, dst string, repl map[string][]byte) error {
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return err
	}
	tmp := dst + ".tmp"
	if err := iga.RepackFromArchive(src, tmp, repl); err != nil {
		os.Remove(tmp)
		return err
	}
	return os.Rename(tmp, dst)
}

// fullName returns the archive's own name for the entry whose base name is base.
func fullName(archive, base string) (string, error) {
	a, err := iga.Open(archive)
	if err != nil {
		return "", err
	}
	defer a.Close()
	i := entryIndex(a, base)
	if i < 0 {
		return "", fmt.Errorf("%s has no %s", filepath.Base(archive), base)
	}
	return a.Entries[i].Name, nil
}

// buildPatches applies every enabled pack into outDir (Content/... mirrors the game dir). Files of packs that are
// not enabled are removed, so toggling a pack off restores the original behaviour. Archives in keep are there already and stay.
// A few archives are built at a time: each needs up to a few hundred MB.
func buildPatches(gameDir string, packs []PatchPack, enabled func(string) bool, outDir string, keep map[string]bool, say func(string)) ([]string, error) {
	var written []string
	// group by archive so two packs touching one archive end up in the same output
	type job struct {
		archive string
		edits   map[string][]packFile // entry -> patches
	}
	jobs := map[string]*job{}
	var order []string
	for pi := range packs {
		p := &packs[pi]
		if !enabled(p.Name) {
			continue
		}
		for _, f := range p.Files {
			j := jobs[f.Archive]
			if j == nil {
				j = &job{archive: f.Archive, edits: map[string][]packFile{}}
				jobs[f.Archive] = j
				order = append(order, f.Archive)
			}
			j.edits[f.Entry] = append(j.edits[f.Entry], packFile{f, p})
		}
	}
	var mu sync.Mutex
	var wg sync.WaitGroup
	var firstErr error
	slots := make(chan struct{}, max(1, min(4, runtime.NumCPU()/2)))
	for _, ar := range order {
		if keep[ar] {
			written = append(written, ar)
			continue
		}
		slots <- struct{}{}
		mu.Lock()
		stop := firstErr != nil
		if !stop {
			say("Patching " + path.Base(ar) + " ...")
		}
		mu.Unlock()
		if stop {
			<-slots
			break
		}
		wg.Add(1)
		go func(j *job) {
			defer func() { <-slots; wg.Done() }()
			srcPath := filepath.Join(gameDir, filepath.FromSlash(j.archive))
			repl, err := patchedEntries(gameDir, srcPath, j.archive, j.edits)
			if err == nil {
				if err = writeArchive(srcPath, filepath.Join(outDir, filepath.FromSlash(j.archive)), repl); err != nil {
					err = fmt.Errorf("%s: %w", j.archive, err)
				}
			}
			mu.Lock()
			defer mu.Unlock()
			if err == nil {
				written = append(written, j.archive)
			} else if firstErr == nil {
				firstErr = err
			}
		}(jobs[ar])
	}
	wg.Wait()
	return written, firstErr
}

// patchedEntries reads the entries that packs change and returns their patched data under the archive's own names.
func patchedEntries(gameDir, srcPath, ar string, edits map[string][]packFile) (map[string][]byte, error) {
	a, err := iga.Open(srcPath)
	if err != nil {
		return nil, fmt.Errorf("%s: %w", ar, err)
	}
	defer a.Close()
	repl := map[string][]byte{}
	for entry, files := range edits {
		i := entryIndex(a, entry)
		if i < 0 {
			return nil, fmt.Errorf("%s has no %s", ar, entry)
		}
		var b bytes.Buffer
		if err := a.ExtractFile(i, &b); err != nil {
			return nil, err
		}
		data, err := patchChain(gameDir, ar+"/"+entry, b.Bytes(), files)
		if err != nil {
			return nil, err
		}
		repl[a.Entries[i].Name] = data
	}
	return repl, nil
}

// patchStamp identifies what buildPatches would produce so unchanged launches can skip the work.
func patchStamp(gameDir string, packs []PatchPack, enabled func(string) bool) string {
	var parts []string
	for _, p := range packs {
		if !enabled(p.Name) {
			continue
		}
		parts = append(parts, p.Name)
		for _, r := range p.Redirects {
			parts = append(parts, fmt.Sprint("redirect", r.From, r.To, r.Var, r.Value))
		}
		for _, f := range p.Files {
			parts = append(parts, f.Archive, fmt.Sprint(f.SrcCRC32, f.DstCRC32))
			if st, err := os.Stat(filepath.Join(gameDir, filepath.FromSlash(f.Archive))); err == nil {
				parts = append(parts, fmt.Sprint(st.Size(), st.ModTime().UnixNano()))
			}
			if st, err := os.Stat(filepath.Join(p.dir, f.Delta)); err == nil {
				parts = append(parts, fmt.Sprint(st.Size(), st.ModTime().UnixNano()))
			}
		}
	}
	sort.Strings(parts)
	return fmt.Sprintf("%08x", crc32.ChecksumIEEE([]byte(strings.Join(parts, "|"))))
}

// archiveStamps says, for every archive the packs change, what its patched copy is made of.
func archiveStamps(gameDir string, packs []PatchPack, enabled func(string) bool) map[string]string {
	out := map[string]string{}
	for _, p := range packs {
		if !enabled(p.Name) {
			continue
		}
		for _, f := range p.Files {
			if _, ok := out[f.Archive]; !ok {
				if st, err := os.Stat(filepath.Join(gameDir, filepath.FromSlash(f.Archive))); err == nil {
					out[f.Archive] = fmt.Sprint(gameDir, st.Size(), st.ModTime().UnixNano())
				}
			}
			out[f.Archive] += fmt.Sprint("|", p.Name, f.Entry, f.SrcCRC32, f.DstCRC32)
		}
	}
	return out
}

// piecesArchive writes src with replaced and added files as a list of pieces to dst (iga/pieces.go).
func piecesArchive(src, dst string, repl map[string][]byte, add []iga.AddedFile, pool *iga.Pool, cancel func() bool) error {
	a, err := iga.Open(src)
	if err != nil {
		return err
	}
	defer a.Close()
	var list []iga.RepackEntry
	last := uint32(0)
	for i, e := range a.Entries {
		x := iga.RepackEntry{Name: e.Name, CRC: e.CRC, Offset: e.Descriptor.DataOffset}
		if d, ok := repl[e.Name]; ok {
			x.Data = d
		} else {
			if cancel() {
				return iga.ErrCancelled
			}
			var b bytes.Buffer
			if err := a.ExtractFile(i, &b); err != nil {
				return err
			}
			x.Data = b.Bytes()
		}
		last = max(last, x.Offset)
		list = append(list, x)
	}
	for i, f := range add {
		if slices.ContainsFunc(list, func(e iga.RepackEntry) bool { return e.CRC == f.CRC }) {
			return fmt.Errorf("%s: already has %s", src, f.Name)
		}
		list = append(list, iga.RepackEntry{Name: f.Name, CRC: f.CRC, Data: f.Data, Offset: last + 1 + uint32(i)})
	}
	return pool.WritePieces(dst, list, iga.RepackOptions{Version: a.Header.Version, MemoryPoolIndex: a.Header.MemoryPoolIndex}, cancel)
}

// ---- launcher glue ----------------------------------------------------------------------------------------

// overrideDir is the private folder the recomp looks in before the game folder. An installed copy has its own one: the patched
// archives that the other one may hold belong to the original game folder and must not hide the installed files.
func overrideDir(root string, c Config) string {
	if c.Variant == 1 && readInstall(findGameDir(root, c)) != nil {
		return filepath.Join(stateDir(), "override-install")
	}
	return filepath.Join(stateDir(), "override-"+strings.ToLower(variantNames[c.Variant]))
}

// findGameDir mirrors the run scripts: the configured folder, $MAD2_GAME_DIR, then the folders the script lists.
func findGameDir(root string, c Config) string {
	if c.GameDir != "" {
		return c.GameDir
	}
	if d := os.Getenv("MAD2_GAME_DIR"); d != "" {
		return d
	}
	if l := scriptGameDirs(root, c.Variant); len(l) > 0 {
		return l[0]
	}
	return ""
}

// scriptGameDirs lists the folders named in the run script that exist.
func scriptGameDirs(root string, variant int) (out []string) {
	b, _ := os.ReadFile(filepath.Join(root, variantRun[variant]))
	for _, m := range regexp.MustCompile(`(?m)for d in ([^;]+);`).FindAllStringSubmatch(string(b), -1) {
		for _, f := range strings.Fields(m[1]) {
			f = strings.Trim(f, `"`)
			f = strings.ReplaceAll(f, "$HERE", root)
			if st, err := os.Stat(filepath.Join(f, "Content")); err == nil && st.IsDir() {
				out = append(out, f)
			}
		}
	}
	return out
}

// demoConfig is what LAUNCH DEMO runs: the demo levels of an installed copy, or else a separate copy of the demo if there is one.
func demoConfig(root string, c Config) (Config, error) {
	c.Variant = 1
	if in := readInstall(findGameDir(root, c)); in != nil && (in.hasDemo() || !in.Complete) {
		c.demo = true
		return c, nil
	}
	c.Variant = 0
	for _, d := range append([]string{c.GameDir, os.Getenv("MAD2_GAME_DIR")}, scriptGameDirs(root, 0)...) {
		if d == "" {
			continue
		}
		has := func(f string) bool {
			_, err := os.Stat(filepath.Join(d, filepath.FromSlash(streamDir+f)))
			return err == nil
		}
		if has("title_Demo.bld") && !has("title.bld") {
			c.GameDir = d
			return c, nil
		}
	}
	return c, fmt.Errorf("the demo comes with an install: choose a folder at \"Install to\", then press Install")
}

func activePacks(root string, c Config) []PatchPack {
	var out []PatchPack
	for _, p := range loadPacks(root) {
		if !p.InstallOnly && (p.Game == "" || strings.EqualFold(p.Game, variantNames[c.Variant])) {
			out = append(out, p)
		}
	}
	return out
}

// preparePatches makes the private override dir match the Patches setting (cached by a stamp).
func preparePatches(root string, c Config, say func(string)) error {
	if err := prepareLevels(root, c, say); err != nil {
		return err
	}
	if err := prepareIcons(root, c, say); err != nil { // the game keeps its own
		say("Button pictures not made: " + err.Error())
	}
	if err := prepareGolf(root, c, say); err != nil { // the game works without it
		say("Minigolf of the first game not used: " + err.Error())
	}
	if err := prepareShuffle(root, c, say); err != nil {
		say("Shuffleboard of the first game not used: " + err.Error())
	}
	if err := prepareRave(root, c, say); err != nil {
		say("Lemur Rave of the first game not used: " + err.Error())
	}
	if err := prepareStory(root, c, say); err != nil {
		return fmt.Errorf("level of the first game: %w", err) // not the usual game instead: it would look like the level
	}
	return nil
}

func prepareLevels(root string, c Config, say func(string)) error {
	ov := overrideDir(root, c)
	os.MkdirAll(ov, 0o755)
	if c.FirstGame != "" && !exists(mad1Path()) { // the moves work without it
		if err := makeMad1(c.FirstGame); err != nil {
			say("First game not used: " + err.Error())
		}
	}
	if in := readInstall(findGameDir(root, c)); in != nil && c.Variant == 1 {
		return useInstall(in, findGameDir(root, c), ov) // also in playtest builds: the install lacks files without its redirects
	}
	if lite != "" {
		return nil
	}
	stampPath, listPath, madePath := filepath.Join(ov, ".patch-stamp"), filepath.Join(ov, ".patched.json"), filepath.Join(ov, ".patched-from.json")
	packs := activePacks(root, c)
	on := func(string) bool { return c.Patch }
	want := ""
	gameDir := findGameDir(root, c)
	if c.Patch && len(packs) > 0 {
		if gameDir == "" {
			return fmt.Errorf("patches need the game folder: set Game folder")
		}
		want = patchStamp(gameDir, packs, on)
	}
	have, _ := os.ReadFile(stampPath)
	if string(have) == want {
		return nil
	}
	var prev []string
	if b, err := os.ReadFile(listPath); err == nil {
		json.Unmarshal(b, &prev)
	}
	// archives made from the same things as now stay as they are
	made, now, keep := map[string]string{}, map[string]string{}, map[string]bool{}
	if b, err := os.ReadFile(madePath); err == nil {
		json.Unmarshal(b, &made)
	}
	if want != "" {
		now = archiveStamps(gameDir, packs, on)
	}
	for _, f := range prev {
		p := filepath.Join(ov, filepath.FromSlash(f))
		if _, err := os.Stat(p); err == nil && now[f] != "" && now[f] == made[f] {
			keep[f] = true
			continue
		}
		os.Remove(p)
	}
	os.Remove(stampPath)
	os.Remove(listPath)
	os.Remove(madePath)
	if want == "" {
		return nil
	}
	written, err := buildPatches(gameDir, packs, on, ov, keep, say)
	for f := range now {
		if !slices.Contains(written, f) {
			delete(now, f)
		}
	}
	if b, e := json.Marshal(now); e == nil {
		os.WriteFile(madePath, b, 0o644)
	}
	if err == nil {
		var has bool
		if has, err = writeRedirects(packs, on, ov); has {
			written = append(written, redirectsFile)
		}
	}
	if lb, e := json.Marshal(written); e == nil {
		os.WriteFile(listPath, lb, 0o644)
	}
	if err != nil {
		return err
	}
	return os.WriteFile(stampPath, []byte(want), 0o644)
}
