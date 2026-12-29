package main

// Converted game data for the Android phone: the installed compact game uses
// .bld.pieces / .arc.pieces lists and level/stream pools. Every level's IGZ
// level.bld, every localized .pak that embeds pictures (the title and demo
// logos), and every .texs entry in the streamed .arc archives is converted
// from BC1/BC3 to ETC2 on the PC, and the resulting pieces and pools are cached
// in the launcher's state folder. A new stream pool (streams-2.pool) holds the
// converted pieces of the streamed archives; their .arc.data files stay as
// they are. The converted files are pushed over the installed ones; the phone
// only keeps the compact representation.

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"path"
	"path/filepath"
	"runtime"
	"sort"
	"strings"
	"sync"

	"mad2launcher/iga"
)

const etc2CacheVersion = "etc2-phone-2"

// etc2IsPictureEntry reports whether an archive entry is an IGZ container that
// can hold igImage2 pictures: level.bld, a .texs file, or a localized .pak
// (title logo, demo logo). Other entries are copied untouched.
func etc2IsPictureEntry(name string) bool {
	base := path.Base(strings.ToLower(strings.ReplaceAll(name, "\\", "/")))
	return base == "level.bld" || strings.HasSuffix(base, ".texs") || strings.HasSuffix(base, ".pak")
}

type etc2Cache struct {
	dir     string
	overlay map[string]string // path relative to the game folder (slash) -> converted file
	tmp     string
}

func etc2CacheRoot() string { return filepath.Join(stateDir(), "etc2-phone") }

// etc2SourceStamp fingerprints the installed game files we convert from.
func etc2SourceStamp(winDir string) (string, error) {
	ents, err := os.ReadDir(winDir)
	if err != nil {
		return "", err
	}
	type fe struct {
		name string
		size int64
		mod  int64
	}
	var files []fe
	for _, e := range ents {
		if e.IsDir() || strings.HasPrefix(e.Name(), ".") {
			continue
		}
		st, err := e.Info()
		if err != nil {
			return "", err
		}
		files = append(files, fe{e.Name(), st.Size(), st.ModTime().UnixNano()})
	}
	sort.Slice(files, func(i, j int) bool { return files[i].name < files[j].name })
	h := sha256.New()
	fmt.Fprintf(h, "%s\n", etc2CacheVersion)
	for _, f := range files {
		fmt.Fprintf(h, "%s %d %d\n", f.name, f.size, f.mod)
	}
	return hex.EncodeToString(h.Sum(nil)), nil
}

// prepareETC2Phone makes (or reuses) the converted copy of the installed game
// and returns the cache with the overlay of files to push instead of the
// originals. The caller must call cleanup when done (only needed when a new
// cache was built).
func prepareETC2Phone(gd string, progress func(string), cancel func() bool) (*etc2Cache, error) {
	winSrc := filepath.Join(gd, filepath.FromSlash(strings.TrimSuffix(streamDir, "/")))
	if _, err := os.Stat(filepath.Join(winSrc, "levels-1.pool")); err != nil {
		return nil, errors.New("the phone gets the installed compact game: use Install in the launcher first, then choose that folder as the Game folder")
	}
	stamp, err := etc2SourceStamp(winSrc)
	if err != nil {
		return nil, err
	}
	cacheRoot := etc2CacheRoot()
	cache := &etc2Cache{dir: cacheRoot, overlay: map[string]string{}}
	build := func() error {
		if err := os.MkdirAll(stateDir(), 0o755); err != nil {
			return err
		}
		tmp := cacheRoot + ".new"
		os.RemoveAll(tmp)
		winOut := filepath.Join(tmp, filepath.FromSlash(strings.TrimSuffix(streamDir, "/")))
		if err := os.MkdirAll(winOut, 0o755); err != nil {
			return err
		}
		cleanup := func() { os.RemoveAll(tmp) }
		if cancel != nil && cancel() {
			cleanup()
			return iga.ErrCancelled
		}
		workers := 0
		say := func(msg string) {
			if progress != nil {
				progress(msg)
			}
		}
		var totalTextures, totalBlocks int
		var totalBytes int64
		// 1. Levels: rebuild levels-1.pool and every .bld.pieces list.
		say("converting level textures")
		lpool, err := iga.NewPool(winOut, "levels-1.pool")
		if err != nil {
			cleanup()
			return err
		}
		ents, err := os.ReadDir(winSrc)
		if err != nil {
			lpool.Close()
			cleanup()
			return err
		}
		var bldLists []string
		for _, e := range ents {
			if !e.IsDir() && strings.HasSuffix(strings.ToLower(e.Name()), ".bld"+iga.PiecesExt) {
				bldLists = append(bldLists, e.Name())
			}
		}
		sort.Strings(bldLists)
		if len(bldLists) == 0 {
			lpool.Close()
			cleanup()
			return errors.New("the installed game has no .bld.pieces files")
		}
		type lvlStat struct {
			textures, blocks int
			bytes            int64
		}
		var lvlMu sync.Mutex
		var firstErr error
		doneCount := 0
		var progressMu sync.Mutex
		sem := make(chan struct{}, 3)
		var lwg sync.WaitGroup
		for bi, name := range bldLists {
			if cancel != nil && cancel() {
				lwg.Wait() // the others still write to the pool
				lpool.Close()
				cleanup()
				return iga.ErrCancelled
			}
			sem <- struct{}{}
			lwg.Add(1)
			go func(bi int, name string) {
				defer lwg.Done()
				defer func() { <-sem }()
				lvlMu.Lock()
				stop := firstErr != nil
				lvlMu.Unlock()
				if stop {
					return
				}
				workers := runtime.NumCPU() / 3
				if workers < 1 {
					workers = 1
				}
				var st lvlStat
				err := func() error {
					srcArc := filepath.Join(winSrc, strings.TrimSuffix(name, iga.PiecesExt))
					a, err := iga.Open(srcArc)
					if err != nil {
						return fmt.Errorf("%s: %w", name, err)
					}
					defer a.Close()
					entries := make([]iga.RepackEntry, 0, len(a.Entries))
					for i := range a.Entries {
						ent := &a.Entries[i]
						var buf []byte
						if ent.Descriptor.DecompressedSize > 0 {
							b, err := extractEntryBytes(a, i)
							if err != nil {
								return fmt.Errorf("%s: %s: %w", name, ent.Name, err)
							}
							buf = b
						}
						if len(buf) > 0 && etc2IsPictureEntry(ent.Name) {
							cs, err := convertIGZETC2(buf, workers, cancel)
							if err != nil {
								return fmt.Errorf("%s: %s: %w", name, ent.Name, err)
							}
							st.textures += cs.Textures
							st.blocks += cs.Blocks
							st.bytes += cs.Bytes
						}
						entries = append(entries, iga.RepackEntry{Name: ent.Name, CRC: ent.CRC, Data: buf, Offset: ent.Descriptor.DataOffset})
					}
					dstList := filepath.Join(winOut, name)
					if err := lpool.WritePieces(dstList, entries, iga.RepackOptions{Version: a.Header.Version, MemoryPoolIndex: a.Header.MemoryPoolIndex, NoVerify: true}, cancel); err != nil {
						return fmt.Errorf("%s: %w", name, err)
					}
					return nil
				}()
				lvlMu.Lock()
				defer lvlMu.Unlock()
				if err != nil {
					if firstErr == nil {
						firstErr = err
					}
				} else {
					totalTextures += st.textures
					totalBlocks += st.blocks
					totalBytes += st.bytes
					doneCount++
					if progress != nil {
						progressMu.Lock()
						progress(fmt.Sprintf("converted level %d of %d", doneCount, len(bldLists)))
						progressMu.Unlock()
					}
				}
			}(bi, name)
		}
		lwg.Wait()
		if firstErr != nil {
			lpool.Close()
			cleanup()
			return firstErr
		}
		if err := lpool.Close(); err != nil {
			cleanup()
			return err
		}

		// 2. Streamed archives whose .texs entries hold textures (loadscreens,
		// legal screens, demo endscreens, victory screens). Their pieces go to
		// a second pool; .arc.data stays untouched. Localized .pak pictures
		// inside streamed archives would be converted here too.
		say("converting streamed textures")
		spool, err := iga.NewPool(winOut, "streams-2.pool")
		if err != nil {
			cleanup()
			return err
		}
		for _, e := range ents {
			if e.IsDir() || !strings.HasSuffix(strings.ToLower(e.Name()), ".arc"+iga.PiecesExt) {
				continue
			}
			if cancel != nil && cancel() {
				spool.Close()
				cleanup()
				return iga.ErrCancelled
			}
			listName := e.Name()
			srcArc := filepath.Join(winSrc, strings.TrimSuffix(listName, iga.PiecesExt))
			a, err := iga.Open(srcArc)
			if err != nil {
				spool.Close()
				cleanup()
				return fmt.Errorf("%s: %w", listName, err)
			}
			hasTexs := false
			for i := range a.Entries {
				if etc2IsPictureEntry(a.Entries[i].Name) {
					hasTexs = true
					break
				}
			}
			a.Close()
			if !hasTexs {
				continue
			}
			var mu sync.Mutex
			err = iga.RewriteArcPieces(srcArc, filepath.Join(winOut, listName), spool,
				etc2IsPictureEntry,
				func(name string, data []byte) ([]byte, error) {
					st, err := convertIGZETC2(data, workers, cancel)
					if err != nil {
						return nil, err
					}
					mu.Lock()
					totalTextures += st.Textures
					totalBlocks += st.Blocks
					totalBytes += st.Bytes
					mu.Unlock()
					return data, nil
				}, cancel)
			if err != nil {
				spool.Close()
				cleanup()
				return fmt.Errorf("%s: %w", listName, err)
			}
		}
		if err := spool.Close(); err != nil {
			cleanup()
			return err
		}
		if err := os.WriteFile(filepath.Join(tmp, ".stamp"), []byte(stamp+"\n"+fmt.Sprint(totalTextures)+" "+fmt.Sprint(totalBlocks)+" "+fmt.Sprint(totalBytes)+"\n"), 0o644); err != nil {
			cleanup()
			return err
		}
		old := cacheRoot + ".old"
		os.RemoveAll(old)
		if _, err := os.Stat(cacheRoot); err == nil {
			if err := os.Rename(cacheRoot, old); err != nil {
				cleanup()
				return err
			}
		}
		if err := os.Rename(tmp, cacheRoot); err != nil {
			os.RemoveAll(tmp)
			return err
		}
		os.RemoveAll(old)
		return nil
	}
	stampFile := filepath.Join(cacheRoot, ".stamp")
	needBuild := true
	if b, err := os.ReadFile(stampFile); err == nil {
		f := strings.Split(strings.TrimSpace(string(b)), "\n")
		if len(f) > 0 && f[0] == stamp {
			needBuild = false
		}
	}
	if needBuild {
		if err := build(); err != nil {
			return nil, err
		}
	}
	winConv := filepath.Join(cacheRoot, filepath.FromSlash(strings.TrimSuffix(streamDir, "/")))
	ents, err := os.ReadDir(winConv)
	if err != nil {
		return nil, err
	}
	for _, e := range ents {
		if e.IsDir() || strings.HasPrefix(e.Name(), ".") {
			continue
		}
		rel := strings.TrimSuffix(streamDir, "/") + "/" + e.Name()
		cache.overlay[rel] = filepath.Join(winConv, e.Name())
	}
	return cache, nil
}
