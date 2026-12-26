package iga

// Streamed files of an install: "X.arc.pieces" and "X.arc.data" instead of "X.arc" (native_pool.h). What gets smaller (animations, picture
// sets) and what several archives have goes into a pool, the rest (voices, movies) into the data file, as it is.

import (
	"bufio"
	"bytes"
	"compress/flate"
	"encoding/binary"
	"errors"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

const DataExt = ".arc.data"

// storedLayout is where everything of an uncompressed archive is.
type storedLayout struct {
	es          []StoredEntry // by name hash
	offs, sizes []uint32
	head, names []byte
	namesAt     int64
}

func layoutStored(version uint32, entries []StoredEntry) (*storedLayout, error) {
	if len(entries) == 0 {
		return nil, fmt.Errorf("no entries to pack")
	}
	es := append([]StoredEntry{}, entries...)
	sort.Slice(es, func(i, j int) bool { return es[i].CRC < es[j].CRC })
	n := uint32(len(es))
	l := &storedLayout{es: es, offs: make([]uint32, n), sizes: make([]uint32, n)}
	crcs, names, at := make([]uint32, n), make([]RepackEntry, n), map[uint32]int{}
	pos := int64(alignUp32(0x30+16*n, ChunkAlignment))
	for i, e := range es {
		if i > 0 && e.CRC == es[i-1].CRC {
			return nil, fmt.Errorf("%s and %s have the same name hash", es[i-1].Name, e.Name)
		}
		crcs[i], at[e.CRC], names[i].Name = e.CRC, i, e.Name
		if e.SameAs != 0 {
			continue
		}
		if e.Data != nil && uint32(len(e.Data)) != e.Size {
			return nil, fmt.Errorf("%s: size mismatch", e.Name)
		}
		l.offs[i], l.sizes[i] = uint32(pos), e.Size
		if pos += (int64(e.Size) + ChunkAlignment - 1) / ChunkAlignment * ChunkAlignment; pos > 0xFFFFFFFF {
			return nil, fmt.Errorf("archive would be over 4 GB")
		}
	}
	for i, e := range es {
		if e.SameAs != 0 {
			j, ok := at[e.SameAs]
			if !ok || es[j].SameAs != 0 {
				return nil, fmt.Errorf("%s: the file it shares data with is not in the archive", e.Name)
			}
			l.offs[i], l.sizes[i] = l.offs[j], l.sizes[j]
		}
	}
	l.names, l.namesAt = buildNametable(names), pos
	h := make([]byte, 0x30+16*n)
	le := binary.LittleEndian
	for i, v := range []uint32{Magic, version, 16 * n, n, 0xFFFFFFFF / n, HashRange(crcs), uint32(pos), uint32(len(l.names))} {
		le.PutUint32(h[4*i:], v)
	}
	for i := range es {
		le.PutUint32(h[0x30+4*i:], crcs[i])
		d := 0x30 + 4*int(n) + 12*i
		le.PutUint32(h[d:], l.offs[i])
		le.PutUint32(h[d+4:], l.sizes[i])
		le.PutUint32(h[d+8:], ModeUncompressed)
	}
	l.head = h
	return l, nil
}

// sources opens the files entries come from, each once.
type sources map[string]*os.File

func (s sources) open(e *StoredEntry) (io.ReaderAt, int64, error) {
	if e.Data != nil {
		return bytes.NewReader(e.Data), 0, nil
	}
	f := s[e.Src]
	if f == nil {
		var err error
		if f, err = os.Open(e.Src); err != nil {
			return nil, 0, err
		}
		s[e.Src] = f
	}
	if st, err := f.Stat(); err != nil || st.Size() < e.Offset+int64(e.Size) {
		return nil, 0, fmt.Errorf("%s: %s is cut off", e.Name, e.Src)
	}
	return f, e.Offset, nil
}

func (s sources) close() {
	for _, f := range s {
		f.Close()
	}
}

// packs tells from three places in a file whether deflate makes it at least an eighth smaller.
func packs(r io.ReaderAt, at int64, size uint32) bool {
	const probe = 32 << 10
	var in, out int
	var w bytes.Buffer
	z, _ := flate.NewWriter(&w, 4)
	b := make([]byte, probe)
	for i := int64(0); i < 3; i++ {
		n, _ := r.ReadAt(b[:min(probe, int64(size))], at+max(0, int64(size)-probe)*i/2)
		w.Reset()
		z.Reset(&w)
		z.Write(b[:n])
		z.Close()
		in, out = in+n, out+w.Len()
	}
	return out < in-in/8
}

// WriteArc writes the archive WriteStored would make as a list of pieces to file (X.arc.pieces or the same with ".part") and X.arc.data.
func (p *Pool) WriteArc(file string, version uint32, entries []StoredEntry, cancel func() bool) (err error) {
	l, err := layoutStored(version, entries)
	if err != nil {
		return err
	}
	base := strings.TrimSuffix(strings.TrimSuffix(filepath.Base(file), ".part"), PiecesExt)
	dataFile := filepath.Join(filepath.Dir(file), strings.TrimSuffix(base, filepath.Ext(base))+DataExt)
	out := &pieceList{data: filepath.Base(dataFile)}
	f, err := os.Create(dataFile + ".part")
	if err != nil {
		return err
	}
	defer func() {
		f.Close()
		if err != nil {
			os.Remove(dataFile + ".part")
		}
	}()
	w := bufio.NewWriterSize(f, 1<<20)
	src := sources{}
	defer src.close()
	pos, dataPos := int64(0), int64(0)
	sum := crc32.NewIEEE() // of the whole archive
	var batch [][]byte     // of fixed size: the engine reads from the start of a file on
	flush := func() error {
		rows, err := p.put(batch)
		for i, r := range rows {
			if d := batch[i]; r.packed != r.size { // checked now: the whole archive is not read back
				z, err := inflateAll(p, r)
				if err != nil || !bytes.Equal(z, d) {
					return fmt.Errorf("a piece was not written correctly (%v)", err)
				}
			}
		}
		out.rows, batch = append(out.rows, rows...), batch[:0]
		return err
	}
	pooled := func(r io.ReaderAt, at, size int64) error {
		for size > 0 {
			b := make([]byte, min(size, pieceMax))
			if _, err := io.ReadFull(io.NewSectionReader(r, at, int64(len(b))), b); err != nil {
				return err
			}
			sum.Write(b)
			batch, at, size, pos = append(batch, b), at+int64(len(b)), size-int64(len(b)), pos+int64(len(b))
			if len(batch) >= batchLen/4 {
				if cancel != nil && cancel() {
					return ErrCancelled
				}
				if err := flush(); err != nil {
					return err
				}
			}
		}
		return nil
	}
	zeros := func(to int64) error {
		if to == pos {
			return nil
		}
		err := flush()
		for ; pos < to && err == nil; pos += int64(out.rows[len(out.rows)-1].size) {
			n := uint32(min(to-pos, pieceMax))
			sum.Write(make([]byte, n))
			out.rows = append(out.rows, pieceRow{0, n, n})
		}
		return err
	}
	if err = pooled(bytes.NewReader(l.head), 0, int64(len(l.head))); err != nil {
		return err
	}
	for i := range l.es {
		e := &l.es[i]
		if e.SameAs != 0 {
			continue
		}
		if cancel != nil && cancel() {
			return ErrCancelled
		}
		if err = zeros(int64(l.offs[i])); err != nil {
			return err
		}
		r, at, e2 := src.open(e)
		if err = e2; err != nil {
			return err
		}
		if e.Shared || packs(r, at, e.Size) {
			err = pooled(r, at, int64(e.Size))
		} else if err = flush(); err == nil {
			if dataPos+int64(e.Size) > 0x7FFFFFFF { // the game reads it with 32-bit positions
				return errors.New("over 2 GB of streamed data")
			}
			if _, err = io.Copy(io.MultiWriter(w, sum), io.NewSectionReader(r, at, int64(e.Size))); err == nil {
				for left := e.Size; left > 0; {
					n := min(left, pieceMax)
					out.rows = append(out.rows, pieceRow{uint32(dataPos) | inData, n, n})
					dataPos, pos, left = dataPos+int64(n), pos+int64(n), left-n
				}
			}
		}
		if err != nil {
			return fmt.Errorf("%s: %w", e.Name, err)
		}
	}
	if err = zeros(l.namesAt); err != nil {
		return err
	}
	if err = pooled(bytes.NewReader(l.names), 0, int64(len(l.names))); err != nil {
		return err
	}
	if err = flush(); err != nil {
		return err
	}
	if err = w.Flush(); err != nil {
		return err
	}
	if err = p.f.Sync(); err != nil {
		return err
	}
	p.mu.Lock()
	out.crc, out.size, out.pool, out.need, out.dataSize = sum.Sum32(), uint32(pos), p.name, uint32(p.size), uint32(dataPos)
	p.mu.Unlock()
	if pos > 0x7FFFFFFF {
		return errors.New("over 2 GB")
	}
	if err = f.Sync(); err != nil {
		return err
	}
	if err = f.Close(); err != nil {
		return err
	}
	// a list never stands next to another version's data: broken off here, the next Install writes both again
	if err = os.Remove(filepath.Join(filepath.Dir(file), base+PiecesExt)); err != nil && !os.IsNotExist(err) {
		return err
	}
	if err = os.Rename(dataFile+".part", dataFile); err != nil {
		return err
	}
	return out.write(file)
}

func inflateAll(p *Pool, r pieceRow) ([]byte, error) {
	b := make([]byte, recHead+r.packed)
	if _, err := p.f.ReadAt(b, int64(r.off)); err != nil {
		return nil, err
	}
	return unpack(b, record{r.off, r.packed, r.size})
}
