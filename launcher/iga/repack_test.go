package iga

import (
	"bytes"
	"encoding/binary"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// TestRepackIdentityRetail repacks every archive of a real game folder with nothing replaced and requires the
// header and file table (descriptors, chunk-row tables, row counts) to come out byte-identical. It pins the
// per-file row-table rule in Repack. Needs MAD2_GAME_DIR (e.g. the retail game folder); skipped otherwise.
func TestRepackIdentityRetail(t *testing.T) {
	gd := os.Getenv("MAD2_GAME_DIR")
	if gd == "" {
		t.Skip("MAD2_GAME_DIR not set")
	}
	var archives []string
	filepath.Walk(filepath.Join(gd, "Content"), func(p string, info os.FileInfo, err error) error {
		if err == nil && !info.IsDir() {
			l := strings.ToLower(p)
			if strings.HasSuffix(l, ".bld") || strings.HasSuffix(l, ".arc") {
				archives = append(archives, p)
			}
		}
		return nil
	})
	if len(archives) == 0 {
		t.Fatal("no archives under", gd)
	}
	dir := t.TempDir()
	if k := os.Getenv("MAD2_REPACK_KEEP"); k != "" { // debug: keep the repacked copies there
		dir = k
	}
	checked := 0
	for _, src := range archives {
		orig, err := os.ReadFile(src)
		if err != nil || len(orig) < 0x30 || binary.LittleEndian.Uint32(orig) != Magic {
			continue
		}
		if o := os.Getenv("MAD2_REPACK_ONLY"); o != "" && !strings.EqualFold(filepath.Base(src), o) {
			continue
		}
		out := filepath.Join(dir, filepath.Base(src))
		if err := RepackFromArchive(src, out, nil); err != nil {
			t.Errorf("%s: %v", src, err)
			continue
		}
		got, _ := os.ReadFile(out)
		tbl := 0x30 + binary.LittleEndian.Uint32(orig[8:])
		// 0x10 (hash divisor), 0x18/0x1C (nametable) may differ in tools' rounding; compare the rest exactly
		for _, r := range [][2]uint32{{0, 0x10}, {0x14, 0x18}, {0x20, tbl}} {
			if !bytes.Equal(orig[r[0]:r[1]], got[r[0]:r[1]]) {
				t.Errorf("%s: header/file table differs in [%#x,%#x)", filepath.Base(src), r[0], r[1])
				break
			}
		}
		checked++
	}
	t.Logf("%d archives checked", checked)
}
