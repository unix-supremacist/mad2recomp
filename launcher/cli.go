package main

import (
	"encoding/json"
	"fmt"
	"hash/crc32"
	"os"
	"path/filepath"
	"strings"
)

// cliPatch implements the headless --make-patch / --prepare modes.
func cliPatch(root string, cfg Config, name, game, desc string, prepare bool, args []string) error {
	say := func(s string) { fmt.Println(s) }
	gd := findGameDir(root, cfg)
	if name != "" {
		if len(args) < 3 {
			return fmt.Errorf("usage: --make-patch NAME ARCHIVE ENTRY NEWFILE [SOURCES.json] (more files the delta may copy from: a list like \"also\" in patch.json, checksums not needed)")
		}
		if gd == "" {
			return fmt.Errorf("no game folder")
		}
		archive, entry, newFile := filepath.ToSlash(args[0]), args[1], args[2]
		orig, err := readEntry(filepath.Join(gd, filepath.FromSlash(archive)), entry)
		if err != nil {
			return err
		}
		nb, err := os.ReadFile(newFile)
		if err != nil {
			return err
		}
		dir := filepath.Join(root, "patches", name)
		if err := os.MkdirAll(dir, 0o755); err != nil {
			return err
		}
		dn := strings.ReplaceAll(strings.TrimSuffix(filepath.Base(archive), filepath.Ext(archive))+"."+entry, "/", "_") + ".delta"
		var also []PatchSource
		if len(args) > 3 {
			b, err := os.ReadFile(args[3])
			if err == nil {
				err = json.Unmarshal(b, &also)
			}
			if err != nil {
				return err
			}
		}
		for i, a := range also {
			b, err := readEntry(filepath.Join(gd, filepath.FromSlash(a.Archive)), a.Entry)
			if err != nil {
				return err
			}
			also[i].CRC32 = crc32.ChecksumIEEE(b)
		}
		source, err := withSources(gd, orig, also)
		if err != nil {
			return err
		}
		d := makeDelta(source, nb)
		if back, err := applyDelta(source, d); err != nil || crc32.ChecksumIEEE(back) != crc32.ChecksumIEEE(nb) {
			return fmt.Errorf("delta self-check failed: %v", err)
		}
		if err := os.WriteFile(filepath.Join(dir, dn), d, 0o644); err != nil {
			return err
		}
		var p PatchPack
		if b, err := os.ReadFile(filepath.Join(dir, "patch.json")); err == nil {
			json.Unmarshal(b, &p)
		}
		p.Name, p.Game = name, game
		if desc != "" {
			p.Desc = desc
		}
		pf := PatchFile{Archive: archive, Entry: entry, SrcCRC32: crc32.ChecksumIEEE(orig), DstCRC32: crc32.ChecksumIEEE(nb), Delta: dn, Also: also}
		replaced := false
		for i := range p.Files {
			if p.Files[i].Archive == archive && p.Files[i].Entry == entry {
				p.Files[i], replaced = pf, true
			}
		}
		if !replaced {
			p.Files = append(p.Files, pf)
		}
		b, _ := json.MarshalIndent(p, "", "  ")
		if err := os.WriteFile(filepath.Join(dir, "patch.json"), b, 0o644); err != nil {
			return err
		}
		fmt.Printf("%s: %s/%s %d -> %d bytes, delta %d bytes\n", name, archive, entry, len(orig), len(nb), len(d))
		return nil
	}
	if prepare {
		cfg.Patch = true
		if err := preparePatches(root, cfg, say); err != nil {
			return err
		}
		fmt.Println("patches ready in", overrideDir(root, cfg))
	}
	return nil
}

// cliInstall is --install: the same as the Install button, printing progress. Interrupt it and run it again to continue.
func cliInstall(root string, cfg Config, dst string) error {
	last := ""
	note, err := prepareInstall(root, installSource(root, cfg), func(p int, now string) {
		if s := fmt.Sprintf("game program: %3d%% %s", p, now); s != last {
			last = s
			fmt.Println(s)
		}
	}, func() bool { return false })
	if err != nil {
		return err
	}
	if note != "" {
		fmt.Println(note)
	}
	err = installGame(root, installSource(root, cfg), dst, func(done, total int64, now string) {
		if s := fmt.Sprintf("%3d%% %s", done*100/max(1, total), now); s != last {
			last = s
			fmt.Println(s)
		}
	}, func() bool { return false })
	if err == nil {
		fmt.Println("installed to", dst, "- set Game folder to it")
	}
	return err
}
