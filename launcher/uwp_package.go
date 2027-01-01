package main

// Streaming UWP/Xbox package writer and checker. Payload files are read in
// 64 KiB blocks and the output is written straight to disk, so a multi-gigabyte
// game package needs no payload-sized memory.  Appx refuses ZIP64 extra fields
// on records and therefore archives past 4 GiB - 1; this writer checks that
// limit before writing and compresses the small helper files (runtime exe,
// DLLs) so the ~4.2 GB installed game fits.

import (
	"bufio"
	"bytes"
	"compress/flate"
	"crypto/sha256"
	"encoding/base64"
	"encoding/binary"
	"encoding/xml"
	"errors"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

// Appx record fields are 32-bit and 0xffffffff is the ZIP64 extra-field
// sentinel; records carrying ZIP64 extras are refused by the Xbox installer
// (0x8007000B).  Keep sizes and record offsets strictly below the sentinel.
const uwpZip32Max = 0xfffffffe

var errUwpSize = errors.New("Xbox package exceeds its size limit")

type uwpStreamInput struct {
	Name     string
	Data     []byte // use when Open == nil; nil means an empty file
	Open     func() (io.ReadCloser, error)
	Size     int64 // source size when Open != nil (for the deflate decision)
	Compress bool  // try deflate when the source is at most 64 MiB
}

type uwpStreamPrepared struct {
	in        uwpStreamInput
	name      string // normalized package path, forward slashes
	zipName   string
	size      int64
	crc       uint32
	method    uint16
	payload   int64
	lfhSize   int
	offset    int64
	blocks    [][32]byte
	blockComp []uint32 // nil for stored entries
	compData  []byte   // deflated payload when method == 8
}

type uwpStreamEntry struct {
	name         string
	method       uint16
	crc          uint32
	compressed   uint32
	uncompressed uint32
	offset       uint32
}

func uwpStreamLocalSize(name string) int { return 30 + len(name) }

// uwpStreamRecord32 narrows one Appx record field after rejecting negative
// values and the 32-bit ZIP64 sentinel (which would force a forbidden extra).
func uwpStreamRecord32(v int64, what, name string) (uint32, error) {
	if v < 0 || v > uwpZip32Max {
		return 0, fmt.Errorf("%w: %s: %s %d does not fit Appx's 32-bit record field (max %d)", errUwpSize, name, what, v, uwpZip32Max)
	}
	return uint32(v), nil
}

func uwpStreamLocalHeader(name string, method uint16, crc, csize, usize uint32) []byte {
	flags := uint16(0)
	for i := 0; i < len(name); i++ {
		if name[i] >= 0x80 {
			flags |= 0x800
			break
		}
	}
	h := make([]byte, 30+len(name))
	le := binary.LittleEndian
	le.PutUint32(h[0:], 0x04034b50)
	le.PutUint16(h[4:], 20)
	le.PutUint16(h[6:], flags)
	le.PutUint16(h[8:], method)
	le.PutUint16(h[10:], 0)
	le.PutUint16(h[12:], 0x0021)
	le.PutUint32(h[14:], crc)
	le.PutUint32(h[18:], csize)
	le.PutUint32(h[22:], usize)
	le.PutUint16(h[26:], uint16(len(name)))
	le.PutUint16(h[28:], 0)
	copy(h[30:], name)
	return h
}

func uwpStreamCentralDir(entries []uwpStreamEntry, start uint64) []byte {
	var cdb bytes.Buffer
	le := binary.LittleEndian
	for _, e := range entries {
		flags := uint16(0)
		for i := 0; i < len(e.name); i++ {
			if e.name[i] >= 0x80 {
				flags |= 0x800
				break
			}
		}
		c := make([]byte, 46)
		le.PutUint32(c[0:], 0x02014b50)
		le.PutUint16(c[4:], 45)
		le.PutUint16(c[6:], 20)
		le.PutUint16(c[8:], flags)
		le.PutUint16(c[10:], e.method)
		le.PutUint16(c[12:], 0)
		le.PutUint16(c[14:], 0x0021)
		le.PutUint32(c[16:], e.crc)
		le.PutUint32(c[20:], e.compressed)
		le.PutUint32(c[24:], e.uncompressed)
		le.PutUint16(c[28:], uint16(len(e.name)))
		le.PutUint16(c[30:], 0)
		le.PutUint16(c[32:], 0)
		le.PutUint16(c[34:], 0)
		le.PutUint16(c[36:], 0)
		le.PutUint32(c[38:], 0)
		le.PutUint32(c[42:], e.offset)
		cdb.Write(c)
		cdb.WriteString(e.name)
	}
	cdSize := uint64(cdb.Len())
	cd := cdb.Bytes()
	trailer := uwpStreamZip64Trailer(uint64(len(entries)), start, cdSize)
	out := make([]byte, 0, len(cd)+len(trailer))
	out = append(out, cd...)
	out = append(out, trailer...)
	return out
}

// uwpStreamZip64Trailer is the ZIP64 end record + locator + sentinel classic
// EOCD that follows a central directory starting at start.  Kept separate so
// the checker can rebuild the unsigned directory's trailer for AXCD.
func uwpStreamZip64Trailer(count, start, cdSize uint64) []byte {
	le := binary.LittleEndian
	var z bytes.Buffer
	z64off := start + cdSize // wide arithmetic: a 32-bit add could wrap before 4 GiB
	r := make([]byte, 56)
	le.PutUint32(r[0:], 0x06064b50)
	le.PutUint64(r[4:], 44)
	le.PutUint16(r[12:], 45)
	le.PutUint16(r[14:], 45)
	le.PutUint32(r[16:], 0)
	le.PutUint32(r[20:], 0)
	le.PutUint64(r[24:], count)
	le.PutUint64(r[32:], count)
	le.PutUint64(r[40:], cdSize)
	le.PutUint64(r[48:], start)
	z.Write(r)
	r = make([]byte, 20)
	le.PutUint32(r[0:], 0x07064b50)
	le.PutUint32(r[4:], 0)
	le.PutUint64(r[8:], z64off)
	le.PutUint32(r[16:], 1)
	z.Write(r)
	r = make([]byte, 22)
	le.PutUint32(r[0:], 0x06054b50)
	le.PutUint16(r[4:], 0)
	le.PutUint16(r[6:], 0)
	le.PutUint16(r[8:], 0xffff)
	le.PutUint16(r[10:], 0xffff)
	le.PutUint32(r[12:], 0xffffffff)
	le.PutUint32(r[16:], 0xffffffff)
	le.PutUint16(r[20:], 0)
	z.Write(r)
	return z.Bytes()
}

func uwpBlockHashesBytes(data []byte) [][32]byte {
	var hs [][32]byte
	for off := 0; off < len(data); off += 65536 {
		end := off + 65536
		if end > len(data) {
			end = len(data)
		}
		hs = append(hs, sha256.Sum256(data[off:end]))
	}
	return hs
}

// uwpDeflateBlocks compresses one 64 KiB block at a time into a single raw
// DEFLATE stream, exactly like OpenAppx's blockmap.deflate_blocks: every
// block is flushed at a byte boundary as a full flush (the empty stored block
// whose LEN/NLEN bytes are 00 00 ff ff; its header bits share the preceding
// byte with the end of the data block, so the first byte varies), resetting
// the LZ77 dictionary by starting a fresh compressor for each block; the
// stream ends with the 2-byte empty final block (03 00) that belongs to no
// AppxBlockMap block size.  zlib's Z_FULL_FLUSH is not exposed by Go's
// compress/flate, and its shared-writer Flush keeps the dictionary; a fresh
// writer per block gives the same independent-block structure while keeping
// Block/@Size equal to each block's exact boundary.
func uwpDeflateBlocks(data []byte) ([]byte, []uint32, error) {
	if len(data) == 0 {
		return []byte{0x03, 0x00}, nil, nil
	}
	var out []byte
	sizes := make([]uint32, 0, (len(data)+65535)/65536)
	fullFlush := []byte{0x00, 0x00, 0xff, 0xff}
	for off := 0; off < len(data); off += 65536 {
		end := off + 65536
		if end > len(data) {
			end = len(data)
		}
		var b bytes.Buffer
		zw, err := flate.NewWriter(&b, 6)
		if err != nil {
			return nil, nil, err
		}
		if _, err := zw.Write(data[off:end]); err != nil {
			return nil, nil, err
		}
		if err := zw.Flush(); err != nil {
			return nil, nil, err
		}
		raw := append([]byte(nil), b.Bytes()...)
		zw.Close() // appends a final 03 00 to b; discard it, the whole stream gets one at the end
		if len(raw) < len(fullFlush) || !bytes.Equal(raw[len(raw)-len(fullFlush):], fullFlush) {
			tail := raw
			if len(tail) > 16 {
				tail = tail[len(tail)-16:]
			}
			return nil, nil, fmt.Errorf("internal error: deflate block did not end in a full-flush marker (len=%d tail=% x)", len(raw), tail)
		}
		if uint64(len(raw)) > uwpZip32Max {
			return nil, nil, errors.New("deflate block is too large")
		}
		sizes = append(sizes, uint32(len(raw)))
		out = append(out, raw...)
	}
	out = append(out, 0x03, 0x00)
	return out, sizes, nil
}

func uwpScanStream(r io.Reader) ([][32]byte, int64, uint32, error) {
	var hs [][32]byte
	h := crc32.NewIEEE()
	buf := make([]byte, 65536)
	var total int64
	for {
		n, err := io.ReadFull(r, buf)
		if n > 0 {
			hs = append(hs, sha256.Sum256(buf[:n]))
			h.Write(buf[:n])
			total += int64(n)
		}
		if err == io.EOF || err == io.ErrUnexpectedEOF {
			break
		}
		if err != nil {
			return nil, 0, 0, err
		}
	}
	return hs, total, h.Sum32(), nil
}

func uwpPrepareOne(in uwpStreamInput, name string) (*uwpStreamPrepared, error) {
	p := &uwpStreamPrepared{in: in, name: name, zipName: strings.ReplaceAll(name, "\\", "/")}
	p.lfhSize = uwpStreamLocalSize(p.zipName)
	if p.lfhSize > 0xffff {
		return nil, fmt.Errorf("%s: package path too long", name)
	}
	// Only files whose size is known to be small are deflated, to keep memory
	// bounded while the multi-gigabyte data files are streamed stored.
	compress := false
	if in.Compress {
		sz := in.Size
		if in.Open == nil {
			sz = int64(len(in.Data))
		}
		compress = sz >= 0 && sz <= 64<<20
	}
	if in.Open == nil {
		data := in.Data
		p.size = int64(len(data))
		p.crc = crc32.ChecksumIEEE(data)
		p.blocks = uwpBlockHashesBytes(data)
		if compress && len(data) > 0 {
			comp, bs, err := uwpDeflateBlocks(data)
			if err != nil {
				return nil, fmt.Errorf("%s: %w", name, err)
			}
			if len(comp) < len(data) {
				p.method, p.compData, p.blockComp = 8, comp, bs
				p.payload = int64(len(comp))
			}
		}
		if p.method == 0 {
			p.payload = p.size
		}
	} else if compress {
		r, err := in.Open()
		if err != nil {
			return nil, err
		}
		data, rerr := io.ReadAll(r)
		r.Close()
		if rerr != nil {
			return nil, rerr
		}
		if in.Size >= 0 && int64(len(data)) != in.Size {
			return nil, fmt.Errorf("%s: size changed during packing", name)
		}
		p.size = int64(len(data))
		p.crc = crc32.ChecksumIEEE(data)
		p.blocks = uwpBlockHashesBytes(data)
		if len(data) > 0 {
			comp, bs, err := uwpDeflateBlocks(data)
			if err != nil {
				return nil, fmt.Errorf("%s: %w", name, err)
			}
			if len(comp) < len(data) {
				p.method, p.compData, p.blockComp = 8, comp, bs
				p.payload = int64(len(comp))
			}
		}
		if p.method == 0 {
			p.payload = p.size
		}
	} else {
		r, err := in.Open()
		if err != nil {
			return nil, err
		}
		hs, sz, crc, err := uwpScanStream(r)
		r.Close()
		if err != nil {
			return nil, err
		}
		p.blocks, p.size, p.crc = hs, sz, crc
		p.payload = p.size
	}
	if _, err := uwpStreamRecord32(p.size, "uncompressed size", name); err != nil {
		return nil, err
	}
	if _, err := uwpStreamRecord32(p.payload, "compressed size", name); err != nil {
		return nil, err
	}
	return p, nil
}

// uwpStreamUnsignedEnd checks every 32-bit record field and returns the
// unsigned archive length (the signature record's offset) using uint64 sums.
// No record length is narrowed before these checks pass.
func uwpStreamUnsignedEnd(prepared []*uwpStreamPrepared, contentTypesLen, blockmapLen int) (uint64, error) {
	var pos uint64
	checkOffset := func(name string) error {
		if pos > uint64(uwpZip32Max) {
			return fmt.Errorf("%w: %s: record offset %d does not fit Appx's 32-bit record field (max %d)", errUwpSize, name, pos, uwpZip32Max)
		}
		_, err := uwpStreamRecord32(int64(pos), "record offset", name)
		return err
	}
	for _, p := range prepared {
		if err := checkOffset(p.name); err != nil {
			return 0, err
		}
		if _, err := uwpStreamRecord32(p.size, "uncompressed size", p.name); err != nil {
			return 0, err
		}
		if _, err := uwpStreamRecord32(p.payload, "compressed size", p.name); err != nil {
			return 0, err
		}
		pos += uint64(p.lfhSize) + uint64(p.payload)
	}
	for _, g := range []struct {
		name string
		size int
	}{{"[Content_Types].xml", contentTypesLen}, {"AppxBlockMap.xml", blockmapLen}} {
		if err := checkOffset(g.name); err != nil {
			return 0, err
		}
		if _, err := uwpStreamRecord32(int64(g.size), "size", g.name); err != nil {
			return 0, err
		}
		pos += uint64(uwpStreamLocalSize(g.name)) + uint64(g.size)
	}
	if pos > uint64(uwpZip32Max) {
		return 0, fmt.Errorf("%w: package would be %d bytes before signing", errUwpSize, pos)
	}
	return pos, nil
}

func uwpRenderStreamBlockMap(list []*uwpStreamPrepared) []byte {
	var b bytes.Buffer
	b.WriteString("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\r\n")
	b.WriteString("<BlockMap xmlns=\"http://schemas.microsoft.com/appx/2010/blockmap\" HashMethod=\"http://www.w3.org/2001/04/xmlenc#sha256\">\r\n")
	for _, p := range list {
		fmt.Fprintf(&b, "  <File Name=\"%s\" Size=\"%d\" LfhSize=\"%d\"", xmlEscape(uwpBlockName(p.name)), p.size, p.lfhSize)
		if len(p.blocks) == 0 {
			b.WriteString("/>\r\n")
			continue
		}
		b.WriteString(">\r\n")
		for i, h := range p.blocks {
			enc := base64.StdEncoding.EncodeToString(h[:])
			if p.blockComp != nil {
				fmt.Fprintf(&b, "    <Block Hash=\"%s\" Size=\"%d\"/>\r\n", enc, p.blockComp[i])
			} else {
				fmt.Fprintf(&b, "    <Block Hash=\"%s\"/>\r\n", enc)
			}
		}
		b.WriteString("  </File>\r\n")
	}
	b.WriteString("</BlockMap>\r\n")
	return b.Bytes()
}

func uwpContentTypes(names []string) []byte {
	defaults := map[string]string{
		"xml": "application/vnd.ms-appx.manifest+xml", "png": "image/png", "jpg": "image/jpeg",
		"jpeg": "image/jpeg", "json": "application/json", "txt": "text/plain",
		"dll": "application/x-msdownload", "exe": "application/x-msdownload",
		"winmd": "application/octet-stream", "p7x": "application/vnd.ms-appx.signature",
	}
	for _, name := range names {
		ext := strings.TrimPrefix(strings.ToLower(filepath.Ext(uwpZipName(name))), ".")
		if ext != "" {
			if _, ok := defaults[ext]; !ok {
				defaults[ext] = "application/octet-stream"
			}
		}
	}
	keys := make([]string, 0, len(defaults))
	for k := range defaults {
		keys = append(keys, k)
	}
	sort.Strings(keys)
	var b bytes.Buffer
	b.WriteString("<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n")
	b.WriteString("<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">\r\n")
	for _, k := range keys {
		fmt.Fprintf(&b, "  <Default Extension=\"%s\" ContentType=\"%s\"/>\r\n", k, defaults[k])
	}
	b.WriteString("  <Override PartName=\"/AppxManifest.xml\" ContentType=\"application/vnd.ms-appx.manifest+xml\"/>\r\n")
	b.WriteString("  <Override PartName=\"/AppxBlockMap.xml\" ContentType=\"application/vnd.ms-appx.blockmap+xml\"/>\r\n")
	b.WriteString("  <Override PartName=\"/AppxSignature.p7x\" ContentType=\"application/vnd.ms-appx.signature\"/>\r\n")
	b.WriteString("</Types>\r\n")
	return b.Bytes()
}

func writeUwpPackage(out string, files []uwpStreamInput, k *uwpKey) (int64, error) {
	if k == nil || k.key == nil || k.parsed == nil {
		return 0, errors.New("no signing key")
	}
	seen := map[string]bool{}
	var normalized []uwpStreamInput
	var minSize int64
	for _, f := range files {
		n := strings.ReplaceAll(f.Name, "\\", "/")
		n = strings.TrimPrefix(n, "/")
		if n == "" || strings.Contains(n, "..") {
			return 0, fmt.Errorf("bad package path %q", f.Name)
		}
		low := strings.ToLower(n)
		if seen[low] {
			return 0, fmt.Errorf("duplicate package path %q", n)
		}
		seen[low] = true
		if low == "[content_types].xml" || low == "appxblockmap.xml" || low == "appxsignature.p7x" {
			continue
		}
		f.Name = n
		size := f.Size
		if f.Open == nil {
			size = int64(len(f.Data))
		}
		if size >= 0 {
			if _, err := uwpStreamRecord32(size, "uncompressed size", n); err != nil {
				return 0, err
			}
			if !f.Compress || size > 64<<20 {
				minSize += size
			}
		}
		minSize += int64(uwpStreamLocalSize(n))
		if minSize >= 1<<32 {
			return 0, fmt.Errorf("%w: stored files and headers alone need %d bytes", errUwpSize, minSize)
		}
		normalized = append(normalized, f)
	}
	sort.Slice(normalized, func(i, j int) bool {
		a, b := strings.ToLower(uwpBlockName(normalized[i].Name)), strings.ToLower(uwpBlockName(normalized[j].Name))
		if a == b {
			return uwpBlockName(normalized[i].Name) < uwpBlockName(normalized[j].Name)
		}
		return a < b
	})
	var manifest []byte
	prepared := make([]*uwpStreamPrepared, 0, len(normalized))
	for _, in := range normalized {
		if in.Name == "AppxManifest.xml" {
			if in.Open == nil {
				manifest = in.Data
			} else {
				r, err := in.Open()
				if err != nil {
					return 0, err
				}
				manifest, err = io.ReadAll(r)
				r.Close()
				if err != nil {
					return 0, err
				}
			}
		}
		p, err := uwpPrepareOne(in, in.Name)
		if err != nil {
			return 0, err
		}
		prepared = append(prepared, p)
	}
	if manifest == nil {
		return 0, errors.New("no AppxManifest.xml")
	}
	m, err := parseAppxManifest(manifest)
	if err != nil {
		return 0, err
	}
	if strings.TrimSpace(m.Identity.Publisher) != k.parsed.Subject.String() {
		return 0, fmt.Errorf("manifest Publisher %q does not equal the signing certificate subject %q", m.Identity.Publisher, k.parsed.Subject.String())
	}
	blockmap := uwpRenderStreamBlockMap(prepared)
	names := make([]string, len(prepared))
	for i, p := range prepared {
		names[i] = p.name
	}
	contentTypes := uwpContentTypes(names)
	// Wide sum, checked before any record field is narrowed to 32 bits.  The
	// unsigned archive end is where the signature record starts, so it must be
	// a valid 32-bit local-record offset (and never the ZIP64 sentinel).
	archiveEnd, err := uwpStreamUnsignedEnd(prepared, len(contentTypes), len(blockmap))
	if err != nil {
		return 0, err
	}
	if err := os.MkdirAll(filepath.Dir(out), 0o755); err != nil {
		return 0, err
	}
	f, err := os.CreateTemp(filepath.Dir(out), filepath.Base(out)+".*.part")
	if err != nil {
		return 0, err
	}
	tmp := f.Name()
	ok := false
	defer func() {
		if !ok {
			f.Close()
			os.Remove(tmp)
		}
	}()
	bw := bufio.NewWriterSize(f, 1<<20)
	axpc := sha256.New()
	var pos int64
	writeBoth := func(b []byte) error {
		if _, err := bw.Write(b); err != nil {
			return err
		}
		axpc.Write(b)
		pos += int64(len(b))
		return nil
	}
	var entries []uwpStreamEntry
	for _, p := range prepared {
		off32, err := uwpStreamRecord32(pos, "record offset", p.name)
		if err != nil {
			return 0, err
		}
		p.offset = pos
		payload32, err := uwpStreamRecord32(p.payload, "compressed size", p.name)
		if err != nil {
			return 0, err
		}
		size32, err := uwpStreamRecord32(p.size, "uncompressed size", p.name)
		if err != nil {
			return 0, err
		}
		hdr := uwpStreamLocalHeader(p.zipName, p.method, p.crc, payload32, size32)
		if len(hdr) != p.lfhSize {
			return 0, errors.New("internal local header size mismatch")
		}
		if err := writeBoth(hdr); err != nil {
			return 0, err
		}
		switch {
		case p.method == 8:
			if int64(len(p.compData)) != p.payload {
				return 0, errors.New("internal compressed size mismatch")
			}
			if err := writeBoth(p.compData); err != nil {
				return 0, err
			}
			p.compData = nil
		case p.in.Open == nil:
			if int64(len(p.in.Data)) != p.size {
				return 0, errors.New("internal stored data size mismatch")
			}
			if err := writeBoth(p.in.Data); err != nil {
				return 0, err
			}
		default:
			r, err := p.in.Open()
			if err != nil {
				return 0, err
			}
			crc := crc32.NewIEEE()
			mw := io.MultiWriter(bw, axpc, crc)
			buf := make([]byte, 1<<20)
			n, err := io.CopyBuffer(mw, r, buf)
			r.Close()
			if err != nil {
				return 0, err
			}
			if n != int64(p.size) || crc.Sum32() != p.crc {
				return 0, fmt.Errorf("%s changed while being packed", p.name)
			}
			pos += n
		}
		entries = append(entries, uwpStreamEntry{name: p.zipName, method: p.method, crc: p.crc,
			compressed: payload32, uncompressed: size32, offset: off32})
	}
	addGenerated := func(name string, data []byte) error {
		off, err := uwpStreamRecord32(pos, "record offset", name)
		if err != nil {
			return err
		}
		crc := crc32.ChecksumIEEE(data)
		sz, err := uwpStreamRecord32(int64(len(data)), "size", name)
		if err != nil {
			return err
		}
		hdr := uwpStreamLocalHeader(name, 0, crc, sz, sz)
		if err := writeBoth(hdr); err != nil {
			return err
		}
		if err := writeBoth(data); err != nil {
			return err
		}
		entries = append(entries, uwpStreamEntry{name: name, method: 0, crc: crc, compressed: sz, uncompressed: sz, offset: off})
		return nil
	}
	if err := addGenerated("[Content_Types].xml", contentTypes); err != nil {
		return 0, err
	}
	if err := addGenerated("AppxBlockMap.xml", blockmap); err != nil {
		return 0, err
	}
	if uint64(pos) != archiveEnd {
		return 0, fmt.Errorf("internal error: unsigned archive is %d bytes, planned %d", pos, archiveEnd)
	}
	cdStart := uint64(pos)
	unsignedCD := uwpStreamCentralDir(entries, cdStart)
	axcd := sha256.Sum256(unsignedCD)
	axct := sha256.Sum256(contentTypes)
	axbm := sha256.Sum256(blockmap)
	var blob bytes.Buffer
	blob.WriteString("APPX")
	for _, pair := range []struct {
		n string
		h [32]byte
	}{{"AXPC", sha256.Sum256(nil)}, {"AXCD", axcd}, {"AXCT", axct}, {"AXBM", axbm}} {
		if pair.n == "AXPC" {
			var h [32]byte
			copy(h[:], axpc.Sum(nil))
			pair.h = h
		}
		blob.WriteString(pair.n)
		blob.Write(pair.h[:])
	}
	p7x, err := uwpBuildP7X(blob.Bytes(), k)
	if err != nil {
		return 0, err
	}
	sigOff := pos
	sigOff32, err := uwpStreamRecord32(sigOff, "record offset", "AppxSignature.p7x")
	if err != nil {
		return 0, err
	}
	sigSize32, err := uwpStreamRecord32(int64(len(p7x)), "size", "AppxSignature.p7x")
	if err != nil {
		return 0, err
	}
	sigHdr := uwpStreamLocalHeader("AppxSignature.p7x", 0, crc32.ChecksumIEEE(p7x), sigSize32, sigSize32)
	finalCDStart := uint64(sigOff) + uint64(len(sigHdr)) + uint64(len(p7x))
	if _, err := bw.Write(sigHdr); err != nil {
		return 0, err
	}
	if _, err := bw.Write(p7x); err != nil {
		return 0, err
	}
	pos = int64(finalCDStart)
	entries = append(entries, uwpStreamEntry{name: "AppxSignature.p7x", method: 0, crc: crc32.ChecksumIEEE(p7x),
		compressed: sigSize32, uncompressed: sigSize32, offset: sigOff32})
	finalCD := uwpStreamCentralDir(entries, finalCDStart)
	if pos+int64(len(finalCD)) >= 1<<32 {
		return 0, fmt.Errorf("%w: signed package would be %d bytes", errUwpSize, pos+int64(len(finalCD)))
	}
	if _, err := bw.Write(finalCD); err != nil {
		return 0, err
	}
	pos += int64(len(finalCD))
	if err := bw.Flush(); err != nil {
		return 0, err
	}
	if err := f.Sync(); err != nil {
		return 0, err
	}
	if err := f.Close(); err != nil {
		return 0, err
	}
	if err := os.Rename(tmp, out); err != nil {
		return 0, err
	}
	ok = true
	return pos, nil
}

// ---- streaming checker -------------------------------------------------------

type uwpStreamCheck struct {
	Size            int64
	PayloadBytes    int64
	Files           int
	CompressedFiles int
	Zip64End        bool
	SignatureIsLast bool
	AppContainerBit bool
	Manifest        *appxManifest
	Names           []string // every local record, in package order
	ContentTypes    []byte   // [Content_Types].xml
	BlockMap        []byte   // AppxBlockMap.xml
}

type uwpLocalSeen struct {
	name    string
	offset  int64
	dataOff int64
	method  uint16
	crc     uint32
	csize   uint32
	usize   uint32
	blocks  [][32]byte
	head    []byte
	full    []byte // whole record for the small metadata parts the checker reads
}

func uwpMetaFull(name string) bool {
	return name == "[Content_Types].xml" || name == "AppxBlockMap.xml" ||
		name == "AppxSignature.p7x" || name == "AppxManifest.xml"
}

func uwpHashReaderHashes(r io.Reader, wantFull bool, prefixLimit int) (blocks [][32]byte, crc uint32, size int64, full []byte, prefix []byte, err error) {
	h := crc32.NewIEEE()
	var all bytes.Buffer
	var pre bytes.Buffer
	buf := make([]byte, 65536)
	for {
		n, rerr := io.ReadFull(r, buf)
		if n > 0 {
			chunk := buf[:n]
			blocks = append(blocks, sha256.Sum256(chunk))
			h.Write(chunk)
			size += int64(n)
			if wantFull {
				all.Write(chunk)
			}
			if prefixLimit > 0 && pre.Len() < prefixLimit {
				take := prefixLimit - pre.Len()
				if take > len(chunk) {
					take = len(chunk)
				}
				pre.Write(chunk[:take])
			}
		}
		if rerr == io.EOF || rerr == io.ErrUnexpectedEOF {
			break
		}
		if rerr != nil {
			return nil, 0, 0, nil, nil, rerr
		}
	}
	if wantFull {
		full = all.Bytes()
	}
	if prefixLimit > 0 {
		prefix = pre.Bytes()
	}
	return blocks, h.Sum32(), size, full, prefix, nil
}

func checkUwpPackage(path string) (*uwpStreamCheck, error) {
	f, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	st, err := f.Stat()
	if err != nil {
		return nil, err
	}
	res := &uwpStreamCheck{Size: st.Size()}
	var seen []uwpLocalSeen
	var last string
	var off int64
	for off+4 <= st.Size() {
		var sig [4]byte
		if _, err := f.ReadAt(sig[:], off); err != nil {
			return nil, err
		}
		if binary.LittleEndian.Uint32(sig[:]) != 0x04034b50 {
			break
		}
		hdr := make([]byte, 30)
		if _, err := f.ReadAt(hdr, off); err != nil {
			return nil, err
		}
		le := binary.LittleEndian
		flags := le.Uint16(hdr[6:])
		method := le.Uint16(hdr[8:])
		crc := le.Uint32(hdr[14:])
		csize := le.Uint32(hdr[18:])
		usize := le.Uint32(hdr[22:])
		nlen := int(le.Uint16(hdr[26:]))
		elen := int(le.Uint16(hdr[28:]))
		if flags&8 != 0 || elen != 0 || (method != 0 && method != 8) {
			return nil, fmt.Errorf("local record at %d is not stored/deflated without data descriptor", off)
		}
		nameB := make([]byte, nlen)
		if _, err := f.ReadAt(nameB, off+30); err != nil {
			return nil, err
		}
		name := string(nameB)
		if name == "" || strings.Contains(name, "..") {
			return nil, fmt.Errorf("bad package path %q", name)
		}
		dataOff := off + 30 + int64(nlen)
		nextOff := dataOff + int64(csize)
		if nextOff > st.Size() {
			return nil, fmt.Errorf("%s: record cut short", name)
		}
		sec := io.NewSectionReader(f, dataOff, int64(csize))
		wantFull := uwpMetaFull(name)
		var blocks [][32]byte
		var gotCRC uint32
		var gotSize int64
		var full, prefix []byte
		if method == 0 {
			if usize != csize {
				return nil, fmt.Errorf("%s: stored sizes differ", name)
			}
			blocks, gotCRC, gotSize, full, prefix, err = uwpHashReaderHashes(sec, wantFull, 4096)
		} else {
			fr := flate.NewReader(sec)
			blocks, gotCRC, gotSize, full, prefix, err = uwpHashReaderHashes(fr, wantFull, 4096)
			fr.Close()
		}
		if err != nil {
			return nil, fmt.Errorf("%s: %v", name, err)
		}
		if gotSize != int64(usize) || gotCRC != crc {
			return nil, fmt.Errorf("%s: size or CRC differs (got %d/%08x want %d/%08x)", name, gotSize, gotCRC, usize, crc)
		}
		if wantFull && full == nil {
			return nil, fmt.Errorf("%s: missing content", name)
		}
		seen = append(seen, uwpLocalSeen{name: name, offset: off, dataOff: dataOff, method: method, crc: crc,
			csize: csize, usize: usize, blocks: blocks, head: prefix, full: full})
		last = name
		off = nextOff
	}
	if len(seen) == 0 {
		return nil, errors.New("no local entries")
	}
	if last != "AppxSignature.p7x" {
		return nil, errors.New("signature is not the last local record")
	}
	res.SignatureIsLast = true
	res.Zip64End = true
	le := binary.LittleEndian
	eocd := st.Size() - 22
	if eocd < 0 {
		return nil, errors.New("no classic EOCD")
	}
	tail := make([]byte, 22)
	if _, err := f.ReadAt(tail, eocd); err != nil {
		return nil, err
	}
	if le.Uint32(tail) != 0x06054b50 || le.Uint16(tail[8:]) != 0xffff || le.Uint16(tail[10:]) != 0xffff ||
		le.Uint32(tail[12:]) != 0xffffffff || le.Uint32(tail[16:]) != 0xffffffff {
		return nil, errors.New("classic EOCD is not the ZIP64 sentinel form")
	}
	loc := eocd - 20
	locB := make([]byte, 20)
	if _, err := f.ReadAt(locB, loc); err != nil {
		return nil, err
	}
	if le.Uint32(locB) != 0x07064b50 {
		return nil, errors.New("no ZIP64 locator")
	}
	z64 := int64(le.Uint64(locB[8:]))
	zB := make([]byte, 56)
	if z64 < 0 || z64+56 > st.Size() {
		return nil, errors.New("bad ZIP64 EOCD offset")
	}
	if _, err := f.ReadAt(zB, z64); err != nil {
		return nil, err
	}
	if le.Uint32(zB) != 0x06064b50 {
		return nil, errors.New("no ZIP64 EOCD")
	}
	cdSize := int64(le.Uint64(zB[40:]))
	cdOff := int64(le.Uint64(zB[48:]))
	count := int(le.Uint64(zB[32:]))
	if cdOff != off || cdOff+cdSize != z64 || count != len(seen) {
		return nil, errors.New("central directory offsets or entry count disagree")
	}
	// central directory entries must describe the same local records, without extra fields
	cdB := make([]byte, cdSize)
	if _, err := f.ReadAt(cdB, cdOff); err != nil {
		return nil, err
	}
	pos := 0
	sigCDStart := -1
	for i, e := range seen {
		if pos+46 > len(cdB) || le.Uint32(cdB[pos:]) != 0x02014b50 {
			return nil, errors.New("bad central directory entry")
		}
		if le.Uint16(cdB[pos+4:]) != 45 || le.Uint16(cdB[pos+6:]) != 20 {
			return nil, errors.New("central directory entry is not made-by 4.5 / version 2.0")
		}
		method := le.Uint16(cdB[pos+10:])
		crc := le.Uint32(cdB[pos+16:])
		csize := le.Uint32(cdB[pos+20:])
		usize := le.Uint32(cdB[pos+24:])
		nlen := int(le.Uint16(cdB[pos+28:]))
		elen := int(le.Uint16(cdB[pos+30:]))
		clen := int(le.Uint16(cdB[pos+32:]))
		offset := le.Uint32(cdB[pos+42:])
		if elen != 0 || clen != 0 || pos+46+nlen > len(cdB) {
			return nil, errors.New("central directory entry has extra/comment fields")
		}
		name := string(cdB[pos+46 : pos+46+nlen])
		if name != e.name || method != e.method || crc != e.crc || csize != e.csize || usize != e.usize || int64(offset) != e.offset {
			return nil, fmt.Errorf("central directory entry %d (%s) disagrees with local record", i, name)
		}
		if name == "AppxSignature.p7x" {
			if i != len(seen)-1 {
				return nil, errors.New("signature central directory entry is not last")
			}
			sigCDStart = pos
		}
		pos += 46 + nlen
	}
	if pos != len(cdB) {
		return nil, errors.New("central directory has trailing bytes")
	}
	var ctData, bmData, p7xData, manifestData []byte
	var sigOff int64 = -1
	var payload []uwpLocalSeen
	var payloadBytes int64
	for i := range seen {
		e := &seen[i]
		switch e.name {
		case "[Content_Types].xml":
			ctData = e.full
		case "AppxBlockMap.xml":
			bmData = e.full
		case "AppxSignature.p7x":
			p7xData = e.full
			sigOff = e.offset
		default:
			payload = append(payload, *e)
			payloadBytes += int64(e.usize)
			if e.name == "AppxManifest.xml" {
				manifestData = e.full
			}
		}
	}
	res.PayloadBytes = payloadBytes
	for _, e := range seen {
		res.Names = append(res.Names, e.name)
		if e.method == 8 {
			res.CompressedFiles++
		}
	}
	if ctData == nil || bmData == nil || p7xData == nil || manifestData == nil {
		return nil, errors.New("missing manifest, content types, block map or signature")
	}
	res.ContentTypes = ctData
	res.BlockMap = bmData
	if sigOff < 0 || sigCDStart < 0 {
		return nil, errors.New("no signature record")
	}
	m, err := parseAppxManifest(manifestData)
	if err != nil {
		return nil, err
	}
	res.Manifest = m
	exeName := m.Applications.Application[0].Executable
	var exeSeen *uwpLocalSeen
	for i := range seen {
		if seen[i].name == exeName {
			exeSeen = &seen[i]
			break
		}
	}
	if exeSeen == nil || len(exeSeen.head) < 0x40 || exeSeen.head[0] != 'M' || exeSeen.head[1] != 'Z' {
		return nil, errors.New("executable missing or not a PE")
	}
	pe := int(le.Uint32(exeSeen.head[0x3c:]))
	if pe < 0 || pe+24+70 > len(exeSeen.head) || string(exeSeen.head[pe:pe+4]) != "PE\x00\x00" {
		return nil, errors.New("executable PE header is not in the first bytes")
	}
	ch := le.Uint16(exeSeen.head[pe+24+70:])
	res.AppContainerBit = ch&0x1000 != 0
	if !res.AppContainerBit {
		return nil, errors.New("executable lacks the AppContainer characteristic")
	}
	if len(p7xData) < 4 || string(p7xData[:4]) != "PKCX" {
		return nil, errors.New("signature has no PKCX header")
	}
	blob := uwpFindAPPX(p7xData)
	if blob == nil {
		return nil, errors.New("no APPX digest blob in signature")
	}
	dig := map[string][]byte{}
	for i := 4; i+36 <= len(blob); i += 36 {
		n := string(blob[i : i+4])
		if n != "AXPC" && n != "AXCD" && n != "AXCT" && n != "AXBM" && n != "AXCI" {
			break
		}
		dig[n] = append([]byte(nil), blob[i+4:i+36]...)
	}
	for _, need := range []string{"AXPC", "AXCD", "AXCT", "AXBM"} {
		if dig[need] == nil {
			return nil, fmt.Errorf("signature lacks %s", need)
		}
	}
	h := sha256.New()
	if _, err := io.Copy(h, io.NewSectionReader(f, 0, sigOff)); err != nil {
		return nil, err
	}
	if !bytes.Equal(dig["AXPC"], h.Sum(nil)) {
		return nil, errors.New("AXPC does not match the archive before the signature")
	}
	ctH, bmH := sha256.Sum256(ctData), sha256.Sum256(bmData)
	if !bytes.Equal(dig["AXCT"], ctH[:]) || !bytes.Equal(dig["AXBM"], bmH[:]) {
		return nil, errors.New("AXCT/AXBM does not match the generated XML files")
	}
	// AXCD is the central directory + ZIP64/EOCD trailer as it was before the
	// signature local record was appended: the signature's local record starts
	// where the unsigned archive's central directory started, and the final
	// directory is that old directory plus one entry for AppxSignature.p7x.
	oldCD := append([]byte(nil), cdB[:sigCDStart]...)
	oldArchiveTail := append(oldCD, uwpStreamZip64Trailer(uint64(len(seen)-1), uint64(sigOff), uint64(len(oldCD)))...)
	oldCDH := sha256.Sum256(oldArchiveTail)
	if !bytes.Equal(dig["AXCD"], oldCDH[:]) {
		return nil, errors.New("AXCD does not match the reconstructed unsigned central directory")
	}
	if err := uwpVerifyPKCS7(p7xData[4:], m.Identity.Publisher); err != nil {
		return nil, err
	}
	// block map against the payload records
	type bmBlock struct {
		Hash string `xml:"Hash,attr"`
		Size *int   `xml:"Size,attr"`
	}
	type bmFile struct {
		Name    string    `xml:"Name,attr"`
		Size    int64     `xml:"Size,attr"`
		LfhSize int       `xml:"LfhSize,attr"`
		Blocks  []bmBlock `xml:"Block"`
	}
	type bmDoc struct {
		XMLName    xml.Name `xml:"BlockMap"`
		HashMethod string   `xml:"HashMethod,attr"`
		Files      []bmFile `xml:"File"`
	}
	var bm bmDoc
	if err := xml.Unmarshal(bmData, &bm); err != nil {
		return nil, fmt.Errorf("AppxBlockMap.xml: %v", err)
	}
	if bm.HashMethod != "http://www.w3.org/2001/04/xmlenc#sha256" {
		return nil, errors.New("block map hash method is not SHA-256")
	}
	res.Files = len(bm.Files)
	byName := map[string]*uwpLocalSeen{}
	for i := range payload {
		byName[payload[i].name] = &payload[i]
	}
	for _, bf := range bm.Files {
		n := strings.ReplaceAll(bf.Name, "\\", "/")
		e := byName[n]
		if e == nil {
			return nil, fmt.Errorf("block map names %s not in package", n)
		}
		if int64(e.usize) != bf.Size || uwpStreamLocalSize(n) != bf.LfhSize {
			return nil, fmt.Errorf("%s: block map size/LfhSize differs", n)
		}
		if len(bf.Blocks) != len(e.blocks) {
			return nil, fmt.Errorf("%s: block count differs", n)
		}
		for i, bl := range bf.Blocks {
			want, err := base64.StdEncoding.DecodeString(bl.Hash)
			if err != nil || !bytes.Equal(want, e.blocks[i][:]) {
				return nil, fmt.Errorf("%s: block %d hash differs", n, i)
			}
		}
		if e.method == 0 {
			for i, bl := range bf.Blocks {
				if bl.Size != nil {
					return nil, fmt.Errorf("%s: stored block %d has a compressed Size", n, i)
				}
			}
		} else {
			// Deflated entries are checked against their exact per-block
			// boundaries: each slice must end in the full-flush empty stored
			// block, inflate independently to its 64 KiB plain block, and the
			// final 2-byte empty block is outside the block sizes (as OpenAppx
			// and Microsoft packages have it).
			comp, err := io.ReadAll(io.NewSectionReader(f, e.dataOff, int64(e.csize)))
			if err != nil {
				return nil, err
			}
			if len(comp) != int(e.csize) || len(comp) < 2 {
				return nil, fmt.Errorf("%s: compressed payload is cut short", n)
			}
			if comp[len(comp)-2] != 0x03 || comp[len(comp)-1] != 0x00 {
				return nil, fmt.Errorf("%s: deflate stream does not end in the 2-byte final block", n)
			}
			body := comp[:len(comp)-2]
			fullFlush := []byte{0x00, 0x00, 0xff, 0xff}
			pos := 0
			for i, bl := range bf.Blocks {
				if bl.Size == nil || *bl.Size <= 0 {
					return nil, fmt.Errorf("%s: compressed block %d has no Size", n, i)
				}
				sz := *bl.Size
				if pos+sz > len(body) {
					return nil, fmt.Errorf("%s: block %d compressed size runs past the entry", n, i)
				}
				part := body[pos : pos+sz]
				if len(part) < len(fullFlush) || !bytes.Equal(part[len(part)-len(fullFlush):], fullFlush) {
					return nil, fmt.Errorf("%s: block %d does not end at a full-flush boundary", n, i)
				}
				chunkLen := 65536
				if remain := int(e.usize) - i*65536; remain < chunkLen {
					chunkLen = remain
				}
				if chunkLen <= 0 || chunkLen > 65536 {
					return nil, fmt.Errorf("%s: block %d plain length is invalid", n, i)
				}
				fr := flate.NewReader(bytes.NewReader(append(append([]byte(nil), part...), 0x03, 0x00)))
				plain, derr := io.ReadAll(fr)
				fr.Close()
				if derr != nil {
					return nil, fmt.Errorf("%s: block %d does not inflate independently: %v", n, i, derr)
				}
				if len(plain) != chunkLen {
					return nil, fmt.Errorf("%s: block %d inflates to %d bytes, want %d", n, i, len(plain), chunkLen)
				}
				want, _ := base64.StdEncoding.DecodeString(bf.Blocks[i].Hash)
				got := sha256.Sum256(plain)
				if !bytes.Equal(want, got[:]) {
					return nil, fmt.Errorf("%s: block %d boundary hash differs", n, i)
				}
				pos += sz
			}
			if pos != len(body) {
				return nil, fmt.Errorf("%s: block sizes cover %d of %d compressed bytes", n, pos, len(body))
			}
		}
		delete(byName, n)
	}
	if len(byName) != 0 {
		for n := range byName {
			return nil, fmt.Errorf("%s is not in the block map", n)
		}
	}
	return res, nil
}
