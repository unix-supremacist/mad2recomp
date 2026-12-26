package main

import (
	"bufio"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
)

// An AppImage is a read-only folder that appears under another name at every start. The recomp needs one it can write to (the game program is
// made there), and one that keeps its name (the compiled parts remember their paths), so its files are copied to ~/.local/share/mad2recomp.

const (
	payloadDir  = "recomp"    // in the AppImage
	payloadList = "files.txt" // its files, "SHA256 MODE NAME" per line (tools/ship/make_appimage.py); in the working folder: what was copied
)

type payloadFile struct {
	sum  string
	mode os.FileMode
}

// appImagePayload is the folder with the recomp's files when this program runs from an AppImage, else "".
func appImagePayload() string {
	app, err := filepath.EvalSymlinks(os.Getenv("APPDIR"))
	if err != nil || app == "" {
		return ""
	}
	exe, err := os.Executable()
	if err != nil || !strings.HasPrefix(exe, app+string(filepath.Separator)) { // (started from a terminal that is an AppImage itself)
		return ""
	}
	if p := filepath.Join(app, payloadDir); exists(filepath.Join(p, payloadList)) {
		return p
	}
	return ""
}

// besideAppImage is the folder the AppImage file is in, "" without one.
func besideAppImage() string {
	if f := os.Getenv("APPIMAGE"); f != "" && appImagePayload() != "" {
		return filepath.Dir(f)
	}
	return ""
}

func appImageRoot() (string, error) {
	if d := os.Getenv("XDG_DATA_HOME"); filepath.IsAbs(d) {
		return filepath.Join(d, "mad2recomp"), nil
	}
	h, err := os.UserHomeDir()
	return filepath.Join(h, ".local", "share", "mad2recomp"), err
}

func readPayloadList(file string) (map[string]payloadFile, error) {
	f, err := os.Open(file)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	out := map[string]payloadFile{}
	s := bufio.NewScanner(f)
	for s.Scan() {
		p := strings.SplitN(s.Text(), " ", 3)
		if len(p) != 3 || len(p[0]) != 64 || !filepath.IsLocal(p[2]) {
			return nil, fmt.Errorf("%s is damaged", file)
		}
		m := os.FileMode(0o644)
		if p[1] == "755" {
			m = 0o755
		}
		out[p[2]] = payloadFile{p[0], m}
	}
	return out, s.Err()
}

func sumFile(file string) string {
	f, err := os.Open(file)
	if err != nil {
		return ""
	}
	defer f.Close()
	h := sha256.New()
	if _, err := io.Copy(h, f); err != nil {
		return ""
	}
	return hex.EncodeToString(h.Sum(nil))
}

// syncPayload brings root up to date with the AppImage's files and says how many changed. What the AppImage did not bring (language files, the
// game program, the player's mods) is left alone, and so are mods from it that the player has changed. A copied file gets the time of the copy:
// that is how the build notices it.
func syncPayload(payload, root string) (changed int, err error) {
	want, err := readPayloadList(filepath.Join(payload, payloadList))
	if err != nil {
		return 0, err
	}
	if err := os.MkdirAll(root, 0o755); err != nil {
		return 0, err
	}
	unlock, err := lockFile(filepath.Join(root, ".lock"))
	if err != nil {
		return 0, err
	}
	defer unlock()
	list := filepath.Join(root, payloadList)
	have, err := readPayloadList(list)
	if err != nil && !errors.Is(err, os.ErrNotExist) {
		have = nil // compare every file
	}
	own := func(name string) bool { // a mod that is not the one an AppImage put there
		dst := filepath.Join(root, filepath.FromSlash(name))
		return strings.HasPrefix(name, "mods/") && exists(dst) && sumFile(dst) != have[name].sum
	}
	sources := false
	touched := func(name string) {
		changed++
		sources = sources || strings.HasPrefix(name, "source/")
	}
	for name, w := range want {
		src, dst := filepath.Join(payload, filepath.FromSlash(name)), filepath.Join(root, filepath.FromSlash(name))
		a, err := os.Stat(src)
		if err != nil {
			return changed, err
		}
		b, err := os.Stat(dst)
		if err == nil && b.Size() == a.Size() && b.Mode().Perm() == w.mode && (have[name].sum == w.sum || have[name].sum == "" && sumFile(dst) == w.sum) {
			continue
		}
		if own(name) {
			continue
		}
		if err := copyPayload(src, dst, w); err != nil {
			return changed, err
		}
		touched(name)
	}
	for name := range have {
		if _, ok := want[name]; ok || own(name) {
			continue
		}
		dst := filepath.Join(root, filepath.FromSlash(name))
		if os.Remove(dst) == nil {
			touched(name)
		}
		for d := filepath.Dir(dst); d != root && os.Remove(d) == nil; d = filepath.Dir(d) { // (only empty folders go)
		}
	}
	if sources && recompBuilt(root) {
		if err := os.WriteFile(staleFile(root), nil, 0o644); err != nil {
			return changed, err
		}
	}
	b, err := os.ReadFile(filepath.Join(payload, payloadList))
	if err != nil {
		return changed, err
	}
	if err := os.WriteFile(list+".part", b, 0o644); err != nil {
		return changed, err
	}
	return changed, os.Rename(list+".part", list)
}

func copyPayload(src, dst string, w payloadFile) error {
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return err
	}
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.OpenFile(dst+".part", os.O_CREATE|os.O_TRUNC|os.O_WRONLY, w.mode)
	if err != nil {
		return err
	}
	h := sha256.New()
	_, err = io.Copy(io.MultiWriter(out, h), in)
	if e := out.Close(); err == nil {
		err = e
	}
	if err == nil {
		err = os.Chmod(dst+".part", w.mode)
	}
	if err == nil && hex.EncodeToString(h.Sum(nil)) != w.sum {
		err = fmt.Errorf("%s in the AppImage is damaged: download it again", filepath.Base(src))
	}
	if err == nil {
		err = os.Rename(dst+".part", dst)
	}
	if err != nil {
		os.Remove(dst + ".part")
	}
	return err
}

// staleFile is there while the game program is older than its sources (a newer AppImage came); a finished build removes it.
func staleFile(root string) string { return filepath.Join(root, "bin", "older-than-sources") }

// workRoot is the recomp's folder for this start.
func workRoot(flagRoot string) (string, error) {
	p := appImagePayload()
	if p == "" || flagRoot != "" || os.Getenv("MAD2_RECOMP_ROOT") != "" {
		return findRoot(flagRoot)
	}
	root, err := appImageRoot()
	if err != nil {
		return "", err
	}
	if _, err := syncPayload(p, root); err != nil {
		return "", fmt.Errorf("the working folder %s could not be brought up to date: %w", root, err)
	}
	return root, nil
}

// needsFile keeps the command that installs what is missing where it can be copied from, and says so.
func needsFile(command string) string {
	if command == "" {
		return "Install them with your system's package manager."
	}
	f := filepath.Join(stateDir(), "32-bit-libraries.txt")
	if os.WriteFile(f, []byte(command+"\n"), 0o644) != nil {
		return ""
	}
	return "The command for it is in " + f
}
