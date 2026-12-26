package main

// The recomp's Lua mods (<root>/mods/*.lua, or MAD2_MODS_DIR). All are off until switched on, here or in the game's own debug menu:
// both keep the list in data/enabled_mods.txt, one id per line (source/runtime/native_lua.h).

import (
	"os"
	"path/filepath"
	"regexp"
	"slices"
	"strings"
)

type luaMod struct {
	id, name string
	on       bool
}

func modsDir(root string) string {
	if d := os.Getenv("MAD2_MODS_DIR"); d != "" {
		return d
	}
	return filepath.Join(root, "mods")
}

func enabledModsFile(dir string) string { return filepath.Join(dir, "data", "enabled_mods.txt") }

func enabledMods(dir string) (ids []string) {
	b, _ := os.ReadFile(enabledModsFile(dir))
	for _, l := range strings.Split(string(b), "\n") {
		if l = strings.TrimSpace(l); l != "" && l[0] != '#' {
			ids = append(ids, l)
		}
	}
	return ids
}

var (
	modID   = regexp.MustCompile(`(?:^|[^\w.])id[ \t]*=[ \t]*["']([^"'\n]+)["']`)
	modName = regexp.MustCompile(`(?:^|[^\w.])name[ \t]*=[ \t]*["']([^"'\n]+)["']`)
)

// listMods reads id and name out of the scripts (they are not run), sorted by name of the file.
func listMods(root string) (out []luaMod) {
	dir := modsDir(root)
	on := enabledMods(dir)
	files, _ := filepath.Glob(filepath.Join(dir, "*.lua"))
	slices.Sort(files)
	for _, f := range files {
		b, err := os.ReadFile(f)
		if err != nil {
			continue
		}
		m := luaMod{id: strings.TrimSuffix(filepath.Base(f), ".lua")}
		if s := modID.FindSubmatch(b); s != nil {
			m.id = string(s[1])
		}
		m.name = m.id
		if s := modName.FindSubmatch(b); s != nil {
			m.name = string(s[1])
		}
		m.on = slices.Contains(on, m.id)
		out = append(out, m)
	}
	return out
}

// switchMod turns one mod on or off for the next start.
func switchMod(root, id string, on bool) error {
	dir := modsDir(root)
	ids := slices.DeleteFunc(enabledMods(dir), func(s string) bool { return s == id })
	if on {
		ids = append(ids, id)
	}
	if err := os.MkdirAll(filepath.Join(dir, "data"), 0o755); err != nil {
		return err
	}
	text := ""
	for _, s := range ids {
		text += s + "\n"
	}
	tmp := enabledModsFile(dir) + ".tmp"
	if err := os.WriteFile(tmp, []byte(text), 0o644); err != nil {
		return err
	}
	return os.Rename(tmp, enabledModsFile(dir))
}
