package iga

import (
	"bufio"
	"fmt"
	"io"
	"os"
)

// StoredEntry is one file of an uncompressed archive (.arc). Its bytes come from Data, or from Size bytes at Offset of the file Src,
// or (SameAs != 0) it shares the data of the entry with that name hash.
type StoredEntry struct {
	Name   string
	CRC    uint32 // name hash; it is not derived from Name here, take it from an archive that has the file
	Size   uint32
	Src    string
	Offset int64
	Data   []byte
	SameAs uint32
	Shared bool // another archive of the install has it too (WriteArc)
}

// StoredEntries lists an archive's files as StoredEntry values; ok is false when any of them is compressed.
func (a *Archive) StoredEntries() (list []StoredEntry, ok bool) {
	ok = true
	for i := range a.Entries {
		e := &a.Entries[i]
		if e.IsCompressed() {
			ok = false
		}
		list = append(list, StoredEntry{Name: e.Name, CRC: e.CRC, Size: e.Descriptor.DecompressedSize, Src: a.FilePath, Offset: int64(e.Descriptor.DataOffset)})
	}
	return list, ok
}

// HashRange is header word 5: how far from its computed slot (hash / (0xFFFFFFFF/n)) the engine has to look for a name hash.
// Too small a value makes files unfindable (black screen, no error).
func HashRange(sorted []uint32) uint32 {
	n := uint32(len(sorted))
	if n == 0 {
		return 0
	}
	div, worst := uint32(0xFFFFFFFF)/n, uint32(0)
	for i, h := range sorted {
		slot := min(h/div, n-1)
		d := slot - uint32(i)
		if uint32(i) > slot {
			d = uint32(i) - slot
		}
		worst = max(worst, d)
	}
	return worst
}

// StoredSize is the size WriteStored will produce.
func StoredSize(entries []StoredEntry) int64 {
	n := int64(len(entries))
	pos := (0x30 + 16*n + ChunkAlignment - 1) / ChunkAlignment * ChunkAlignment
	for _, e := range entries {
		if e.SameAs == 0 {
			pos += (int64(e.Size) + ChunkAlignment - 1) / ChunkAlignment * ChunkAlignment
		}
		pos += 4 + int64(len(e.Name)) + 1
	}
	return pos
}

// WriteStored writes an uncompressed archive, streaming the data (archives are several hundred MB). cancel may be nil.
func WriteStored(out string, version uint32, entries []StoredEntry, cancel func() bool) (err error) {
	l, err := layoutStored(version, entries)
	if err != nil {
		return err
	}
	f, err := os.Create(out)
	if err != nil {
		return err
	}
	defer func() {
		if e := f.Close(); err == nil {
			err = e
		}
	}()
	w := bufio.NewWriterSize(f, 1<<20)
	pos := int64(0)
	fill := func(to int64) error { // the real header is written last, so a cut-off file never looks valid
		_, err := w.Write(make([]byte, to-pos))
		pos = to
		return err
	}
	src := sources{}
	defer src.close()
	for i := range l.es {
		e := &l.es[i]
		if cancel != nil && cancel() {
			return ErrCancelled
		}
		if e.SameAs != 0 {
			continue
		}
		if err = fill(int64(l.offs[i])); err != nil {
			return err
		}
		r, at, err := src.open(e)
		if err != nil {
			return err
		}
		if _, err = io.Copy(w, io.NewSectionReader(r, at, int64(e.Size))); err != nil {
			return err
		}
		pos += int64(e.Size)
	}
	if err = fill(l.namesAt); err != nil {
		return err
	}
	if _, err = w.Write(l.names); err != nil {
		return err
	}
	if err = w.Flush(); err != nil {
		return err
	}
	_, err = f.WriteAt(l.head, 0)
	return err
}

// ErrCancelled is returned by WriteStored when cancel() says so.
var ErrCancelled = fmt.Errorf("cancelled")
