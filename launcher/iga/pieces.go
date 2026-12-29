package iga

// Level files of an install: "<Level>.bld.pieces" lists the pieces of the (uncompressed) .bld, the pieces themselves are in a pool file in the
// same folder, each stored once however many levels have it. The format is described in source/runtime/native_pool.h, which reads it for the game.
// The cuts follow the contents (a rolling sum of the last bytes), so equal data is found wherever it starts.

import (
	"bufio"
	"bytes"
	"compress/flate"
	"crypto/sha256"
	"encoding/binary"
	"errors"
	"fmt"
	"hash/crc32"
	"io"
	"os"
	"path/filepath"
	"regexp"
	"runtime"
	"slices"
	"sort"
	"strconv"
	"strings"
	"sync"
)

const (
	PiecesExt   = ".pieces"
	piecesMagic = "MAD2PCS1"
	arcMagic    = "MAD2PCS2" // with a data file (arc.go)
	poolMagic   = "MAD2POOL\x00\x00\x00\x00\x00\x00\x00\x00"
	piecesHead  = 56
	arcHead     = 128
	inData      = 1 << 31 // in pieceRow.off: at the other 31 bits of the data file, as it is
	recHead     = 24
	pieceMin    = 4 << 10
	pieceMax    = 64 << 10
	pieceMask   = (1<<14 - 1) << 50 // 16 KiB on average
	batchLen    = 256
)

var gear = func() (g [256]uint64) {
	x := uint64(88172645463325252)
	for i := range g {
		x ^= x << 13
		x ^= x >> 7
		x ^= x << 17
		g[i] = x
	}
	return
}()

func cutPiece(b []byte) int {
	n, h := min(len(b), pieceMax), uint64(0)
	for i := min(n, pieceMin-64); i < n; i++ {
		if h = h<<1 + gear[b[i]]; i >= pieceMin && h&pieceMask == 0 {
			return i + 1
		}
	}
	return n
}

type pieceHash [16]byte

func hashPiece(b []byte) pieceHash { s := sha256.Sum256(b); return pieceHash(s[:16]) }

type record struct{ off, packed, size uint32 }

type pieceRow struct {
	off          uint32 // of the record in the pool, 0 = zeros, inData
	size, packed uint32
}

// ---- reading ----

type pieceList struct {
	crc, size, need uint32
	pool            string
	data            string // name of the data file, "" for a level
	dataSize        uint32
	rows            []pieceRow
}

func readPieceHead(r io.Reader) (*pieceList, int, error) {
	h := make([]byte, piecesHead)
	_, err := io.ReadFull(r, h)
	arc := string(h[:8]) == arcMagic
	if err != nil || !arc && string(h[:8]) != piecesMagic {
		return nil, 0, errors.New("not a list of pieces")
	}
	u := func(i int) uint32 { return binary.LittleEndian.Uint32(h[i:]) }
	l := &pieceList{crc: u(8), size: u(12), need: u(20), pool: string(bytes.TrimRight(h[24:56], "\x00"))}
	if l.pool == "" || l.pool != filepath.Base(l.pool) || strings.ContainsAny(l.pool, `/\:`) {
		return nil, 0, errors.New("bad pool name")
	}
	if arc {
		x := make([]byte, arcHead-piecesHead)
		if _, err := io.ReadFull(r, x); err != nil {
			return nil, 0, errors.New("cut off")
		}
		l.data, l.dataSize = string(bytes.TrimRight(x[:64], "\x00")), binary.LittleEndian.Uint32(x[64:])
		if l.data == "" || l.data != filepath.Base(l.data) || strings.ContainsAny(l.data, `/\:`) {
			return nil, 0, errors.New("bad name of the data file")
		}
	}
	return l, int(u(16)), nil
}

func readPieces(file string) (*pieceList, error) {
	b, err := os.ReadFile(file)
	if err != nil {
		return nil, err
	}
	l, n, err := readPieceHead(bytes.NewReader(b))
	if err != nil {
		return nil, fmt.Errorf("%s: %w", filepath.Base(file), err)
	}
	head := piecesHead
	if l.data != "" {
		head = arcHead
	}
	if b = b[head:]; len(b) != n*8 {
		return nil, fmt.Errorf("%s is cut off", filepath.Base(file))
	}
	l.rows = make([]pieceRow, n)
	sum := uint64(0)
	for i := range l.rows {
		l.rows[i] = pieceRow{binary.LittleEndian.Uint32(b[i*8:]), uint32(binary.LittleEndian.Uint16(b[i*8+4:])) + 1, uint32(binary.LittleEndian.Uint16(b[i*8+6:])) + 1}
		sum += uint64(l.rows[i].size)
		if o := l.rows[i].off; o&inData != 0 && (l.data == "" || l.rows[i].size != l.rows[i].packed || o&^inData+l.rows[i].size > l.dataSize) {
			return nil, fmt.Errorf("%s: wrong piece", filepath.Base(file))
		}
	}
	if sum != uint64(l.size) {
		return nil, fmt.Errorf("%s: wrong size", filepath.Base(file))
	}
	return l, nil
}

func (l *pieceList) write(file string) error {
	b := make([]byte, piecesHead, piecesHead+8*len(l.rows))
	copy(b, piecesMagic)
	for i, v := range []uint32{l.crc, l.size, uint32(len(l.rows)), l.need} {
		binary.LittleEndian.PutUint32(b[8+4*i:], v)
	}
	if copy(b[24:55], l.pool) != len(l.pool) {
		return fmt.Errorf("%s: name too long", l.pool)
	}
	if l.data != "" {
		copy(b, arcMagic)
		x := make([]byte, arcHead-piecesHead)
		if copy(x[:63], l.data) != len(l.data) {
			return fmt.Errorf("%s: name too long", l.data)
		}
		binary.LittleEndian.PutUint32(x[64:], l.dataSize)
		b = append(b, x...)
	}
	for _, r := range l.rows {
		b = binary.LittleEndian.AppendUint32(b, r.off)
		b = binary.LittleEndian.AppendUint16(b, uint16(r.size-1))
		b = binary.LittleEndian.AppendUint16(b, uint16(r.packed-1))
	}
	return os.WriteFile(file, b, 0o644)
}

// CheckPieces tells whether the pool of a list of pieces is there and long enough (what is in it, OpenPool checks).
func CheckPieces(file string) error {
	f, err := os.Open(file)
	if err != nil {
		return err
	}
	defer f.Close()
	l, _, err := readPieceHead(f)
	if err != nil {
		return fmt.Errorf("%s: %w", filepath.Base(file), err)
	}
	if st, err := os.Stat(filepath.Join(filepath.Dir(file), l.pool)); err != nil || st.Size() < int64(l.need) {
		return fmt.Errorf("%s: %s is missing or too short", filepath.Base(file), l.pool)
	}
	if !l.hasData(filepath.Dir(file)) {
		return fmt.Errorf("%s: %s is missing or too short", filepath.Base(file), l.data)
	}
	return nil
}

func (l *pieceList) hasData(dir string) bool {
	if l.data == "" {
		return true
	}
	st, err := os.Stat(filepath.Join(dir, l.data))
	return err == nil && st.Size() >= int64(l.dataSize)
}

// Stat is os.Stat for an archive that may be there as a list of pieces.
func Stat(file string) (os.FileInfo, error) {
	st, err := os.Stat(file)
	if err != nil {
		if s, e := os.Stat(file + PiecesExt); e == nil {
			return s, nil
		}
	}
	return st, err
}

func unpack(rec []byte, r record) ([]byte, error) {
	d := rec[recHead:]
	if binary.LittleEndian.Uint32(rec[16:]) != r.packed || binary.LittleEndian.Uint32(rec[20:]) != r.size {
		return nil, errors.New("another piece")
	}
	if r.packed == r.size {
		return d, nil
	}
	out := make([]byte, r.size)
	z := flate.NewReader(bytes.NewReader(d))
	if _, err := io.ReadFull(z, out); err != nil {
		return nil, err
	}
	if n, _ := z.Read(make([]byte, 1)); n != 0 {
		return nil, errors.New("too long")
	}
	return out, nil
}

// pieceReader is the .bld a list of pieces stands for.
type pieceReader struct {
	*pieceList
	pool *os.File
	file *os.File // the data file of an .arc
	at   []uint32
	mu   sync.Mutex
	cur  int
	data []byte
}

func openPieces(file string) (*pieceReader, error) {
	l, err := readPieces(file)
	if err != nil {
		return nil, err
	}
	r := &pieceReader{pieceList: l, cur: -1, at: make([]uint32, len(l.rows)+1)}
	for i, w := range l.rows {
		r.at[i+1] = r.at[i] + w.size
	}
	if r.pool, err = os.Open(filepath.Join(filepath.Dir(file), l.pool)); err == nil && l.data != "" {
		if r.file, err = os.Open(filepath.Join(filepath.Dir(file), l.data)); err != nil {
			r.pool.Close()
		}
	}
	return r, err
}

func (r *pieceReader) Close() error {
	if r.file != nil {
		r.file.Close()
	}
	return r.pool.Close()
}

func (r *pieceReader) ReadAt(p []byte, off int64) (n int, err error) {
	r.mu.Lock()
	defer r.mu.Unlock()
	for n < len(p) {
		if off >= int64(r.size) {
			return n, io.EOF
		}
		i := sort.Search(len(r.rows), func(k int) bool { return int64(r.at[k+1]) > off })
		if w := r.rows[i]; w.off&inData != 0 {
			o := off - int64(r.at[i])
			k, err := r.file.ReadAt(p[n:min(len(p), n+int(int64(w.size)-o))], int64(w.off&^inData)+o)
			if n, off = n+k, off+int64(k); err != nil && k == 0 {
				return n, fmt.Errorf("%s: %w", r.dataName(), err)
			}
			continue
		}
		if i != r.cur {
			w := r.rows[i]
			if r.cur = -1; w.off == 0 {
				r.data = make([]byte, w.size)
			} else {
				b := make([]byte, recHead+w.packed)
				if _, err := r.pool.ReadAt(b, int64(w.off)); err != nil {
					return n, fmt.Errorf("%s: %w", r.pieceList.pool, err)
				}
				if r.data, err = unpack(b, record{w.off, w.packed, w.size}); err != nil {
					return n, fmt.Errorf("%s: piece at %d: %w", r.pieceList.pool, w.off, err)
				}
			}
			r.cur = i
		}
		k := copy(p[n:], r.data[off-int64(r.at[i]):])
		n, off = n+k, off+int64(k)
	}
	return n, nil
}

func (r *pieceReader) dataName() string { return r.pieceList.data }

type archiveFile interface {
	io.ReadSeeker
	io.ReaderAt
	io.Closer
	Size() int64
}

type plainFile struct{ *os.File }

func (f plainFile) Size() int64 {
	if st, err := f.Stat(); err == nil {
		return st.Size()
	}
	return 0
}

type piecesFile struct {
	*io.SectionReader
	r *pieceReader
}

func (f piecesFile) Close() error { return f.r.Close() }

// openArchive opens an archive's file, or the list of pieces that stands for it.
func openArchive(file string) (f archiveFile, pieces bool, err error) {
	o, err := os.Open(file)
	if err == nil {
		return plainFile{o}, false, nil
	}
	if os.IsNotExist(err) {
		if _, e := os.Stat(file + PiecesExt); e == nil {
			r, err := openPieces(file + PiecesExt)
			if err != nil {
				return nil, true, err
			}
			return piecesFile{io.NewSectionReader(r, 0, int64(r.size)), r}, true, nil
		}
	}
	return nil, false, err
}

// ---- the pool ----

type Pool struct {
	dir, kind string
	name      string
	f         *os.File
	mu        sync.Mutex
	size      int64
	index     map[pieceHash]record
	err       error
}

// Levels and streamed files have pools of their own: they share nothing, and a pool cannot be over 2 GB.
const (
	Levels  = "levels"  // X.bld.pieces -> levels-N.pool
	Streams = "streams" // X.arc.pieces -> streams-N.pool
)

var poolName = regexp.MustCompile(`^(levels|streams)-([0-9]+)\.pool$`)

// PoolKind tells which pool a list of pieces belongs to.
func PoolKind(list string) string {
	if strings.HasSuffix(strings.ToLower(strings.TrimSuffix(list, PiecesExt)), ".arc") {
		return Streams
	}
	return Levels
}

func poolNumber(n, kind string) int {
	if m := poolName.FindStringSubmatch(n); m != nil && m[1] == kind {
		k, _ := strconv.Atoi(m[2])
		return k
	}
	return 0
}

func lists(dir, kind string) map[string]*pieceList {
	out := map[string]*pieceList{}
	fs, _ := filepath.Glob(filepath.Join(globEscape(dir), "*"+PiecesExt))
	for _, f := range fs {
		if PoolKind(f) != kind {
			continue
		}
		l, err := readPieces(f)
		if err != nil {
			l = nil
		}
		out[f] = l
	}
	return out
}

func globEscape(s string) string {
	if runtime.GOOS == "windows" {
		return s // no escapes there; a folder with [ in its name finds nothing
	}
	return strings.NewReplacer(`\`, `\\`, `[`, `\[`, `*`, `\*`, `?`, `\?`).Replace(s)
}

// OpenPool readies the folder's pool of one kind for writing. Every piece in it is unpacked and compared with its hash; lists that use a damaged or
// missing one are deleted (their levels have to be written again), and so are pools no list uses.
func OpenPool(dir, kind string, cancel func() bool) (*Pool, error) {
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return nil, err
	}
	ls := lists(dir, kind)
	used := map[string]bool{}
	top := 0
	p := &Pool{dir: dir, kind: kind, index: map[pieceHash]record{}}
	for _, l := range ls {
		if l != nil {
			used[l.pool] = true
		}
	}
	ents, err := os.ReadDir(dir)
	if err != nil {
		return nil, err
	}
	good := map[string]map[record]bool{}
	for _, e := range ents {
		k := poolNumber(e.Name(), kind)
		if k == 0 {
			continue
		}
		top = max(top, k)
		if !used[e.Name()] {
			os.Remove(filepath.Join(dir, e.Name()))
			continue
		}
		q := &Pool{dir: dir, kind: kind, name: e.Name(), index: map[pieceHash]record{}}
		if err := q.load(cancel); err != nil {
			return nil, err
		}
		good[q.name] = map[record]bool{}
		for _, r := range q.index {
			good[q.name][r] = true
		}
		if poolNumber(q.name, kind) > poolNumber(p.name, kind) {
			q, p = p, q
		}
		if q.f != nil {
			q.f.Close()
		}
	}
	datas := map[string]bool{}
	for file, l := range ls {
		ok := l != nil
		for i := 0; ok && i < len(l.rows); i++ {
			w := l.rows[i]
			ok = w.off == 0 || w.off&inData != 0 || good[l.pool][record{w.off, w.packed, w.size}]
		}
		if ok && l.data != "" {
			if ok = l.hasData(dir); ok {
				datas[l.data] = true
			}
		}
		if !ok {
			if err := os.Remove(file); err != nil {
				return nil, err
			}
		}
	}
	for _, e := range ents { // data files no list uses, unfinished ones
		if n := strings.TrimSuffix(e.Name(), ".part"); kind == Streams && strings.HasSuffix(n, DataExt) && !datas[e.Name()] {
			os.Remove(filepath.Join(dir, e.Name()))
		}
	}
	if p.f == nil {
		if err := p.create(top + 1); err != nil {
			return nil, err
		}
	}
	return p, nil
}

func (p *Pool) create(number int) (err error) {
	p.name = fmt.Sprintf("%s-%d.pool", p.kind, number)
	if p.f, err = os.Create(filepath.Join(p.dir, p.name)); err != nil {
		return err
	}
	p.size = int64(len(poolMagic))
	_, err = p.f.WriteAt([]byte(poolMagic), 0)
	return err
}

func (p *Pool) load(cancel func() bool) (err error) {
	if p.f, err = os.OpenFile(filepath.Join(p.dir, p.name), os.O_RDWR, 0); err != nil {
		return err
	}
	st, err := p.f.Stat()
	if err != nil {
		return err
	}
	type found struct {
		off int64
		b   []byte
	}
	ch := make(chan found, 64)
	var wg sync.WaitGroup
	for range runtime.NumCPU() {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for x := range ch {
				r := record{uint32(x.off), binary.LittleEndian.Uint32(x.b[16:]), binary.LittleEndian.Uint32(x.b[20:])}
				if d, err := unpack(x.b, r); err == nil && hashPiece(d) == pieceHash(x.b[:16]) {
					p.mu.Lock()
					p.index[pieceHash(x.b[:16])] = r
					p.mu.Unlock()
				}
			}
		}()
	}
	r := io.NewSectionReader(p.f, 0, st.Size())
	br := bufio.NewReaderSize(r, 1<<20)
	head := make([]byte, len(poolMagic))
	if _, err := io.ReadFull(br, head); err == nil && string(head) == poolMagic {
		p.size = int64(len(head))
		for !cancel() {
			h := make([]byte, recHead, recHead+pieceMax)
			if _, err := io.ReadFull(br, h); err != nil {
				break
			}
			pn, un := binary.LittleEndian.Uint32(h[16:]), binary.LittleEndian.Uint32(h[20:])
			if pn == 0 || pn > un || un > pieceMax {
				break
			}
			b := h[:recHead+pn]
			if _, err := io.ReadFull(br, b[recHead:]); err != nil {
				break
			}
			ch <- found{p.size, b}
			p.size += int64(len(b))
		}
	}
	close(ch)
	wg.Wait()
	if cancel() {
		p.f.Close()
		return ErrCancelled
	}
	if p.size == 0 { // not a pool at all
		p.size = int64(len(poolMagic))
		if _, err := p.f.WriteAt([]byte(poolMagic), 0); err != nil {
			return err
		}
	}
	return p.f.Truncate(p.size)
}

func (p *Pool) Close() error {
	err := p.f.Sync()
	if e := p.f.Close(); err == nil {
		err = e
	}
	return err
}

func deflatePiece(b []byte) []byte {
	var z []byte
	if CompressChunk != nil && len(b) > 0 { // a zlib stream: 2 bytes in front, 4 behind
		if c := CompressChunk(b); len(c) > 6 {
			z = c[2 : len(c)-4]
		}
	} else {
		var w bytes.Buffer
		f, _ := flate.NewWriter(&w, flate.BestCompression)
		f.Write(b)
		f.Close()
		z = w.Bytes()
	}
	if z == nil || len(z) >= len(b) {
		return b
	}
	return z
}

// put stores the pieces that are not in the pool yet and returns the row of each.
func (p *Pool) put(list [][]byte) ([]pieceRow, error) {
	rows := make([]pieceRow, len(list))
	hs, packed := make([]pieceHash, len(list)), make([][]byte, len(list))
	seen := map[pieceHash]bool{}
	var wg sync.WaitGroup
	for i, b := range list {
		hs[i] = hashPiece(b)
		p.mu.Lock()
		_, have := p.index[hs[i]]
		p.mu.Unlock()
		if have || seen[hs[i]] {
			continue
		}
		seen[hs[i]] = true
		packers <- struct{}{}
		wg.Add(1)
		go func() {
			defer func() { <-packers; wg.Done() }()
			packed[i] = deflatePiece(b)
		}()
	}
	wg.Wait()
	p.mu.Lock()
	defer p.mu.Unlock()
	if p.err != nil {
		return nil, p.err
	}
	var out []byte
	fresh := map[pieceHash]record{}
	for i, b := range list {
		r, have := p.index[hs[i]]
		if !have {
			r, have = fresh[hs[i]]
		}
		if !have {
			r = record{uint32(p.size + int64(len(out))), uint32(len(packed[i])), uint32(len(b))}
			if p.size+int64(len(out))+recHead+pieceMax > 0x7FFFFFFF { // the game reads it with 32-bit positions
				return nil, fmt.Errorf("%s would be over 2 GB", p.name)
			}
			out = append(out, hs[i][:]...)
			out = binary.LittleEndian.AppendUint32(out, r.packed)
			out = binary.LittleEndian.AppendUint32(out, r.size)
			out = append(out, packed[i]...)
			fresh[hs[i]] = r
		}
		rows[i] = pieceRow{r.off, r.size, r.packed}
	}
	if _, err := p.f.WriteAt(out, p.size); err != nil { // nothing refers to it; the next pieces go over it
		return nil, err
	}
	p.size += int64(len(out))
	for h, r := range fresh {
		p.index[h] = r
	}
	return rows, nil
}

// cutter takes a file written from front to back (every Write starts a piece, gaps are zeros).
type cutter struct {
	p      *Pool
	l      pieceList
	pos    int64
	at     []int
	batch  [][]byte
	cancel func() bool
}

func (c *cutter) Seek(off int64, whence int) (int64, error) {
	if whence != io.SeekStart || off < c.pos {
		return 0, errors.New("only forward")
	}
	for off > c.pos {
		n := min(off-c.pos, pieceMax)
		c.l.crc = crc32.Update(c.l.crc, crc32.IEEETable, make([]byte, n))
		c.l.rows = append(c.l.rows, pieceRow{0, uint32(n), 1})
		c.pos += n
	}
	return off, nil
}

func (c *cutter) Write(b []byte) (int, error) {
	c.l.crc = crc32.Update(c.l.crc, crc32.IEEETable, b)
	c.pos += int64(len(b))
	for d := b; len(d) > 0; {
		n := cutPiece(d)
		c.at, c.batch, c.l.rows = append(c.at, len(c.l.rows)), append(c.batch, d[:n]), append(c.l.rows, pieceRow{})
		d = d[n:]
		if len(c.batch) == batchLen {
			if err := c.flush(); err != nil {
				return 0, err
			}
		}
	}
	return len(b), c.flush()
}

func (c *cutter) flush() error {
	if c.cancel != nil && c.cancel() {
		return ErrCancelled
	}
	rows, err := c.p.put(c.batch)
	for i, r := range rows {
		c.l.rows[c.at[i]] = r
	}
	c.at, c.batch = c.at[:0], c.batch[:0]
	return err
}

// WritePieces writes the archive Repack would make (uncompressed) as a list of pieces to file, and reads it back.
func (p *Pool) WritePieces(file string, entries []RepackEntry, opts RepackOptions, cancel func() bool) error {
	opts.KeepZlib, opts.Compressed, opts.uncompressed = false, false, true
	c := &cutter{p: p, cancel: cancel}
	if err := repackTo(c, entries, opts); err != nil {
		return err
	}
	if c.pos > 0x7FFFFFFF {
		return errors.New("over 2 GB")
	}
	if err := p.f.Sync(); err != nil {
		return err
	}
	p.mu.Lock()
	c.l.size, c.l.pool, c.l.need = uint32(c.pos), p.name, uint32(p.size)
	p.mu.Unlock()
	if err := c.l.write(file); err != nil {
		return err
	}
	if opts.NoVerify {
		return nil
	}
	r, err := openPieces(file)
	if err != nil {
		return err
	}
	defer r.Close()
	h := crc32.NewIEEE()
	if _, err := io.CopyBuffer(h, io.NewSectionReader(r, 0, int64(r.size)), make([]byte, pieceMax)); err != nil {
		return err
	}
	if h.Sum32() != c.l.crc {
		return fmt.Errorf("%s was not written correctly", filepath.Base(file))
	}
	return nil
}

// Tidy writes a new pool without the pieces no list uses any more, when they are more than an eighth of it, or when the lists use several
// pools (a Tidy that was cut off). free is the space on the disk; without enough of it nothing happens.
func (p *Pool) Tidy(free uint64, cancel func() bool) error {
	ls := lists(p.dir, p.kind)
	files := make([]string, 0, len(ls))
	live := map[string]map[uint32]pieceRow{}
	var sum int64
	for f, l := range ls {
		if l == nil {
			return fmt.Errorf("%s is damaged", filepath.Base(f))
		}
		files = append(files, f)
		if live[l.pool] == nil {
			live[l.pool] = map[uint32]pieceRow{}
		}
		for _, r := range l.rows {
			if _, ok := live[l.pool][r.off]; !ok && r.off != 0 && r.off&inData == 0 {
				live[l.pool][r.off] = r
				sum += recHead + int64(r.packed)
			}
		}
	}
	if len(files) == 0 || len(live) == 1 && live[p.name] != nil && p.size-sum <= p.size/8 || free < uint64(sum)+(64<<20) {
		return nil
	}
	slices.Sort(files)
	n := &Pool{dir: p.dir, kind: p.kind, index: map[pieceHash]record{}}
	top := 0
	for name := range live {
		top = max(top, poolNumber(name, p.kind))
	}
	if err := n.create(max(top, poolNumber(p.name, p.kind)) + 1); err != nil {
		return err
	}
	old := map[string]*os.File{}
	defer func() {
		for _, f := range old {
			f.Close()
		}
	}()
	drop := func(err error) error { // nothing uses it yet
		n.f.Close()
		os.Remove(filepath.Join(n.dir, n.name))
		return err
	}
	now := map[string][]pieceRow{}
	for _, file := range files {
		l := ls[file]
		if old[l.pool] == nil {
			f, err := os.Open(filepath.Join(p.dir, l.pool))
			if err != nil {
				return drop(err)
			}
			old[l.pool] = f
		}
		var out []byte
		start := n.size
		for _, r := range l.rows {
			if r.off != 0 && r.off&inData == 0 {
				b := make([]byte, recHead+r.packed)
				if _, err := old[l.pool].ReadAt(b, int64(r.off)); err != nil {
					return drop(err)
				}
				h := pieceHash(b[:16])
				q, ok := n.index[h]
				if !ok {
					q = record{uint32(n.size), r.packed, r.size}
					n.index[h] = q
					n.size += int64(len(b))
					out = append(out, b...)
				}
				r.off, r.packed = q.off, q.packed
			}
			now[file] = append(now[file], r)
		}
		if _, err := n.f.WriteAt(out, start); err != nil {
			return drop(err)
		}
		if cancel() {
			return drop(ErrCancelled)
		}
	}
	if err := n.f.Sync(); err != nil {
		return drop(err)
	}
	for _, file := range files { // from here on every list is right at any moment, with the old pool or the new one
		l := ls[file]
		l.rows, l.pool, l.need = now[file], n.name, uint32(n.size)
		if err := l.write(file + ".part"); err != nil {
			n.f.Close()
			return err
		}
		if err := syncRename(file+".part", file); err != nil {
			n.f.Close()
			return err
		}
	}
	p.f.Close()
	for name, f := range old {
		f.Close()
		delete(old, name)
		os.Remove(filepath.Join(p.dir, name))
	}
	if p.name != n.name {
		os.Remove(filepath.Join(p.dir, p.name))
	}
	p.f, p.name, p.size, p.index = n.f, n.name, n.size, n.index
	return nil
}

func syncRename(tmp, dst string) error {
	f, err := os.OpenFile(tmp, os.O_RDWR, 0)
	if err != nil {
		return err
	}
	err = f.Sync()
	if e := f.Close(); err == nil {
		err = e
	}
	if err != nil {
		return err
	}
	return os.Rename(tmp, dst)
}
