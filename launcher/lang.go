package main

// Languages. Every retail level carries seven; Czech, Polish and Russian come from .lang files in patches/languages (langpack.go) and are
// added by an install: one more text file per level and the voices in the .arc files. The deltas in patches/languages fit their
// texts to retail, to new-cheats and to the demo levels (made by tools/lang/fit_releases.py).

import (
	"encoding/json"
	"fmt"
	"hash/crc32"
	"os"
	"path"
	"path/filepath"
	"slices"
	"strings"

	"mad2launcher/iga"
)

type language struct {
	code string // MAD2_LANGUAGE
	tag  string // <TAG>.pak in every level, /<tag>/ in the .arc files
	name string // shown in the launcher (SDL's debug font has no accents)
	src  bool   // needs another release's files
}

var languages = []language{
	{"", "ENGLISH", "English", false}, {"fr", "FRENCH", "French", false}, {"de", "GERMAN", "German", false}, {"it", "ITALIAN", "Italian", false},
	{"es", "SPANISH", "Spanish", false}, {"nl", "DUTCH", "Dutch", false}, {"sv", "SWEDISH", "Swedish", false},
	{"cs", "CZECH", "Czech", true}, {"pl", "POLISH", "Polish", true}, {"ru", "RUSSIAN", "Russian", true},
}

const langPackName = "languages"

func langByTag(tag string) *language {
	for i := range languages {
		if languages[i].tag == tag {
			return &languages[i]
		}
	}
	return nil
}

// isExtraText: is this the text file of a language that only comes with another release?
func isExtraText(entry string) bool {
	l := langByTag(strings.TrimSuffix(strings.ToUpper(entry), ".PAK"))
	return l != nil && l.src
}

// release is a complete copy of the game in one of those languages: only needed to make the .lang file and the deltas.
type release struct {
	*language
	files map[string]string // as sourceFiles
}

// openRelease finds out which language the copy in dir has. dir is a game folder or directly the one with the .bld files.
func openRelease(dir string) (*release, error) {
	files, err := sourceFiles(dir)
	if err != nil {
		if up := strings.TrimSuffix(filepath.ToSlash(dir), "/"); strings.HasSuffix(strings.ToLower(up)+"/", "/"+strings.ToLower(streamDir)) {
			files, err = sourceFiles(filepath.FromSlash(up[:len(up)+1-len(streamDir)]))
		} else if f, e := streamFiles(dir, dir); e == nil {
			files, err = f, nil
		}
	}
	if err != nil {
		return nil, err
	}
	a, err := iga.Open(files[streamDir+"title.bld"])
	if err != nil {
		return nil, err
	}
	defer a.Close()
	for i := range languages {
		if l := &languages[i]; l.src && entryIndex(a, l.tag+".pak") >= 0 {
			return &release{l, files}, nil
		}
	}
	return nil, fmt.Errorf("%s has no language that is not in the game already (Czech, Polish and Russian copies are the ones to add)", dir)
}

// langText is one text file that goes into a .bld.
type langText struct {
	lang *langSource
	from string // archive whose text it is
	file *packFile
}

// textsFor lists the texts to add to the archive rel; container is the retail archive a created one is made from (else rel itself).
func textsFor(rel, container string, langs []langSource, pack *PatchPack) ([]langText, string, error) {
	var out []langText
	stamp := ""
	for i := range langs {
		l := &langs[i]
		t := langText{lang: l, from: container}
		if pack != nil {
			for _, f := range pack.Files {
				if f.Archive == rel && strings.EqualFold(f.Entry, l.tag+".pak") {
					t.file = &packFile{f, pack}
				}
			}
		}
		stamp += fmt.Sprint(l.tag, l.Texts[container].Sum)
		if t.file != nil {
			stamp += fmt.Sprint(t.file.SrcCRC32, t.file.DstCRC32)
		} else if rel != container {
			return nil, "", fmt.Errorf("the languages pack has no %s texts for %s", l.name, path.Base(rel))
		}
		out = append(out, t)
	}
	return out, stamp, nil
}

// load reads the text file and its name hash.
func (t langText) load() (iga.AddedFile, error) {
	f, err := t.lang.text(t.from)
	if err == nil && t.file != nil {
		f.Data, err = t.file.pack.patch("", path.Base(t.from)+"/"+t.lang.tag+".pak", f.Data, t.file.PatchFile)
	}
	return f, err
}

func loadTexts(l []langText) ([]iga.AddedFile, error) {
	var out []iga.AddedFile
	for _, t := range l {
		f, err := t.load()
		if err != nil {
			return nil, err
		}
		out = append(out, f)
	}
	return out, nil
}

// addVoices appends the voices of the added languages to the archives of the plan (before anything is folded or pooled).
func (p *arcPlan) addVoices(langs []langSource) {
	for i := range langs {
		l := &langs[i]
		for rel, list := range p.arcs {
			have := byHash(list)
			for _, v := range l.Voices[rel] {
				if _, dup := have[v.CRC]; !dup {
					list = append(list, iga.StoredEntry{Name: v.Name, CRC: v.CRC, Size: v.Size, Src: l.path, Offset: v.Off})
				}
			}
			p.arcs[rel] = list
		}
	}
}

// checkLangPack refuses a languages pack that was made for other versions of the packs its texts build on.
func checkLangPack(pack *PatchPack, packs []PatchPack) error {
	have := map[string]uint32{}
	for i := range packs {
		if packs[i].Name == langPackName {
			continue
		}
		for _, f := range packs[i].Files {
			k := f.Archive + "/" + f.Entry
			if packs[i].InstallOnly || have[k] == 0 {
				have[k] = f.DstCRC32
			}
		}
	}
	for k, crc := range pack.BuiltOn {
		if have[k] != crc {
			return fmt.Errorf("patches/%s does not fit the other patch packs (%s); run tools/content/build_packs.sh with the three releases", langPackName, k)
		}
	}
	return nil
}

// makeLangPack writes patches/languages: work has <level>.<TAG>.pak files, dirs are TAG=folder of the releases they were made from.
func makeLangPack(root, work string, dirs []string) error {
	src := map[string]*release{}
	for _, d := range dirs {
		_, dir, _ := strings.Cut(d, "=")
		l, err := openRelease(dir)
		if err != nil {
			return err
		}
		src[l.tag] = l
	}
	dir := filepath.Join(root, "patches", langPackName)
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return err
	}
	p := PatchPack{Name: langPackName, Game: "retail", InstallOnly: true, BuiltOn: map[string]uint32{},
		Desc: "Fits the texts of the Czech, Polish and Russian releases to retail, new-cheats and the demo levels. Used by an install, together with the .lang files."}
	ents, err := os.ReadDir(work)
	if err != nil {
		return err
	}
	total := 0
	for _, e := range ents {
		part := strings.Split(e.Name(), ".")
		if len(part) != 3 || src[part[1]] == nil {
			continue
		}
		level, tag := part[0], part[1]
		f := src[tag].files[streamDir+strings.TrimSuffix(level, "_Demo")+".bld"]
		base, err := readEntry(f, tag+".pak")
		if err != nil {
			return err
		}
		nb, err := os.ReadFile(filepath.Join(work, e.Name()))
		if err != nil {
			return err
		}
		d := makeDelta(base, nb)
		if back, err := applyDelta(base, d); err != nil || crc32.ChecksumIEEE(back) != crc32.ChecksumIEEE(nb) {
			return fmt.Errorf("%s: delta self-check failed: %v", e.Name(), err)
		}
		if err := os.WriteFile(filepath.Join(dir, e.Name()+".delta"), d, 0o644); err != nil {
			return err
		}
		total += len(d)
		p.Files = append(p.Files, PatchFile{Archive: streamDir + level + ".bld", Entry: tag + ".pak", SrcCRC32: crc32.ChecksumIEEE(base), DstCRC32: crc32.ChecksumIEEE(nb), Delta: e.Name() + ".delta"})
	}
	if len(p.Files) == 0 {
		return fmt.Errorf("%s has no text files", work)
	}
	for _, o := range installPacks(root) {
		for _, f := range o.Files {
			if o.Name != langPackName && f.Entry == "ENGLISH.pak" {
				if k := f.Archive + "/" + f.Entry; o.InstallOnly || p.BuiltOn[k] == 0 {
					p.BuiltOn[k] = f.DstCRC32
				}
			}
		}
	}
	b, _ := json.MarshalIndent(p, "", "  ")
	fmt.Printf("%s: %d files, %d KB of deltas\n", dir, len(p.Files), total>>10)
	return os.WriteFile(filepath.Join(dir, "patch.json"), b, 0o644)
}

// ---- settings ---------------------------------------------------------------------------------------------

// languageChoices lists what the current game folder can speak.
func languageChoices(in *installInfo) (out []*language) {
	for i := range languages {
		if l := &languages[i]; !l.src || in != nil && slices.Contains(in.Languages, l.tag) {
			out = append(out, l)
		}
	}
	return out
}

// chosenLanguage is the Language setting, or English when the game folder does not have that language.
func chosenLanguage(c Config, in *installInfo) *language {
	for _, l := range languageChoices(in) {
		if l.code == c.Language {
			return l
		}
	}
	return &languages[0]
}
