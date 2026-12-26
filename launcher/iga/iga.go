// Package iga implements parsing and extraction of Intrinsic Graphics Archive (IGA)
// files used by the Vicarious Visions / Toys for Bob Alchemy game engine.
//
// This implementation targets version 0x02 of the format as used by
// Madagascar: Escape 2 Africa (PC), but the structures are similar across
// other Alchemy engine titles.
//
// Written for this game from its archives and engine. The layout of the header and
// file table was first described by NefariousTechSupport's igArchiveExtractor; no
// code of that project is in here.
package iga

import (
	"compress/zlib"
	"encoding/binary"
	"fmt"
	"io"
	"strings"
)

// Magic is the 4-byte file signature: "IGA\x1A" in little-endian (0x1A414749).
const Magic uint32 = 0x1A414749

// MagicBE is the same signature in big-endian byte order (0x4947411A).
const MagicBE uint32 = 0x4947411A

// ChunkDecompressedSize is the size of each decompressed zlib chunk (32 KiB).
const ChunkDecompressedSize = 0x8000

// ChunkAlignment is the alignment boundary for data chunks in compressed files.
const ChunkAlignment = 0x800

// CompressionMode constants.
const (
	ModeUncompressed uint32 = 0xFFFFFFFF
)

// Header represents the fixed 48-byte header at the start of every IGA archive.
type Header struct {
	Magic           uint32    // 0x00: Must be 0x1A414749 (LE) or 0x4947411A (BE)
	Version         uint32    // 0x04: Format version (0x02 for MAD2)
	FileTableSize   uint32    // 0x08: Total size of CRCs + descriptors + chunk properties
	FileCount       uint32    // 0x0C: Number of files in the archive
	HashSearchDiv   uint32    // 0x10: Hash search divisor (0xFFFFFFFF / FileCount)
	MemoryPoolIndex uint32    // 0x14: Memory pool index
	NametableOffset uint32    // 0x18: Absolute offset to the nametable
	NametableSize   uint32    // 0x1C: Size of the nametable in bytes
	Reserved        [4]uint32 // 0x20-0x2F: Reserved / padding (always zero)
}

// FileDescriptor describes a single file entry within the archive.
type FileDescriptor struct {
	DataOffset       uint32 // Absolute offset to the file's data in the archive
	DecompressedSize uint32 // Size of the file after decompression
	Mode             uint32 // Compression mode / chunk properties offset
}

// FileEntry combines all metadata for a single file in the archive.
type FileEntry struct {
	Index      uint32
	Name       string
	CRC        uint32
	Descriptor FileDescriptor
}

// Archive represents a parsed IGA archive file.
type Archive struct {
	FilePath  string
	Header    Header
	Entries   []FileEntry
	BigEndian bool // true if the archive uses big-endian byte order

	Pieces    bool // it is there as a list of pieces (pieces.go)
	file      archiveFile
	byteOrder binary.ByteOrder
}

// Open parses an IGA archive from the given file path.
func Open(path string) (*Archive, error) {
	f, pieces, err := openArchive(path)
	if err != nil {
		return nil, fmt.Errorf("open archive: %w", err)
	}

	arc := &Archive{
		FilePath: path,
		Pieces:   pieces,
		file:     f,
	}

	if err := arc.parseHeader(); err != nil {
		f.Close()
		return nil, err
	}

	if err := arc.parseFileTable(); err != nil {
		f.Close()
		return nil, err
	}

	if err := arc.parseNametable(); err != nil {
		f.Close()
		return nil, err
	}

	return arc, nil
}

// Close releases the underlying file handle.
func (a *Archive) Close() error {
	if a.file != nil {
		return a.file.Close()
	}
	return nil
}

// parseHeader reads and validates the 48-byte archive header.
func (a *Archive) parseHeader() error {
	var magic uint32
	if err := binary.Read(a.file, binary.LittleEndian, &magic); err != nil {
		return fmt.Errorf("read magic: %w", err)
	}

	switch magic {
	case Magic:
		a.byteOrder = binary.LittleEndian
		a.BigEndian = false
	case MagicBE:
		a.byteOrder = binary.BigEndian
		a.BigEndian = true
	default:
		return fmt.Errorf("invalid magic number: 0x%08X (expected IGA\\x1A)", magic)
	}

	a.Header.Magic = Magic // normalise

	// Seek back and re-read the full header with correct endianness
	if _, err := a.file.Seek(4, io.SeekStart); err != nil {
		return err
	}

	if err := binary.Read(a.file, a.byteOrder, &a.Header.Version); err != nil {
		return fmt.Errorf("read version: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.FileTableSize); err != nil {
		return fmt.Errorf("read file table size: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.FileCount); err != nil {
		return fmt.Errorf("read file count: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.HashSearchDiv); err != nil {
		return fmt.Errorf("read hash search div: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.MemoryPoolIndex); err != nil {
		return fmt.Errorf("read memory pool index: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.NametableOffset); err != nil {
		return fmt.Errorf("read nametable offset: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.NametableSize); err != nil {
		return fmt.Errorf("read nametable size: %w", err)
	}
	if err := binary.Read(a.file, a.byteOrder, &a.Header.Reserved); err != nil {
		return fmt.Errorf("read reserved: %w", err)
	}

	return nil
}

// parseFileTable reads CRCs and file descriptors from the file table.
func (a *Archive) parseFileTable() error {
	n := a.Header.FileCount
	a.Entries = make([]FileEntry, n)

	// CRCs start at offset 0x30
	if _, err := a.file.Seek(0x30, io.SeekStart); err != nil {
		return fmt.Errorf("seek to CRCs: %w", err)
	}

	for i := uint32(0); i < n; i++ {
		var crc uint32
		if err := binary.Read(a.file, a.byteOrder, &crc); err != nil {
			return fmt.Errorf("read CRC %d: %w", i, err)
		}
		a.Entries[i].Index = i
		a.Entries[i].CRC = crc
	}

	// File descriptors follow immediately after CRCs (12 bytes each for v0x02)
	for i := uint32(0); i < n; i++ {
		var desc FileDescriptor
		if err := binary.Read(a.file, a.byteOrder, &desc); err != nil {
			return fmt.Errorf("read descriptor %d: %w", i, err)
		}
		a.Entries[i].Descriptor = desc
	}

	return nil
}

// parseNametable reads filenames from the nametable at the end of the archive.
func (a *Archive) parseNametable() error {
	ntOff := int64(a.Header.NametableOffset)
	ntSize := int64(a.Header.NametableSize)

	if ntOff == 0 || ntSize == 0 {
		// No nametable; generate placeholder names
		for i := range a.Entries {
			a.Entries[i].Name = fmt.Sprintf("file_%04d.bin", i)
		}
		return nil
	}

	// Read entire nametable into memory
	ntData := make([]byte, ntSize)
	if _, err := a.file.ReadAt(ntData, ntOff); err != nil {
		return fmt.Errorf("read nametable: %w", err)
	}

	n := a.Header.FileCount

	// First N uint32s are offsets relative to the nametable start
	for i := uint32(0); i < n; i++ {
		if int(i*4+4) > len(ntData) {
			return fmt.Errorf("nametable offset entry %d out of bounds", i)
		}
		nameOff := a.byteOrder.Uint32(ntData[i*4 : i*4+4])

		if int(nameOff) >= len(ntData) {
			a.Entries[i].Name = fmt.Sprintf("file_%04d.bin", i)
			continue
		}

		// Read null-terminated string
		end := int(nameOff)
		for end < len(ntData) && ntData[end] != 0 {
			end++
		}
		a.Entries[i].Name = string(ntData[nameOff:end])
	}

	return nil
}

// IsCompressed returns true if the file entry uses zlib chunk compression.
func (e *FileEntry) IsCompressed() bool {
	return e.Descriptor.Mode != ModeUncompressed
}

// RowTable is the chunk-property table the engine reads a compressed file's rows from, picked by the file's
// decompressed size in 2 KiB sectors so the worst-case (stored) offsets fit the row width: 2 = 1-byte rows
// (< 0x80 sectors), 1 = 2-byte rows (< 0x8000), 0 = 4-byte rows. Holds for all 102 retail archives.
func RowTable(decompressedSize uint32) int {
	sec := (decompressedSize + ChunkAlignment - 1) / ChunkAlignment
	switch {
	case sec < 0x80:
		return 2
	case sec < 0x8000:
		return 1
	}
	return 0
}

// ChunkRows reads a compressed entry's rows from the chunk-property tables (after the CRCs and descriptors;
// header Reserved[0..2] = row counts of tables 0, 1, 2; the descriptor Mode = first row index in its table):
// per chunk its sector offset from the file's data start and whether it is a zlib chunk (row high bit; clear =
// stored raw), then the file's total sector count.
func (a *Archive) ChunkRows(index int) (offsets []uint32, zlibbed []bool, total uint32, err error) {
	e := &a.Entries[index]
	if !e.IsCompressed() {
		return nil, nil, 0, fmt.Errorf("%s is not compressed", e.Name)
	}
	n := int64(a.Header.FileCount)
	r := a.Header.Reserved
	base := int64(0x30) + n*16
	tbase := [3]int64{base, base + int64(r[0])*4, base + int64(r[0])*4 + int64(r[1])*2}
	width := [3]int64{4, 2, 1}
	t := RowTable(e.Descriptor.DecompressedSize)
	chunks := int64((e.Descriptor.DecompressedSize + ChunkDecompressedSize - 1) / ChunkDecompressedSize)
	if chunks == 0 {
		chunks = 1
	}
	if int64(e.Descriptor.Mode)+chunks+1 > int64(r[t]) {
		return nil, nil, 0, fmt.Errorf("%s: rows %d+%d past table %d (%d rows)", e.Name, e.Descriptor.Mode, chunks+1, t, r[t])
	}
	buf := make([]byte, (chunks+1)*width[t])
	if _, err := a.file.ReadAt(buf, tbase[t]+int64(e.Descriptor.Mode)*width[t]); err != nil {
		return nil, nil, 0, fmt.Errorf("read chunk rows: %w", err)
	}
	for j := int64(0); j <= chunks; j++ {
		var v uint32
		var z bool
		switch t {
		case 0:
			lo, hi := uint32(a.byteOrder.Uint16(buf[j*4:])), uint32(a.byteOrder.Uint16(buf[j*4+2:]))
			v, z = lo|(hi&0x7FFF)<<16, hi&0x8000 != 0
		case 1:
			w := uint32(a.byteOrder.Uint16(buf[j*2:]))
			v, z = w&0x7FFF, w&0x8000 != 0
			if j == chunks {
				v = w
			}
		case 2:
			v, z = uint32(buf[j]&0x7F), buf[j]&0x80 != 0
			if j == chunks {
				v = uint32(buf[j])
			}
		}
		if j == chunks {
			total = v
		} else {
			offsets, zlibbed = append(offsets, v), append(zlibbed, z)
		}
	}
	return offsets, zlibbed, total, nil
}

// ExtractFile extracts a single file from the archive to the given writer.
func (a *Archive) ExtractFile(index int, w io.Writer) error {
	if index < 0 || index >= len(a.Entries) {
		return fmt.Errorf("file index %d out of range [0, %d)", index, len(a.Entries))
	}

	entry := &a.Entries[index]

	if !entry.IsCompressed() {
		return a.extractUncompressed(entry, w)
	}

	return a.extractCompressed(entry, w)
}

// ExtractRawData extracts the raw, potentially compressed blocks of data for a file to the writer.
func (a *Archive) ExtractRawData(index int, w io.Writer) error {
	if index < 0 || index >= len(a.Entries) {
		return fmt.Errorf("file index %d out of range [0, %d)", index, len(a.Entries))
	}

	entry := &a.Entries[index]

	if !entry.IsCompressed() {
		return a.extractUncompressed(entry, w)
	}

	// The file's stored span is its total sector count from the chunk rows (exact, including stored-raw chunks).
	_, _, total, err := a.ChunkRows(index)
	if err != nil {
		return err
	}
	offset := int64(entry.Descriptor.DataOffset)
	pos := offset + int64(total)*ChunkAlignment
	if n := a.file.Size(); pos > n {
		pos = n
	}
	sr := io.NewSectionReader(a.file, offset, pos-offset)
	_, err = io.Copy(w, sr)
	return err
}

// extractUncompressed copies raw uncompressed data from the archive.
func (a *Archive) extractUncompressed(entry *FileEntry, w io.Writer) error {
	offset := int64(entry.Descriptor.DataOffset)
	size := int64(entry.Descriptor.DecompressedSize)

	sr := io.NewSectionReader(a.file, offset, size)
	_, err := io.Copy(w, sr)
	return err
}

// extractCompressed unpacks a file chunk by chunk, 32 KiB each, as the engine does: the chunk rows say where every
// chunk starts (in sectors) and whether it is packed. A packed chunk is its length (2 bytes, big-endian) and a zlib
// stream; the others are stored as they are.
func (a *Archive) extractCompressed(entry *FileEntry, w io.Writer) error {
	left := int64(entry.Descriptor.DecompressedSize)
	if left == 0 {
		return nil
	}
	rows, packed, _, err := a.ChunkRows(int(entry.Index))
	if err != nil {
		return err
	}
	for i, row := range rows {
		at, want := int64(entry.Descriptor.DataOffset)+int64(row)*ChunkAlignment, min(left, ChunkDecompressedSize)
		out := make([]byte, want)
		if !packed[i] {
			_, err = a.file.ReadAt(out, at)
		} else {
			var size [2]byte
			if _, err = a.file.ReadAt(size[:], at); err == nil {
				var z io.ReadCloser
				if z, err = zlib.NewReader(io.NewSectionReader(a.file, at+2, int64(binary.BigEndian.Uint16(size[:])))); err == nil {
					_, err = io.ReadFull(z, out)
					z.Close()
				}
			}
		}
		if err != nil {
			return fmt.Errorf("%s: chunk %d of %d: %w", entry.Name, i+1, len(rows), err)
		}
		if _, err = w.Write(out); err != nil {
			return err
		}
		left -= want
	}
	return nil
}

// SanitizePath converts an absolute game path like
// "c:/tfb/content/builddata/win/foo.texs" into a relative path
// suitable for extraction (e.g., "builddata/win/foo.texs").
func SanitizePath(name string) string {
	// Normalise separators
	name = strings.ReplaceAll(name, "\\", "/")

	// Strip drive letter prefix (e.g., "c:/")
	if len(name) >= 3 && name[1] == ':' && name[2] == '/' {
		name = name[3:]
	}

	// Strip leading slash
	name = strings.TrimLeft(name, "/")

	// Try to strip common prefixes used by Toys for Bob
	prefixes := []string{
		"tfb/content/",
		"content/",
	}
	lower := strings.ToLower(name)
	for _, prefix := range prefixes {
		if strings.HasPrefix(lower, prefix) {
			name = name[len(prefix):]
			break
		}
	}

	return name
}
