package main

// ETC2 conversion for the first game's levels (Madagascar, 2005) that the
// launcher builds for its minigames and story: first-game-{golf,rave,shuffle}
// and first-game-level/<key>. Those folders reach the phone through
// phoneSettings as extra/<folder>, not through the installed game cache, so on
// a phone without BC textures their .bld archives need converted copies too.
// Only .bld IGA archives with picture entries change; companion files (.area,
// .golf, .hud, .kit, .snd, ...) are copied unchanged and the folder's base
// name is kept so the remote path and settings stay the same.

import (
	"bytes"
	"compress/zlib"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"mad2launcher/iga"
)

const etc2Mad1Version = "etc2-mad1-1"

var etc2Mad1EnvKeys = map[string]bool{
	"MAD2_MAD1GOLF":    true,
	"MAD2_MAD1RAVE":    true,
	"MAD2_MAD1SHUFFLE": true,
	"MAD2_MAD1LEVEL":   true,
}

func etc2Mad1CacheRoot() string { return filepath.Join(stateDir(), "etc2-phone-mad1") }

// rewriteFirstGameEnvETC2 replaces the absolute first-game folder paths in env
// with cached ETC2 copies (same base name, so phoneSettings keeps writing
// extra/<name> and the same MAD2_MAD1* value). Other variables are untouched.
func rewriteFirstGameEnvETC2(env []string, workers int, progress func(string), cancel func() bool) ([]string, error) {
	out := append([]string(nil), env...)
	for i, e := range out {
		k, v, ok := strings.Cut(e, "=")
		if !ok || !etc2Mad1EnvKeys[k] || v == "" || !filepath.IsAbs(v) {
			continue
		}
		st, err := os.Stat(v)
		if err != nil || !st.IsDir() {
			continue
		}
		conv, err := prepareETC2FirstGameDir(v, workers, progress, cancel)
		if err != nil {
			return nil, fmt.Errorf("%s: %w", k, err)
		}
		out[i] = k + "=" + conv
	}
	return out, nil
}

// prepareETC2FirstGameDir returns a cached converted copy of src directory.
// The returned folder keeps filepath.Base(src) as its own name.
func prepareETC2FirstGameDir(src string, workers int, progress func(string), cancel func() bool) (string, error) {
	abs, err := filepath.Abs(src)
	if err != nil {
		return "", err
	}
	base := filepath.Base(abs)
	stamp, err := etc2Mad1SourceStamp(abs)
	if err != nil {
		return "", err
	}
	// A stable directory per source folder; only the folder itself is pushed.
	h := sha256.Sum256([]byte(abs))
	cacheBase := filepath.Join(etc2Mad1CacheRoot(), hex.EncodeToString(h[:8]))
	convDir := filepath.Join(cacheBase, base)
	stampFile := filepath.Join(cacheBase, ".stamp")
	needBuild := true
	if b, err := os.ReadFile(stampFile); err == nil {
		if f := strings.Split(strings.TrimSpace(string(b)), "\n"); len(f) > 0 && f[0] == stamp {
			if st, err := os.Stat(convDir); err == nil && st.IsDir() {
				needBuild = false
			}
		}
	}
	if !needBuild {
		return convDir, nil
	}
	if err := os.MkdirAll(etc2Mad1CacheRoot(), 0o755); err != nil {
		return "", err
	}
	tmpBase := cacheBase + ".new"
	os.RemoveAll(tmpBase)
	tmpDir := filepath.Join(tmpBase, base)
	if err := os.MkdirAll(tmpDir, 0o755); err != nil {
		return "", err
	}
	fail := func(err error) (string, error) {
		os.RemoveAll(tmpBase)
		return "", err
	}
	if cancel != nil && cancel() {
		return fail(iga.ErrCancelled)
	}
	// Copy every regular file, converting the IGA .bld archives in place.
	err = filepath.WalkDir(abs, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if cancel != nil && cancel() {
			return iga.ErrCancelled
		}
		rel, err := filepath.Rel(abs, p)
		if err != nil {
			return err
		}
		dst := filepath.Join(tmpDir, rel)
		if d.IsDir() {
			return os.MkdirAll(dst, 0o755)
		}
		if !d.Type().IsRegular() {
			return fmt.Errorf("%s: not a regular file", rel)
		}
		if strings.EqualFold(filepath.Ext(p), ".bld") {
			if progress != nil {
				progress("converting first-game " + base + "/" + filepath.ToSlash(rel))
			}
			if err := convertIGABldETC2(p, dst, workers, cancel); err != nil {
				return fmt.Errorf("%s: %w", rel, err)
			}
			return nil
		}
		return copyFileMode(p, dst)
	})
	if err != nil {
		return fail(err)
	}
	if err := os.WriteFile(filepath.Join(tmpBase, ".stamp"), []byte(stamp+"\n"), 0o644); err != nil {
		return fail(err)
	}
	oldBase := cacheBase + ".old"
	os.RemoveAll(oldBase)
	if _, err := os.Stat(cacheBase); err == nil {
		if err := os.Rename(cacheBase, oldBase); err != nil {
			return fail(err)
		}
	}
	if err := os.Rename(tmpBase, cacheBase); err != nil {
		os.RemoveAll(tmpBase)
		return "", err
	}
	os.RemoveAll(oldBase)
	return convDir, nil
}

func etc2Mad1SourceStamp(dir string) (string, error) {
	type fe struct {
		rel  string
		size int64
		mod  int64
	}
	var files []fe
	err := filepath.WalkDir(dir, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if d.IsDir() {
			return nil
		}
		rel, err := filepath.Rel(dir, p)
		if err != nil {
			return err
		}
		info, err := d.Info()
		if err != nil {
			return err
		}
		files = append(files, fe{filepath.ToSlash(rel), info.Size(), info.ModTime().UnixNano()})
		return nil
	})
	if err != nil {
		return "", err
	}
	sort.Slice(files, func(i, j int) bool { return files[i].rel < files[j].rel })
	h := sha256.New()
	fmt.Fprintf(h, "%s %s\n", etc2CacheVersion, etc2Mad1Version)
	for _, f := range files {
		fmt.Fprintf(h, "%s %d %d\n", f.rel, f.size, f.mod)
	}
	return hex.EncodeToString(h.Sum(nil)), nil
}

func copyFileMode(src, dst string) error {
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return err
	}
	out, err := os.Create(dst)
	if err != nil {
		return err
	}
	if _, err := io.Copy(out, in); err != nil {
		out.Close()
		return err
	}
	if err := out.Close(); err != nil {
		return err
	}
	if st, err := in.Stat(); err == nil {
		_ = os.Chmod(dst, st.Mode().Perm())
	}
	return nil
}

// fastDeflateChunk is a normal zlib stream for one 32 KiB chunk. The IGA
// rewriter compresses replaced entries with it instead of the slow optimal
// packer; converted archives are cached on the PC.
func fastDeflateChunk(raw []byte) []byte {
	var b bytes.Buffer
	zw := zlib.NewWriter(&b)
	_, _ = zw.Write(raw)
	_ = zw.Close()
	return b.Bytes()
}

// convertIGABldETC2 converts the picture-bearing IGZ entries of one .bld IGA
// archive into dst. Non-picture entries are copied raw by RepackFromArchive.
func convertIGABldETC2(src, dst string, workers int, cancel func() bool) error {
	// RepackFromArchive compresses replaced entries through iga.CompressChunk.
	// Use plain deflate for this cached copy (the launcher runs one job at a
	// time) and put the previous hook back so install keeps its smaller output.
	oldHook := iga.CompressChunk
	iga.CompressChunk = fastDeflateChunk
	defer func() { iga.CompressChunk = oldHook }()

	a, err := iga.Open(src)
	if err != nil {
		return err
	}
	var repl map[string][]byte
	for i := range a.Entries {
		e := &a.Entries[i]
		if !etc2IsPictureEntry(e.Name) {
			continue
		}
		if cancel != nil && cancel() {
			a.Close()
			return iga.ErrCancelled
		}
		var b bytes.Buffer
		if err := a.ExtractFile(i, &b); err != nil {
			a.Close()
			return fmt.Errorf("%s: %w", e.Name, err)
		}
		data := b.Bytes()
		st, err := convertIGZETC2(data, workers, cancel)
		if err != nil {
			a.Close()
			return fmt.Errorf("%s: %w", e.Name, err)
		}
		if st.Textures > 0 {
			if repl == nil {
				repl = map[string][]byte{}
			}
			repl[e.Name] = data
		}
	}
	a.Close()
	if len(repl) == 0 {
		return copyFileMode(src, dst)
	}
	return iga.RepackFromArchive(src, dst, repl)
}
