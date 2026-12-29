package iga

// Helpers for making a converted copy of an install's streamed archives and
// pools without rewriting their (large) .arc.data files.

import (
	"bytes"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path/filepath"
	"strings"
)

// NewPool creates a fresh pool file dir/name (e.g. "streams-2.pool" or
// "levels-1.pool") and returns its writer. OpenPool is for continuing to
// write into an install's existing pool; this one starts a new pool.
func NewPool(dir, name string) (*Pool, error) {
	if !poolName.MatchString(name) {
		return nil, fmt.Errorf("bad pool name %q", name)
	}
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return nil, err
	}
	kind := Levels
	if strings.HasPrefix(name, "streams-") {
		kind = Streams
	}
	f, err := os.Create(filepath.Join(dir, name))
	if err != nil {
		return nil, err
	}
	p := &Pool{dir: dir, kind: kind, name: name, f: f, size: int64(len(poolMagic)), index: map[pieceHash]record{}}
	if _, err := f.WriteAt([]byte(poolMagic), 0); err != nil {
		f.Close()
		return nil, err
	}
	return p, nil
}

// PutBatch is Pool.put for callers outside the package (kept simple; the
// rows use offsets into this pool).
func (p *Pool) PutBatch(list [][]byte) ([]pieceRow, error) {
	return p.put(list)
}

// Size is the current length of the pool file.
func (p *Pool) Size() int64 { return p.size }

// Name is the pool's file name.
func (p *Pool) Name() string { return p.name }

// RewriteArcPieces writes dstList, a .arc.pieces list standing for the same
// virtual .arc archive as srcArchive (a path ending in .arc whose .arc.pieces
// is present), with named entries replaced by convert's bytes (same length).
// Rows that were in the .arc.data file stay there; pooled rows are copied
// into pool (which must be a new pool; call Close after this returns). The
// data file itself is not written.
func RewriteArcPieces(srcArchive, dstList string, pool *Pool, want func(name string) bool, convert func(name string, data []byte) ([]byte, error), cancel func() bool) error {
	a, err := Open(srcArchive)
	if err != nil {
		return err
	}
	type span struct {
		off  int
		data []byte
	}
	var mods []span
	for i := range a.Entries {
		if cancel != nil && cancel() {
			a.Close()
			return ErrCancelled
		}
		e := &a.Entries[i]
		if want != nil && !want(e.Name) {
			continue
		}
		var buf bytes.Buffer
		if err := a.ExtractFile(i, &buf); err != nil {
			a.Close()
			return err
		}
		nd, err := convert(e.Name, buf.Bytes())
		if err != nil {
			a.Close()
			return fmt.Errorf("%s: %w", e.Name, err)
		}
		if len(nd) != buf.Len() {
			a.Close()
			return fmt.Errorf("%s: replacement changed the size (%d -> %d)", e.Name, buf.Len(), len(nd))
		}
		mods = append(mods, span{int(e.Descriptor.DataOffset), nd})
	}
	a.Close()

	listFile := srcArchive + PiecesExt
	l, err := readPieces(listFile)
	if err != nil {
		return err
	}
	if l.data == "" {
		return fmt.Errorf("%s is not an .arc pieces list", filepath.Base(listFile))
	}
	oldPool, err := os.Open(filepath.Join(filepath.Dir(listFile), l.pool))
	if err != nil {
		return err
	}
	defer oldPool.Close()
	dataFile := filepath.Join(filepath.Dir(listFile), l.data)
	data, err := os.Open(dataFile)
	if err != nil && l.dataSize > 0 {
		return err
	}
	if data != nil {
		defer data.Close()
	}
	out := &pieceList{crc: l.crc, size: l.size, pool: pool.name, data: l.data, dataSize: l.dataSize}
	out.rows = make([]pieceRow, len(l.rows))
	crc := crc32.NewIEEE()
	var buf []byte
	readData := func(off int64, n int) ([]byte, error) {
		if n == 0 {
			return nil, nil
		}
		if cap(buf) < n {
			buf = make([]byte, n)
		}
		b := buf[:n]
		if data == nil {
			return nil, fmt.Errorf("no data file")
		}
		if _, err := data.ReadAt(b, off); err != nil {
			return nil, err
		}
		return b, nil
	}
	applyMods := func(pos int, rowData []byte) []byte {
		changed := false
		for _, m := range mods {
			end := m.off + len(m.data)
			rs, re := pos, pos+len(rowData)
			if end <= rs || m.off >= re {
				continue
			}
			if !changed {
				cp := make([]byte, len(rowData))
				copy(cp, rowData)
				rowData = cp
				changed = true
			}
			lo := max(m.off, rs)
			hi := min(end, re)
			copy(rowData[lo-rs:hi-rs], m.data[lo-m.off:hi-m.off])
		}
		return rowData
	}
	type pending struct {
		row int
		b   []byte
	}
	var batch []pending
	flush := func() error {
		if len(batch) == 0 {
			return nil
		}
		raw := make([][]byte, len(batch))
		for i := range batch {
			raw[i] = batch[i].b
		}
		rows, err := pool.put(raw)
		if err != nil {
			return err
		}
		for i, r := range rows {
			out.rows[batch[i].row] = r
			// Keep the original virtual size explicitly.
			out.rows[batch[i].row].size = uint32(len(batch[i].b))
		}
		batch = batch[:0]
		return nil
	}
	pos := 0
	for i, r := range l.rows {
		if cancel != nil && cancel() {
			return ErrCancelled
		}
		size := int(r.size)
		if r.off&inData != 0 || r.off == 0 {
			for _, m := range mods {
				if m.off < pos+size && m.off+len(m.data) > pos {
					return fmt.Errorf("%s: converted entry is in the data file (unexpected)", filepath.Base(srcArchive))
				}
			}
			out.rows[i] = r
			if r.off == 0 {
				if _, err := crc.Write(make([]byte, size)); err != nil {
					return err
				}
			} else {
				b, err := readData(int64(r.off&^inData), size)
				if err != nil {
					return err
				}
				crc.Write(b)
			}
		} else {
			hdr := make([]byte, recHead+int(r.packed))
			if _, err := oldPool.ReadAt(hdr, int64(r.off)); err != nil {
				return err
			}
			rec := record{r.off, r.packed, r.size}
			b, err := unpack(hdr, rec)
			if err != nil {
				return fmt.Errorf("%s piece %d: %w", filepath.Base(listFile), i, err)
			}
			b = applyMods(pos, b)
			crc.Write(b)
			batch = append(batch, pending{i, b})
			if len(batch) >= 64 {
				if err := flush(); err != nil {
					return err
				}
			}
		}
		pos += size
	}
	if err := flush(); err != nil {
		return err
	}
	if pos != int(l.size) {
		return fmt.Errorf("%s: virtual size mismatch", filepath.Base(listFile))
	}
	out.crc = crc.Sum32()
	out.need = uint32(pool.size)
	if err := out.write(dstList); err != nil {
		return err
	}
	return nil
}

// io is kept referenced for platforms where ReadAt path is optimized; no-op.
var _ = io.EOF
