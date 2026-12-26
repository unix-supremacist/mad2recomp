package main

// --make-demo-pack: writes patches/demo-levels from a demo copy (developer only; players need no demo). WORK holds what
// tools/demo-levels/build_demo_pack.sh prepares: global.level.bld and global.<LANG>.pak (the new-cheats versions plus the demo's
// own items) and <level>_Demo.level.bld (references renumbered for that global.bld).

import (
	"encoding/json"
	"fmt"
	"hash/crc32"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"mad2launcher/iga"
)

const demoPackName = "demo-levels"

var demoLevels = []string{"title", "Waterhole", "ConvoyChase"}

func makeDemoPack(root, retail, demo, work string) error {
	if readInstall(retail) != nil {
		return fmt.Errorf("%s is an install; the original retail copy is needed", retail)
	}
	dir := filepath.Join(root, "patches", demoPackName)
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return err
	}
	old, _ := filepath.Glob(filepath.Join(dir, "*.delta"))
	for _, f := range old {
		os.Remove(f)
	}
	crc, total := crc32.ChecksumIEEE, 0
	save := func(name string, base, data []byte) (string, error) {
		d := makeDelta(base, data)
		if back, err := applyDelta(base, d); err != nil || crc(back) != crc(data) {
			return "", fmt.Errorf("%s: delta self-check failed: %v", name, err)
		}
		total += len(d)
		return name + ".delta", os.WriteFile(filepath.Join(dir, name+".delta"), d, 0o644)
	}
	in := func(gd, f string) string { return filepath.Join(gd, filepath.FromSlash(streamDir+f)) }
	p := PatchPack{Name: demoPackName, Game: "retail", InstallOnly: true,
		Desc: "The demo's title screen, Waterhole and Convoy Chase, rebuilt from the retail files when installing. Builds on new-cheats."}

	// global.bld: on top of the other retail packs
	have, err := patchedByPacks(root, in(retail, "global.bld"), streamDir+"global.bld")
	if err != nil {
		return err
	}
	var names []string
	for full := range have {
		names = append(names, filepath.Base(strings.ReplaceAll(full, "\\", "/")))
	}
	sort.Strings(names)
	for full, base := range have {
		n := filepath.Base(strings.ReplaceAll(full, "\\", "/"))
		nb, err := os.ReadFile(filepath.Join(work, "global."+n))
		if err != nil {
			return err
		}
		d, err := save("global."+n, base, nb)
		if err != nil {
			return err
		}
		p.Files = append(p.Files, PatchFile{Archive: streamDir + "global.bld", Entry: n, SrcCRC32: crc(base), DstCRC32: crc(nb), Delta: d})
	}
	sort.Slice(p.Files, func(i, j int) bool { return p.Files[i].Entry < p.Files[j].Entry })

	// the three levels, each on its retail version
	for _, l := range demoLevels {
		c := PatchCreate{Archive: streamDir + l + "_Demo.bld", Container: streamDir + l + ".bld"}
		for _, n := range names {
			base, err := readEntry(in(retail, l+".bld"), n)
			if err != nil {
				return err
			}
			var nb []byte
			if n == "level.bld" {
				nb, err = os.ReadFile(filepath.Join(work, l+"_Demo.level.bld"))
			} else {
				nb, err = readEntry(in(demo, l+"_Demo.bld"), n)
			}
			if err != nil {
				return err
			}
			d, err := save(l+"_Demo."+n, base, nb)
			if err != nil {
				return err
			}
			c.Files = append(c.Files, PatchFile{Entry: n, SrcCRC32: crc(base), DstCRC32: crc(nb), Delta: d})
		}
		p.Create = append(p.Create, c)

		// its streamed files: use the retail level's .arc and add what that lacks
		ra, err := iga.Open(in(retail, l+".arc"))
		if err != nil {
			return err
		}
		da, err := iga.Open(in(demo, l+"_Demo.arc"))
		if err != nil {
			return err
		}
		rl, _ := ra.StoredEntries()
		dl, _ := da.StoredEntries()
		ra.Close()
		da.Close()
		h, rh := &hasher{seen: map[string][16]byte{}}, byHash(rl)
		never := func() bool { return false }
		if err := h.warm(append(append([]iga.StoredEntry{}, rl...), dl...), never); err != nil {
			return err
		}
		bySum := map[[16]byte]uint32{}
		for _, e := range rl {
			s, _ := h.sum(e)
			bySum[s] = e.CRC
		}
		type done struct {
			hash uint32
			data []byte
		}
		var made []done
		arc := streamDir + l + ".arc"
		for _, e := range dl {
			if r, ok := rh[e.CRC]; ok {
				if same, _ := h.same(e, r); !same {
					return fmt.Errorf("%s: the demo has another %s than retail", l, e.Name)
				}
				continue
			}
			ad := PatchAdd{Archive: arc, Name: e.Name, Hash: e.CRC}
			sum, _ := h.sum(e)
			if strings.HasSuffix(e.Name, ".bik") {
				// The demo's two movies (an intro and a trailer, 26 MB per language) are not in retail and are too big to carry.
				want := "/intro.bik"
				if strings.HasSuffix(e.Name, "us_trailer.bik") {
					want = "/attract.bik"
				}
				for _, r := range rl {
					if strings.HasSuffix(r.Name, want) {
						ad.SameAs = r.CRC
					}
				}
				if ad.SameAs == 0 {
					return fmt.Errorf("no retail movie to stand in for %s", e.Name)
				}
			} else if s, ok := bySum[sum]; ok {
				ad.SameAs = s
			} else {
				data, err := storedData(e)
				if err != nil {
					return err
				}
				best := makeDelta(nil, data)
				for _, m := range made {
					if d := makeDelta(m.data, data); len(d) < len(best) {
						best, ad.Base = d, m.hash
					}
				}
				var base []byte
				for _, m := range made {
					if m.hash == ad.Base {
						base = m.data
					}
				}
				if back, err := applyDelta(base, best); err != nil || crc(back) != crc(data) {
					return fmt.Errorf("%s: delta self-check failed: %v", e.Name, err)
				}
				ad.DstCRC32, ad.Delta = crc(data), fmt.Sprintf("%s.%08x.delta", l, e.CRC)
				if err := os.WriteFile(filepath.Join(dir, ad.Delta), best, 0o644); err != nil {
					return err
				}
				total += len(best)
				made = append(made, done{e.CRC, data})
				bySum[sum] = e.CRC
			}
			p.Add = append(p.Add, ad)
		}
		p.Redirects = append(p.Redirects, PatchRedirect{From: streamDir + l + "_Demo.arc", To: arc})
		fmt.Println(l, "done")
	}

	// the small program file the recomp reads at start, whole: the player's Mad2.exe may be a no-CD one
	exe, err := os.ReadFile(filepath.Join(demo, "Mad2Demo.exe"))
	if err != nil {
		return err
	}
	d, err := save("Mad2Demo.exe", nil, exe)
	if err != nil {
		return err
	}
	p.Make = []PatchMake{{Path: "Mad2Demo.exe", DstCRC32: crc(exe), Delta: d}}

	b, _ := json.MarshalIndent(p, "", "  ")
	fmt.Printf("%s: %d files, %d KB of deltas\n", dir, len(p.Files)+len(p.Add)+len(p.Make)+3*len(names), total>>10)
	return os.WriteFile(filepath.Join(dir, "patch.json"), b, 0o644)
}

// patchedByPacks returns every file of an archive, with the normal (not install-only) retail packs applied.
func patchedByPacks(root, file, rel string) (map[string][]byte, error) {
	edits := map[string][]packFile{}
	packs := installPacks(root)
	for i := range packs {
		for _, f := range packs[i].Files {
			if f.Archive == rel && !packs[i].InstallOnly {
				edits[f.Entry] = append(edits[f.Entry], packFile{f, &packs[i]})
			}
		}
	}
	a, err := iga.Open(file)
	if err != nil {
		return nil, err
	}
	for _, e := range a.Entries {
		if n := filepath.Base(strings.ReplaceAll(e.Name, "\\", "/")); edits[n] == nil {
			edits[n] = []packFile{}
		}
	}
	a.Close()
	return patchedEntries(strings.TrimSuffix(filepath.ToSlash(file), rel), file, rel, edits)
}

// extractFiles is --extract: every file of each archive (path relative to the game folder) as OUT/<archive>.<file>, packs applied or not.
func extractFiles(root, gd, out string, patched bool, archives []string) error {
	for _, rel := range archives {
		from := root
		if !patched {
			from = os.DevNull // no packs there
		}
		have, err := patchedByPacks(from, filepath.Join(gd, filepath.FromSlash(rel)), rel)
		if err != nil {
			return err
		}
		base := strings.TrimSuffix(filepath.Base(rel), filepath.Ext(rel))
		for full, b := range have {
			if err := os.WriteFile(filepath.Join(out, base+"."+filepath.Base(strings.ReplaceAll(full, "\\", "/"))), b, 0o644); err != nil {
				return err
			}
		}
	}
	return nil
}
