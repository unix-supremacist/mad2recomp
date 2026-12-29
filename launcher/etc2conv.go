package main

// PC-side BC1/BC3 (and BC2) -> ETC2 texture conversion for phones without BC
// textures. It rewrites the igImage2 handle data in an IGZ level file in
// place: DXT1 blocks (8 bytes) become ETC2 RGB8A1 (8 bytes, with 1-bit
// punchthrough alpha), DXT5/DXT3 blocks (16 bytes) become ETC2 RGBA8/EAC
// (16 bytes). The file size, the handle table and every offset stay the same,
// so the surrounding IGA archive is unchanged.

import (
	"bytes"
	"fmt"
	"runtime"
	"sync"
	"sync/atomic"

	"mad2launcher/etc2"
	"mad2launcher/iga"
)

const (
	etc2KeyDXT1 = 0x9b23f154
	etc2KeyDXT3 = 0x21f06713
	etc2KeyDXT5 = 0xe2befd94
)

type etc2Stats struct {
	Textures int
	Blocks   int
	Bytes    int64
	Other    int // igImage2 objects left untouched (uncompressed formats)
}

type etc2BlockJob struct {
	off    int
	blocks int
	kind   uint8 // 1 BC1, 2 BC2, 3 BC3
}

func etc2ConvertBlocks(d []byte, j etc2BlockJob) {
	switch j.kind {
	case 1:
		for i := 0; i < j.blocks; i++ {
			o := j.off + i*8
			bp := etc2.DecodeBC1(d[o : o+8])
			enc := etc2.EncodeRGB8A1(&bp)
			copy(d[o:o+8], enc[:])
		}
	case 2:
		for i := 0; i < j.blocks; i++ {
			o := j.off + i*16
			bp := etc2.DecodeBC2(d[o : o+16])
			enc := etc2.EncodeRGBA8(&bp)
			copy(d[o:o+16], enc[:])
		}
	case 3:
		for i := 0; i < j.blocks; i++ {
			o := j.off + i*16
			bp := etc2.DecodeBC3(d[o : o+16])
			enc := etc2.EncodeRGBA8(&bp)
			copy(d[o:o+16], enc[:])
		}
	}
}

// convertIGZETC2 converts every DXT1/DXT3/DXT5 igImage2 in an IGZ buffer in
// place and returns what it changed. Other formats are left alone.
func convertIGZETC2(d []byte, workers int, cancel func() bool) (st etc2Stats, err error) {
	defer func() {
		if r := recover(); r != nil {
			if e, ok := r.(golfErr); ok {
				err = fmt.Errorf("not a level IGZ: %w", e.error)
			} else {
				panic(r)
			}
		}
	}()
	l := readLevel(d)
	seen := map[int]uint8{}
	var jobs []etc2BlockJob
	for _, a := range l.find("igImage2") {
		fi := l.word(a+0x18) & 0x7fffffff
		if fi < 0 || fi >= len(l.ext) {
			continue
		}
		key := uint32(l.ext[fi])
		var kind uint8
		var blockBytes int
		switch key {
		case etc2KeyDXT1:
			kind, blockBytes = 1, 8
		case etc2KeyDXT3:
			kind, blockBytes = 2, 16
		case etc2KeyDXT5:
			kind, blockBytes = 3, 16
		default:
			st.Other++
			continue
		}
		hi := l.word(a+0x24) & 0xffff
		if hi >= len(l.base) || l.tab == 0 || l.tab+8*hi+8 > len(d) {
			return st, fmt.Errorf("igImage2 handle %d out of range", hi)
		}
		if k, ok := seen[hi]; ok {
			if k != kind {
				return st, fmt.Errorf("image handle %d reused with two formats", hi)
			}
			continue
		}
		seen[hi] = kind
		base := l.base[hi]
		size := l.word(l.tab+8*hi) & 0x07ffffff
		if base < 0 || base+size > len(d) {
			return st, fmt.Errorf("image handle %d data out of range", hi)
		}
		dims := l.word(a + 0xC)
		w, h := dims&0xffff, dims>>16
		mips := l.word(a+0x10) >> 16
		if mips < 1 {
			mips = 1
		}
		expected := 0
		ww, hh := w, h
		type mip struct{ off, blocks int }
		mipsInfo := make([]mip, 0, mips)
		for m := 0; m < mips; m++ {
			bw, bh := (max(1, ww)+3)/4, (max(1, hh)+3)/4
			n := bw * bh
			mipsInfo = append(mipsInfo, mip{expected, n})
			expected += n * blockBytes
			if ww > 1 {
				ww >>= 1
			}
			hh = max(1, hh/2)
		}
		if expected != size {
			return st, fmt.Errorf("image handle %d: size %d is not a %dx%d mip chain of %d-byte blocks (%d)", hi, size, w, h, blockBytes, expected)
		}
		st.Textures++
		st.Bytes += int64(size)
		for _, m := range mipsInfo {
			st.Blocks += m.blocks
			const chunk = 8192
			for b := 0; b < m.blocks; b += chunk {
				n := min(chunk, m.blocks-b)
				jobs = append(jobs, etc2BlockJob{off: base + m.off + b*blockBytes, blocks: n, kind: kind})
			}
		}
	}
	if len(jobs) == 0 {
		return st, nil
	}
	if workers <= 0 {
		workers = runtime.NumCPU()
	}
	if workers > len(jobs) {
		workers = len(jobs)
	}
	var next atomic.Int64
	var wg sync.WaitGroup
	var firstErr atomic.Value
	var cancelled atomic.Bool
	for w := 0; w < workers; w++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for {
				if cancel != nil && cancel() {
					cancelled.Store(true)
					return
				}
				i := int(next.Add(1) - 1)
				if i >= len(jobs) {
					return
				}
				if firstErr.Load() != nil {
					return
				}
				etc2ConvertBlocks(d, jobs[i])
			}
		}()
	}
	wg.Wait()
	if cancelled.Load() {
		return st, iga.ErrCancelled
	}
	if v := firstErr.Load(); v != nil {
		return st, v.(error)
	}
	return st, nil
}

// convertIGABytes converts all entries whose name ends in .texs or is
// level.bld inside an uncompressed archive extracted as bytes. It is used for
// .texs files in streamed archives and by tests.
func convertIGZFileBytes(name string, d []byte, workers int, cancel func() bool) (etc2Stats, error) {
	lower := bytes.ToLower([]byte(name))
	if bytes.HasSuffix(lower, []byte(".texs")) || bytes.Equal(lower, []byte("level.bld")) {
		return convertIGZETC2(d, workers, cancel)
	}
	return etc2Stats{}, nil
}
