package iga

import (
	"bytes"
	"compress/zlib"
	"encoding/binary"
	"fmt"
	"io"
	"os"
	"runtime"
	"sort"
	"sync"
)

// RepackEntry describes a single file to include in a repacked archive.
type RepackEntry struct {
	Name             string // Original path stored in the nametable
	CRC              uint32 // FNV-1a hash of the name
	Data             []byte // File contents (uncompressed, or raw compressed if KeepZlib is true)
	Offset           uint32 // Optional original offset to preserve file layout order
	DecompressedSize uint32 // Required if KeepZlib is true
	Mode             uint32 // Required if KeepZlib is true (original mode index)
	// Source chunk rows for KeepZlib data copied from an archive (RepackFromArchive): sector offsets, zlib flags
	// and total sectors. When set they are used as-is instead of walking Data (which cannot tell stored chunks).
	ChunkOffsets []uint32
	ChunkZlib    []bool
	TotalSectors uint32
}

// RepackOptions controls how the archive is written.
type RepackOptions struct {
	Version            uint32    // Archive version (default 0x02)
	MemoryPoolIndex    uint32    // Memory pool index from original header
	OriginalReserved   [4]uint32 // Unused: the row tables are chosen per file by size (see Repack)
	OriginalProperties []uint16  // Optional raw properties table from original archive
	KeepZlib           bool      // If true, entries' Data fields contain raw compressed bytes
	Compressed         bool      // chunk-compress even when MemoryPoolIndex is not 1 (it is really the hash search range, see HashRange)
	NoVerify           bool      // skip reading a written pieces list back (for large generated caches)
	uncompressed       bool      // not even then
}

// Repack writes a new IGA archive to outputPath using the given entries.
// If MemoryPoolIndex is 1, it chunk-compresses the files using zlib.
// Entries are sorted by CRC for the hash lookup table.
func Repack(outputPath string, entries []RepackEntry, opts RepackOptions) error {
	f, err := os.Create(outputPath)
	if err != nil {
		return fmt.Errorf("create output: %w", err)
	}
	err = repackTo(f, entries, opts)
	if e := f.Close(); err == nil {
		err = e
	}
	return err
}

// repackTo writes from front to back; what it leaves out are zeros.
func repackTo(f io.WriteSeeker, entries []RepackEntry, opts RepackOptions) error {
	if opts.Version == 0 {
		opts.Version = 0x02
	}

	n := uint32(len(entries))
	if n == 0 {
		return fmt.Errorf("no entries to pack")
	}

	// Sort entries by CRC (ascending) as required by the engine's hash search
	sorted := make([]RepackEntry, len(entries))
	copy(sorted, entries)
	sort.Slice(sorted, func(i, j int) bool {
		return sorted[i].CRC < sorted[j].CRC
	})

	isCompressed := !opts.uncompressed && (opts.MemoryPoolIndex == 1 && !opts.KeepZlib || opts.Compressed)

	// We determine the data layout order.
	// If entries contain original offset values, we order their data region placement accordingly.
	hasOffsets := false
	for _, entry := range entries {
		if entry.Offset != 0 {
			hasOffsets = true
			break
		}
	}

	layoutOrder := make([]RepackEntry, len(sorted))
	copy(layoutOrder, sorted)

	if hasOffsets {
		// Sort layoutOrder by original Offset
		sort.Slice(layoutOrder, func(i, j int) bool {
			return layoutOrder[i].Offset < layoutOrder[j].Offset
		})
	}

	type CompressedFile struct {
		CRC          uint32
		Data         []byte
		ChunkOffsets []uint32 // sector offsets relative to the start of the file's data
		Zlib         []bool   // per chunk: zlib (row high bit) or stored raw; nil = all zlib
		TotalSectors uint32
	}

	compressedMap := make(map[uint32]*CompressedFile)

	if isCompressed {
		for _, entry := range layoutOrder {
			if opts.KeepZlib && entry.ChunkOffsets != nil {
				compressedMap[entry.CRC] = &CompressedFile{CRC: entry.CRC, Data: entry.Data, ChunkOffsets: entry.ChunkOffsets,
					Zlib: entry.ChunkZlib, TotalSectors: entry.TotalSectors}
				continue
			}
			if opts.KeepZlib {
				var chunkOffsets []uint32
				remaining := int64(entry.DecompressedSize)
				pos := int64(0)
				fileChunksCount := 0

				for remaining > 0 {
					if pos+2 > int64(len(entry.Data)) {
						break
					}
					compSize := int64(binary.BigEndian.Uint16(entry.Data[pos : pos+2]))
					if compSize == 0 {
						pos = int64(alignUp32(uint32(pos+2), ChunkAlignment))
						continue
					}

					chunkOffsets = append(chunkOffsets, uint32(pos)/ChunkAlignment)

					chunkSize := int64(ChunkDecompressedSize)
					if remaining < chunkSize {
						chunkSize = remaining
					}
					remaining -= chunkSize

					pos = int64(alignUp32(uint32(pos+2+compSize), ChunkAlignment))
					fileChunksCount++
				}

				totalSectors := uint32(len(entry.Data)) / ChunkAlignment
				if fileChunksCount == 0 {
					chunkOffsets = append(chunkOffsets, 0)
				}

				compressedMap[entry.CRC] = &CompressedFile{
					CRC:          entry.CRC,
					Data:         entry.Data,
					ChunkOffsets: chunkOffsets,
					TotalSectors: totalSectors,
				}
				continue
			}

			var fileBuf bytes.Buffer
			data := entry.Data
			remaining := len(data)
			offset := 0

			var chunkOffsets []uint32
			fileChunksCount := 0

			for remaining > 0 {
				chunkSize := ChunkDecompressedSize
				if remaining < chunkSize {
					chunkSize = remaining
				}

				rawChunk := data[offset : offset+chunkSize]

				// Sector offset of this chunk relative to start of file data
				chunkOffsets = append(chunkOffsets, uint32(fileBuf.Len())/ChunkAlignment)

				// Compress chunk
				var compBuf bytes.Buffer
				zw, err := zlib.NewWriterLevel(&compBuf, zlib.BestCompression)
				if err != nil {
					return fmt.Errorf("zlib init error: %w", err)
				}
				if _, err := zw.Write(rawChunk); err != nil {
					return fmt.Errorf("zlib write error: %w", err)
				}
				zw.Close()

				compBytes := compBuf.Bytes()
				compSize := len(compBytes)

				// Write size prefix
				sizeBuf := make([]byte, 2)
				binary.BigEndian.PutUint16(sizeBuf, uint16(compSize))

				fileBuf.Write(sizeBuf)
				fileBuf.Write(compBytes)

				// Align to next boundary (zero padded)
				padLen := alignUp32(uint32(fileBuf.Len()), ChunkAlignment) - uint32(fileBuf.Len())
				if padLen > 0 {
					fileBuf.Write(make([]byte, padLen))
				}

				fileChunksCount++
				offset += chunkSize
				remaining -= chunkSize
			}

			totalSectors := uint32(fileBuf.Len()) / ChunkAlignment
			if fileChunksCount == 0 {
				// Empty file has at least 1 chunk placeholder
				chunkOffsets = append(chunkOffsets, 0)
			}

			compressedMap[entry.CRC] = &CompressedFile{
				CRC:          entry.CRC,
				Data:         fileBuf.Bytes(),
				ChunkOffsets: chunkOffsets,
				TotalSectors: totalSectors,
			}
		}
	}

	// Chunk-property tables. A compressed file's rows are one per chunk (the chunk's sector offset from the start of
	// the file's data, high bit set) plus one with the file's total sector count, all in one of three tables. The
	// engine picks the table, i.e. the row width, from the file's DECOMPRESSED size in 2 KiB sectors (holds for all
	// 102 retail archives): < 0x80 sectors -> table 2 (1-byte rows), < 0x8000 -> table 1 (2-byte rows), else table 0
	// (4-byte rows), so the worst-case (stored) offsets always fit. The descriptor's Mode is the file's first row
	// index within its table; header 0x20/0x24/0x28 hold the three row counts. Choosing the table by file kind
	// instead (all paks in 1-byte rows) broke HungryHippo, whose ~300 KB paks need 2-byte rows: crash on load.
	tableOf := func(e RepackEntry) int {
		if opts.KeepZlib {
			return RowTable(e.DecompressedSize)
		}
		return RowTable(uint32(len(e.Data)))
	}

	var tableCount [3]uint32
	tableIndex := make(map[uint32]uint32)
	var chunkProps []byte
	if isCompressed {
		for t := 0; t < 3; t++ {
			for _, entry := range layoutOrder {
				if tableOf(entry) != t {
					continue
				}
				cf := compressedMap[entry.CRC]
				tableIndex[entry.CRC] = tableCount[t]
				for j, sec := range append(append([]uint32{}, cf.ChunkOffsets...), cf.TotalSectors) {
					last := j == len(cf.ChunkOffsets)
					flag := !last && (cf.Zlib == nil || cf.Zlib[j])
					switch t {
					case 0:
						hi := sec >> 16
						if flag {
							hi |= 0x8000
						}
						chunkProps = binary.LittleEndian.AppendUint16(chunkProps, uint16(sec&0xFFFF))
						chunkProps = binary.LittleEndian.AppendUint16(chunkProps, uint16(hi))
					case 1:
						if sec >= 0x8000 || (last && sec > 0xFFFF) {
							return fmt.Errorf("%s: sector %d does not fit a 2-byte chunk row", entry.Name, sec)
						}
						if flag {
							sec |= 0x8000
						}
						chunkProps = binary.LittleEndian.AppendUint16(chunkProps, uint16(sec))
					case 2:
						if (!last && sec >= 0x80) || sec > 0xFF {
							return fmt.Errorf("%s: sector %d does not fit a 1-byte chunk row", entry.Name, sec)
						}
						if flag {
							sec |= 0x80
						}
						chunkProps = append(chunkProps, byte(sec))
					}
					tableCount[t]++
				}
			}
		}
	}

	var firstDataOffset uint32
	fileTableSize := n*16 + uint32(len(chunkProps))
	firstDataOffset = alignUp32(uint32(0x30)+fileTableSize, ChunkAlignment)

	hashSearchDiv := uint32(0xFFFFFFFF) / n

	headerBuf := make([]byte, firstDataOffset)

	// Write magic
	binary.LittleEndian.PutUint32(headerBuf[0x00:], Magic)
	// Version
	binary.LittleEndian.PutUint32(headerBuf[0x04:], opts.Version)
	// FileTableSize
	binary.LittleEndian.PutUint32(headerBuf[0x08:], fileTableSize)
	// FileCount
	binary.LittleEndian.PutUint32(headerBuf[0x0C:], n)
	// HashSearchDiv
	binary.LittleEndian.PutUint32(headerBuf[0x10:], hashSearchDiv)
	// "MemoryPoolIndex": the hash search range; the source's value unless this set of names needs more
	hashes := make([]uint32, n)
	for i, e := range sorted {
		hashes[i] = e.CRC
	}
	binary.LittleEndian.PutUint32(headerBuf[0x14:], max(opts.MemoryPoolIndex, HashRange(hashes)))

	// Set Reserved fields to the number of properties in each table
	binary.LittleEndian.PutUint32(headerBuf[0x20:], tableCount[0])
	binary.LittleEndian.PutUint32(headerBuf[0x24:], tableCount[1])
	binary.LittleEndian.PutUint32(headerBuf[0x28:], tableCount[2])

	// Write CRCs at 0x30
	for i, entry := range sorted {
		binary.LittleEndian.PutUint32(headerBuf[0x30+uint32(i)*4:], entry.CRC)
	}

	entryOffsets := make(map[uint32]uint32)
	currentOffset := firstDataOffset

	for _, entry := range layoutOrder {
		entryOffsets[entry.CRC] = currentOffset
		var dataSize uint32
		if isCompressed {
			dataSize = uint32(len(compressedMap[entry.CRC].Data))
		} else {
			dataSize = uint32(len(entry.Data))
		}
		currentOffset = alignUp32(currentOffset+dataSize, ChunkAlignment)
	}

	// Write descriptors in CRC-sorted order
	descBase := 0x30 + n*4
	for i, entry := range sorted {
		offsetVal := entryOffsets[entry.CRC]
		var size uint32
		var mode uint32

		if isCompressed {
			if opts.KeepZlib {
				size = entry.DecompressedSize
			} else {
				size = uint32(len(entry.Data))
			}
			mode = tableIndex[entry.CRC] // rows are rebuilt above, so never the source archive's Mode
		} else {
			size = uint32(len(entry.Data))
			mode = ModeUncompressed
		}

		dOff := descBase + uint32(i)*12
		binary.LittleEndian.PutUint32(headerBuf[dOff+0:], offsetVal)
		binary.LittleEndian.PutUint32(headerBuf[dOff+4:], size)
		binary.LittleEndian.PutUint32(headerBuf[dOff+8:], mode)
	}

	// Write chunk properties table
	if isCompressed {
		copy(headerBuf[descBase+n*12:], chunkProps)
	}

	// Nametable starts after all file data (aligned)
	nametableOffset := currentOffset

	// Build nametable
	nametable := buildNametable(sorted)
	nametableSize := uint32(len(nametable))

	// Write nametable offset and size in header
	binary.LittleEndian.PutUint32(headerBuf[0x18:], nametableOffset)
	binary.LittleEndian.PutUint32(headerBuf[0x1C:], nametableSize)

	// Write header + table to file
	if _, err := f.Write(headerBuf); err != nil {
		return fmt.Errorf("write header: %w", err)
	}

	// Write file data sequentially as specified by layoutOrder
	for _, entry := range layoutOrder {
		offsetVal := entryOffsets[entry.CRC]
		if _, err := f.Seek(int64(offsetVal), io.SeekStart); err != nil {
			return fmt.Errorf("seek to file %s data: %w", entry.Name, err)
		}

		if isCompressed {
			cData := compressedMap[entry.CRC].Data
			if _, err := f.Write(cData); err != nil {
				return fmt.Errorf("write compressed file %s data: %w", entry.Name, err)
			}
		} else {
			if _, err := f.Write(entry.Data); err != nil {
				return fmt.Errorf("write file %s data: %w", entry.Name, err)
			}
		}
	}

	// Write nametable
	if _, err := f.Seek(int64(nametableOffset), io.SeekStart); err != nil {
		return fmt.Errorf("seek to nametable: %w", err)
	}
	if _, err := f.Write(nametable); err != nil {
		return fmt.Errorf("write nametable: %w", err)
	}

	return nil
}

// packers limits how many chunks are compressed at once, over all archives being written.
var packers = make(chan struct{}, runtime.NumCPU())

// compressChunks is a file the way a compressed archive stores it: 32 KiB pieces, each a size, a zlib stream and padding.
func compressChunks(data []byte) ([]byte, error) {
	out := make([][]byte, (len(data)+ChunkDecompressedSize-1)/ChunkDecompressedSize)
	var wg sync.WaitGroup
	for i := range out {
		wg.Add(1)
		packers <- struct{}{}
		go func() {
			defer func() { <-packers; wg.Done() }()
			raw := data[i*ChunkDecompressedSize : min((i+1)*ChunkDecompressedSize, len(data))]
			if CompressChunk != nil {
				out[i] = CompressChunk(raw)
				return
			}
			var b bytes.Buffer
			zw, _ := zlib.NewWriterLevel(&b, zlib.BestCompression)
			zw.Write(raw)
			zw.Close()
			out[i] = b.Bytes()
		}()
	}
	wg.Wait()
	var buf bytes.Buffer
	for _, c := range out {
		if len(c) > 0xFFFF {
			return nil, fmt.Errorf("a compressed chunk has %d bytes", len(c))
		}
		buf.Write(binary.BigEndian.AppendUint16(nil, uint16(len(c))))
		buf.Write(c)
		if pad := alignUp32(uint32(buf.Len()), ChunkAlignment) - uint32(buf.Len()); pad > 0 {
			buf.Write(make([]byte, pad))
		}
	}
	return buf.Bytes(), nil
}

// RepackFromArchive creates a new archive from an existing one, optionally
// replacing specific files. replacements maps original file names to new data.
// Files not in the replacements map are copied from the original archive.
// CompressChunk, when set, compresses each 32 KiB chunk of replaced files (a complete zlib stream).
var CompressChunk func([]byte) []byte

func RepackFromArchive(srcPath, dstPath string, replacements map[string][]byte) error {
	return RepackAdding(srcPath, dstPath, replacements, nil)
}

// AddedFile is a file an archive did not have. CRC is its name hash.
type AddedFile struct {
	Name string
	CRC  uint32
	Data []byte
}

// RepackAdding is RepackFromArchive with more files, stored after the others.
func RepackAdding(srcPath, dstPath string, replacements map[string][]byte, added []AddedFile) error {
	arc, err := Open(srcPath)
	if err != nil {
		return fmt.Errorf("open source: %w", err)
	}
	defer arc.Close()

	entries := make([]RepackEntry, len(arc.Entries))
	compressed := arc.Pieces // (what a list of pieces stands for is uncompressed; its copies are not)
	for i := range arc.Entries {
		compressed = compressed || arc.Entries[i].IsCompressed()
	}

	for i, fe := range arc.Entries {
		entries[i].Name = fe.Name
		entries[i].CRC = fe.CRC
		entries[i].Offset = fe.Descriptor.DataOffset
		entries[i].DecompressedSize = fe.Descriptor.DecompressedSize
		entries[i].Mode = fe.Descriptor.Mode

		if replacement, ok := replacements[fe.Name]; ok {
			// The descriptor's DecompressedSize must reflect the *actual*
			// decompressed length of the replacement content, not the
			// original file it's replacing. This field is load-bearing on
			// two separate paths that both walk it as a byte-count loop
			// bound rather than trusting the physical chunk stream:
			//   - Repack()'s own KeepZlib chunk-offset walk just below,
			//     which reconstructs this entry's chunk-properties-table
			//     rows by decrementing a `remaining` counter seeded from
			//     this value; a stale (too-small) value stops that walk
			//     before it reaches chunks that are physically present in
			//     the replacement data, silently dropping them from the
			//     properties table.
			//   - iga.go's extractCompressed/ExtractRawData, which use the
			//     descriptor's DecompressedSize the same way on read-back
			//     (by this tool or, presumably, the game's own loader).
			// Leaving it stale (the pre-existing bug this fixes) is
			// harmless only for edits that don't cross a 32KB chunk
			// boundary; it silently truncates/corrupts anything that does.
			entries[i].DecompressedSize = uint32(len(replacement))

			if compressed {
				if entries[i].Data, err = compressChunks(replacement); err != nil {
					return err
				}
			} else {
				entries[i].Data = replacement
			}
		} else {
			// Extract raw compressed data from original
			var buf bytes.Buffer
			if arc.Pieces {
				if err := arc.ExtractFile(i, &buf); err != nil {
					return fmt.Errorf("extract file %d (%s): %w", i, fe.Name, err)
				}
				if entries[i].Data, err = compressChunks(buf.Bytes()); err != nil {
					return err
				}
				continue
			}
			if err := arc.ExtractRawData(i, &buf); err != nil {
				return fmt.Errorf("extract raw file %d (%s): %w", i, fe.Name, err)
			}
			entries[i].Data = buf.Bytes()
			if fe.IsCompressed() {
				offs, zl, total, err := arc.ChunkRows(i)
				if err != nil {
					return fmt.Errorf("chunk rows of %s: %w", fe.Name, err)
				}
				entries[i].ChunkOffsets, entries[i].ChunkZlib, entries[i].TotalSectors = offs, zl, total
			}
		}
	}

	var last uint32
	for _, e := range entries {
		last = max(last, e.Offset)
	}
	for k, f := range added {
		e := RepackEntry{Name: f.Name, CRC: f.CRC, Data: f.Data, Offset: last + 1 + uint32(k), DecompressedSize: uint32(len(f.Data)), Mode: ModeUncompressed}
		for _, o := range entries {
			if o.CRC == f.CRC {
				return fmt.Errorf("%s: already has %s", srcPath, f.Name)
			}
		}
		if compressed {
			if e.Data, err = compressChunks(f.Data); err != nil {
				return err
			}
		}
		entries = append(entries, e)
	}

	opts := RepackOptions{
		Version:          arc.Header.Version,
		MemoryPoolIndex:  arc.Header.MemoryPoolIndex,
		OriginalReserved: arc.Header.Reserved,
		KeepZlib:         true,
		Compressed:       compressed,
	}

	return Repack(dstPath, entries, opts)
}

// buildNametable constructs the nametable bytes:
// [N × uint32 offsets] [null-terminated strings]
func buildNametable(entries []RepackEntry) []byte {
	n := len(entries)

	// Calculate string section offset (after the N offset entries)
	stringBase := uint32(n * 4)

	// Build string data
	var strData []byte
	offsets := make([]uint32, n)

	for i, entry := range entries {
		offsets[i] = stringBase + uint32(len(strData))
		strData = append(strData, []byte(entry.Name)...)
		strData = append(strData, 0) // null terminator
	}

	// Build complete nametable
	result := make([]byte, int(stringBase)+len(strData))
	for i, off := range offsets {
		binary.LittleEndian.PutUint32(result[i*4:], off)
	}
	copy(result[stringBase:], strData)

	return result
}

// alignUp32 rounds val up to the next multiple of align.
func alignUp32(val, align uint32) uint32 {
	if val%align == 0 {
		return val
	}
	return ((val + align - 1) / align) * align
}
