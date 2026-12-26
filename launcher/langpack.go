package main

// The .lang files in patches/languages: one per language that the international version does not have (Czech, Polish, Russian), with the texts
// of every level and the voices of every .arc as that release has them. Install takes them from there, so nobody needs the releases themselves.
// Layout: magic, the data, the index (gzipped JSON), and at the very end the index's position and size. Voices lie there as the .arc
// files need them, each recording once.

import (
	"bufio"
	"bytes"
	"compress/gzip"
	"compress/zlib"
	"crypto/sha256"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"mad2launcher/iga"
)

const (
	langMagic = "MAD2LANG1\n"
	langExt   = ".lang"
)

type langTextEntry struct {
	Name   string `json:"n"` // full name in the archive
	CRC    uint32 `json:"c"` // name hash
	Off    int64  `json:"o"`
	Packed int64  `json:"p"`
	Sum    uint32 `json:"s"` // crc32 of the text file
}

type langVoice struct {
	Name string `json:"n"`
	CRC  uint32 `json:"c"`
	Off  int64  `json:"o"`
	Size uint32 `json:"s"`
}

type langIndex struct {
	Tag    string                   `json:"tag"`
	Texts  map[string]langTextEntry `json:"texts"`  // by archive
	Voices map[string][]langVoice   `json:"voices"` // by archive
}

// langSource is an open .lang file.
type langSource struct {
	*language
	path string
	sum  uint32 // of the index: stands for the whole file
	langIndex
}

func openLangFile(path string) (*langSource, error) {
	f, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	bad := func(why any) (*langSource, error) {
		return nil, fmt.Errorf("%s is damaged or not complete (%v)", filepath.Base(path), why)
	}
	st, err := f.Stat()
	if err != nil {
		return nil, err
	}
	head, tail := make([]byte, len(langMagic)), make([]byte, 16)
	if _, err := io.ReadFull(f, head); err != nil || string(head) != langMagic {
		return bad("no header")
	}
	if _, err := f.ReadAt(tail, st.Size()-16); err != nil {
		return bad(err)
	}
	pos, n := int64(binary.LittleEndian.Uint64(tail)), int64(binary.LittleEndian.Uint32(tail[8:]))
	if pos < int64(len(langMagic)) || pos+n+16 != st.Size() {
		return bad("wrong size")
	}
	b := make([]byte, n)
	if _, err := f.ReadAt(b, pos); err != nil {
		return bad(err)
	}
	l := &langSource{path: path, sum: crc32.ChecksumIEEE(b)}
	if l.sum != binary.LittleEndian.Uint32(tail[12:]) {
		return bad("index checksum")
	}
	z, err := gzip.NewReader(bytes.NewReader(b))
	if err != nil {
		return bad(err)
	}
	if err := json.NewDecoder(z).Decode(&l.langIndex); err != nil {
		return bad(err)
	}
	if l.language = langByTag(l.Tag); l.language == nil {
		return bad("unknown language " + l.Tag)
	}
	return l, nil
}

// installLanguages opens the languages that come with the recomp.
func installLanguages(root string) ([]langSource, error) {
	names, _ := filepath.Glob(filepath.Join(root, "patches", langPackName, "*"+langExt))
	var out []langSource
	for _, n := range names {
		l, err := openLangFile(n)
		if err != nil {
			return nil, err
		}
		out = append(out, *l)
	}
	sort.Slice(out, func(i, j int) bool { return out[i].tag < out[j].tag })
	return out, nil
}

// text reads the text file for an archive.
func (l *langSource) text(rel string) (iga.AddedFile, error) {
	e, ok := l.Texts[rel]
	if !ok {
		return iga.AddedFile{}, fmt.Errorf("%s has no texts for %s", filepath.Base(l.path), rel)
	}
	f, err := os.Open(l.path)
	if err != nil {
		return iga.AddedFile{}, err
	}
	defer f.Close()
	z, err := zlib.NewReader(io.NewSectionReader(f, e.Off, e.Packed))
	if err != nil {
		return iga.AddedFile{}, err
	}
	b, err := io.ReadAll(z)
	if err != nil || crc32.ChecksumIEEE(b) != e.Sum {
		return iga.AddedFile{}, fmt.Errorf("%s is damaged (texts of %s)", filepath.Base(l.path), rel)
	}
	return iga.AddedFile{Name: e.Name, CRC: e.CRC, Data: b}, nil
}

// missingLanguages names the languages whose .lang file is not there. The levels are put together for all ten languages, so an install needs
// every one of them.
func missingLanguages(root string) (out []string) {
	for _, l := range languages {
		if l.src && !exists(filepath.Join(root, "patches", langPackName, l.tag+langExt)) {
			out = append(out, l.name)
		}
	}
	return out
}

// needLanguages is the question before an install (a variable for tests with a tiny game).
var needLanguages = func(root string) error {
	if m := missingLanguages(root); len(m) > 0 {
		return fmt.Errorf("the voices and texts of %s are missing. Row Extra languages: choose a copy of the game in that language, or a folder with .lang files", strings.Join(m, ", "))
	}
	return nil
}

// extraLanguages is the value of the row: at most 20 letters.
func extraLanguages(root string) string {
	switch m := missingLanguages(root); len(m) {
	case 0:
		return "All added"
	case 3:
		return "(3 needed)"
	default:
		return "needs " + strings.Join(m, ", ")
	}
}

// addLanguages takes a copy of the game in one of those languages, or a folder with finished .lang files, and says what it added.
// dir may also be the main folder those files belong to, or have them zipped as mad2recomp-languages.zip, or be that zip.
func addLanguages(root, dir string) (string, error) {
	found, _ := filepath.Glob(filepath.Join(dir, "*"+langExt))
	if len(found) == 0 {
		found, _ = filepath.Glob(filepath.Join(dir, "patches", langPackName, "*"+langExt))
	}
	zipped := filepath.Join(dir, langBundle)
	if filepath.Ext(dir) == ".zip" {
		zipped = dir
	}
	if st, err := os.Stat(zipped); len(found) == 0 && err == nil && st.Mode().IsRegular() {
		tmp := filepath.Join(root, "patches", ".new-"+langPackName) // first beside the good ones: the zip may be damaged
		defer os.RemoveAll(tmp)
		if err := unpackMatching(tmp, zipped, "patches/"+langPackName+"/*"+langExt); err != nil {
			return "", fmt.Errorf("%s: %w", filepath.Base(zipped), err)
		}
		return addLanguages(root, filepath.Join(tmp, "patches", langPackName))
	}
	if len(found) == 0 {
		rel, err := openRelease(dir)
		if err != nil {
			return "", err
		}
		return rel.name, makeLangFile(root, dir)
	}
	var names []string
	for _, f := range found {
		l, err := openLangFile(f)
		if err != nil {
			return "", err
		}
		out := filepath.Join(root, "patches", langPackName, l.tag+langExt)
		a, _ := os.Stat(f)
		if b, err := os.Stat(out); err != nil || !os.SameFile(a, b) { // (the folder may be the one they belong in)
			if strings.HasPrefix(f, filepath.Join(root, "patches", ".new-")) { // just unpacked: move it
				if err := os.MkdirAll(filepath.Dir(out), 0o755); err != nil {
					return "", err
				}
				if err := os.Rename(f, out); err != nil {
					return "", err
				}
			} else if err := copyLangFile(f, out); err != nil {
				return "", err
			}
		}
		names = append(names, l.name)
	}
	return strings.Join(names, ", "), nil
}

func copyLangFile(from, to string) error {
	in, err := os.Open(from)
	if err != nil {
		return err
	}
	defer in.Close()
	if err := os.MkdirAll(filepath.Dir(to), 0o755); err != nil {
		return err
	}
	out, err := os.Create(to + ".part")
	if err != nil {
		return err
	}
	defer os.Remove(to + ".part")
	_, err = io.Copy(out, in)
	if e := out.Close(); err == nil {
		err = e
	}
	if err != nil {
		return err
	}
	return finishFile(to+".part", to)
}

// addLanguage does that in the background (row Extra languages).
func (r *runner) addLanguage(root, dir string, installed bool) {
	r.mu.Lock()
	defer r.mu.Unlock()
	if why := r.occupied(); why != "" {
		r.status = why
		return
	}
	r.adding, r.status = true, "Reading the texts and voices..."
	go func() {
		name, err := addLanguages(root, dir)
		r.mu.Lock()
		defer r.mu.Unlock()
		r.adding = false
		if err != nil {
			r.status = "Not added: " + err.Error()
			return
		}
		r.status = name + " added; that folder is not needed any more. "
		if m := missingLanguages(root); len(m) > 0 {
			r.status += "Still needed: " + strings.Join(m, ", ") + "."
		} else if installed {
			r.status += "Press Install [Update] to use it."
		} else {
			r.status += "All languages are there: press Install."
		}
	}()
}

// makeLangFile writes the .lang file of the release in dir: all its texts and voices, each recording once (row Extra languages,
// --make-lang-file). An install needs only this file, not the copy.
func makeLangFile(root, dir string) error {
	rel, err := openRelease(dir)
	if err != nil {
		return err
	}
	out := filepath.Join(root, "patches", langPackName, rel.tag+langExt)
	if err := os.MkdirAll(filepath.Dir(out), 0o755); err != nil {
		return err
	}
	f, err := os.Create(out + ".part")
	if err != nil {
		return err
	}
	defer os.Remove(out + ".part")
	defer f.Close()
	w := bufio.NewWriterSize(f, 1<<20)
	pos := int64(0)
	put := func(b []byte) (int64, error) {
		at := pos
		n, err := w.Write(b)
		pos += int64(n)
		return at, err
	}
	if _, err := put([]byte(langMagic)); err != nil {
		return err
	}
	ix := langIndex{Tag: rel.tag, Texts: map[string]langTextEntry{}, Voices: map[string][]langVoice{}}
	var order []string
	for a := range rel.files {
		order = append(order, a)
	}
	sort.Strings(order)
	seen := map[[32]byte]int64{}
	voices := int64(0)
	for _, name := range order {
		a, err := iga.Open(rel.files[name])
		if err != nil {
			return err
		}
		if strings.HasSuffix(name, ".bld") {
			i := entryIndex(a, rel.tag+".pak")
			if i < 0 {
				a.Close()
				return fmt.Errorf("%s has no %s.pak", name, rel.tag)
			}
			var raw, z bytes.Buffer
			if err := a.ExtractFile(i, &raw); err != nil {
				a.Close()
				return err
			}
			zw, _ := zlib.NewWriterLevel(&z, zlib.BestCompression)
			zw.Write(raw.Bytes())
			zw.Close()
			at, err := put(z.Bytes())
			if err != nil {
				return err
			}
			ix.Texts[name] = langTextEntry{a.Entries[i].Name, a.Entries[i].CRC, at, int64(z.Len()), crc32.ChecksumIEEE(raw.Bytes())}
			a.Close()
			continue
		}
		own, ok := a.StoredEntries()
		a.Close()
		if !ok {
			return fmt.Errorf("%s has compressed files, which is not expected in an .arc", name)
		}
		for _, e := range own {
			if !strings.Contains(strings.ToLower(strings.ReplaceAll(e.Name, "\\", "/")), "/"+strings.ToLower(rel.tag)+"/") {
				continue
			}
			b, err := storedData(e)
			if err != nil {
				return err
			}
			h := sha256.Sum256(b)
			at, dup := seen[h]
			if !dup {
				if at, err = put(b); err != nil {
					return err
				}
				seen[h] = at
				voices += int64(len(b))
			}
			ix.Voices[name] = append(ix.Voices[name], langVoice{e.Name, e.CRC, at, e.Size})
		}
	}
	var z bytes.Buffer
	zw := gzip.NewWriter(&z)
	if err := json.NewEncoder(zw).Encode(ix); err != nil {
		return err
	}
	zw.Close()
	tail := binary.LittleEndian.AppendUint64(nil, uint64(pos))
	tail = binary.LittleEndian.AppendUint32(tail, uint32(z.Len()))
	tail = binary.LittleEndian.AppendUint32(tail, crc32.ChecksumIEEE(z.Bytes()))
	put(z.Bytes())
	if _, err := put(tail); err != nil {
		return err
	}
	if err := w.Flush(); err != nil {
		return err
	}
	f.Close()
	if err := finishFile(out+".part", out); err != nil {
		return err
	}
	fmt.Printf("%s: %d texts, %d recordings, %d MB of voices, %d MB in all\n", out, len(ix.Texts), len(seen), voices>>20, pos>>20)
	return nil
}
