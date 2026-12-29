package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"image/color"
	"image/png"
	"math"
	"os"
	"path"
	"path/filepath"
	"slices"
	"strings"

	"mad2launcher/etc2"
	"mad2launcher/iga"
)

// The button pictures in other styles (source/runtime/native_icons.h) are made on the player's computer: the Xbox, PlayStation and Nintendo
// sets from the pictures in the player's own copy of the game, the modern and the keyboard sets by putting Kenney's "Input Prompts"
// (icons/kenney, CC0) into the game's font and onto its light bulbs, and those of the first game from the player's copy of that one, if there is one.
// CONTROLLER-NOTES.md has the places; tools/gfx/view_icons.py shows a file.
//
// File: "M2IC", u32 sets, u32 records; a record is u16 w, h (of the texture step), x, y, rw, rh, then the DXT5 blocks of that rectangle once
// per set. Set 0 is the original: the runtime finds a texture by comparing with it.
const (
	iconSets            = 9 // xbox, playstation, nintendo, the same three modern, three for the keyboard (Options > Controller > Key Prompts)
	iconFirst           = 9 // with the first game four more: its Xbox, PlayStation and Nintendo buttons, and the signs of its PC version
	iconFontW, iconRowY = 1024, 948
	iconRowW, iconRowH  = 728, 64
)

var (
	iconCells = map[byte][]int{'a': {32, 637}, 'x': {89}, 'y': {146}, 'b': {204, 698}, 'r': {508}, 'l': {570}} // middle of a cell in the font row; r l = the sticks
	iconOther = map[byte]byte{'a': 'b', 'b': 'a', 'x': 'y', 'y': 'x'}                                          // Nintendo's letters in the same places
	iconModel = [3]map[byte]string{
		{'a': "xbox_button_color_a", 'b': "xbox_button_color_b", 'x': "xbox_button_color_x", 'y': "xbox_button_color_y", 'l': "xbox_stick_l", 'r': "xbox_stick_r"},
		{'a': "playstation_button_color_cross", 'b': "playstation_button_color_circle", 'x': "playstation_button_color_square", 'y': "playstation_button_color_triangle", 'l': "playstation_stick_l", 'r': "playstation_stick_r"},
		{'a': "switch_button_b", 'b': "switch_button_a", 'x': "switch_button_y", 'y': "switch_button_x", 'l': "switch_stick_l", 'r': "switch_stick_r"},
	}
	iconKeys = [3]map[byte]string{{'a': "c", 'x': "q", 'y': "e", 'b': "f"}, {'a': "n", 'x': "u", 'y': "o", 'b': "h"}, {'a': "1", 'x': "7", 'y': "9", 'b': "3"}}
)

// iconsPath is the finished file. It depends only on pictures that are the same in every copy of the game, so it is made once; another name when
// something here or in icons/kenney changes, so that it is made again.
func iconsPath() string { return filepath.Join(stateDir(), "button-icons-1.bin") }

// iconsFirstPath is the same with the pictures of the first game behind the others.
func iconsFirstPath(root string) string {
	n := "button-icons-1-first-1"
	if exists(firstNintendo(root)) { // another name, so that it is made again when the picture comes or goes
		n += "-n"
	}
	return filepath.Join(stateDir(), n+".bin")
}

// firstNintendo is a picture the player may put there: the fonts of the first game's GameCube version on one sheet (521 x 1682). The PC version
// has no such buttons, and a picture of the game is not part of this program.
func firstNintendo(root string) string {
	return filepath.Join(root, "first-game-icons", "nintendo.png")
}

// iconsFile is the one to use.
func (c Config) iconsFile(root string) string {
	if c.FirstGame != "" && exists(iconsFirstPath(root)) {
		return iconsFirstPath(root)
	}
	return iconsPath()
}

// prepareIcons makes the file if it is missing. Without the pictures of the first game it is made all the same.
func prepareIcons(root string, c Config, say func(string)) error {
	if c.FirstGame != "" && !exists(iconsFirstPath(root)) {
		first, err := firstFaces(c.FirstGame, firstNintendo(root))
		if err == nil {
			err = writeIcons(root, c, iconsFirstPath(root), first, say)
		}
		if err == nil {
			return nil
		}
		say("Buttons of the first game not used: " + err.Error())
	}
	if exists(c.iconsFile(root)) {
		return nil
	}
	return writeIcons(root, c, iconsPath(), nil, say)
}

// The phone's game data has its textures converted to ETC2, so the button
// pictures pushed there are ETC2 blocks too (same block layout as DXT5, magic
// M2E2). The PC keeps the DXT5 file above.
func iconsETC2Path() string { return filepath.Join(stateDir(), "button-icons-1-etc2.bin") }

func iconsFirstETC2Path(root string) string {
	n := "button-icons-1-first-1-etc2"
	if exists(firstNintendo(root)) {
		n += "-n"
	}
	return filepath.Join(stateDir(), n+".bin")
}

func (c Config) iconsETC2File(root string) string {
	if c.FirstGame != "" && exists(iconsFirstETC2Path(root)) {
		return iconsFirstETC2Path(root)
	}
	return iconsETC2Path()
}

func prepareIconsETC2(root string, c Config, say func(string)) error {
	if c.FirstGame != "" && !exists(iconsFirstETC2Path(root)) {
		first, err := firstFaces(c.FirstGame, firstNintendo(root))
		if err == nil {
			err = writeIconsETC2(root, c, iconsFirstETC2Path(root), first, say)
		}
		if err == nil {
			return nil
		}
		say("Buttons of the first game not used: " + err.Error())
	}
	if exists(c.iconsETC2File(root)) {
		return nil
	}
	return writeIconsETC2(root, c, iconsETC2Path(), nil, say)
}

// firstFaces reads the round buttons of the first game: the Xbox ones from its Lemur Rave (large ones are nowhere else) and the signs its PC version
// shows instead of letters (arrow, hand, swords, star). The PC version has no complete PlayStation or Nintendo buttons;
// the Nintendo ones come from the picture nintendo, if it is there. In the order of the file, nil = none.
func firstFaces(dir, nintendo string) (out *[4]map[byte]*rgba, err error) {
	defer golfCatch(&err)
	levels := mad1Levels(dir)
	if levels == "" {
		return nil, errors.New("no levels in " + dir)
	}
	d, err := os.ReadFile(mad1File(levels, "rave.stream"))
	if err != nil {
		return nil, err
	}
	tex := map[string]*rgba{}
	for n, m := range m1Textures(d) {
		tex[strings.ToLower(n)] = m
	}
	images := mad1File(mad1File(filepath.Dir(levels), "Data"), "Images")
	out = &[4]map[byte]*rgba{0: {}, 3: {}}
	for c, n := range map[byte][2]string{'a': {"xsprite", "Cross.png"}, 'b': {"circlesprite", "Circle.png"}, 'x': {"squaresprite", "Square.png"}, 'y': {"trianglesprite", "Triangle.png"}} {
		m := tex[n[0]]
		if m == nil {
			return nil, errors.New("no picture " + n[0])
		}
		out[0][c] = m.solid(128)
		if m, err = readPNG(mad1File(images, n[1])); err != nil {
			return nil, err
		}
		out[3][c] = m.solid(250) // without its shadow, which lies to one side
	}
	if exists(nintendo) {
		m, err := readPNG(nintendo)
		if err != nil {
			return nil, err
		}
		if m.w != 521 || m.h != 1682 {
			return nil, fmt.Errorf("%s: not the sheet with 521 x 1682 pixels", filepath.Base(nintendo))
		}
		out[2] = map[byte]*rgba{ // the letters in the places a Nintendo pad has them, like the other Nintendo sets; X and Y are beans
			'a': m.crop(37, 1005, 28, 28).solid(128), 'b': m.crop(5, 1005, 28, 28).solid(128),
			'x': m.crop(68, 1011, 31, 20).smooth(8, 32), 'y': m.crop(106, 1006, 18, 27).smooth(8, 32),
		}
	}
	return out, nil
}

// smooth enlarges a small picture with hard edges and gives it an even outline, in the middle of a square of side pixels (before enlarging).
func (m *rgba) smooth(by, side int) *rgba {
	sq := &rgba{side, side, make([]uint8, 4*side*side)}
	sq.put(m, (side-m.w)/2, (side-m.h)/2, false)
	b := sq.resize(side*by, side*by)
	n := b.w
	src := make([]float64, 4*n*n)
	for i := range n * n {
		a := float64(b.p[4*i+3]) / 255
		for c := range 3 {
			src[4*i+c] = float64(b.p[4*i+c]) * a
		}
		src[4*i+3] = a
	}
	soft := slices.Clone(src)
	for _, step := range []int{4, 4 * n, 4, 4 * n} { // the mean over one small pixel to each side, twice in both directions
		t := make([]float64, len(soft))
		for i := range t {
			num := 0.
			for d := -by; d <= by; d++ {
				if j := i + d*step; j >= 0 && j < len(soft) && (step != 4 || j/(4*n) == i/(4*n)) {
					t[i] += soft[j]
				}
				num++
			}
			t[i] /= num
		}
		soft = t
	}
	for i := range n * n {
		if src[4*i+3] < .98 && soft[4*i+3] > .01 { // the edge has the color of what is inside
			for c := range 3 {
				b.p[4*i+c] = uint8(gclamp(soft[4*i+c]/soft[4*i+3], 0, 255))
			}
		}
		b.p[4*i+3] = uint8(gclamp((soft[4*i+3]-.5)*float64(by)+.5, 0, 1) * 255)
	}
	return b
}

// solid is the part of a picture with at least this opacity, as a square.
func (m *rgba) solid(alpha uint8) *rgba {
	x0, y0, x1, y1 := m.w, m.h, 0, 0
	for i := range m.w * m.h {
		if m.p[4*i+3] >= alpha {
			x0, y0, x1, y1 = min(x0, i%m.w), min(y0, i/m.w), max(x1, i%m.w+1), max(y1, i/m.w+1)
		}
	}
	if x1 <= x0 {
		golfFail("an empty picture in the first game")
	}
	return m.crop(x0, y0, x1-x0, y1-y0).resize(256, 256).round()
}

func writeIcons(root string, c Config, to string, first *[4]map[byte]*rgba, say func(string)) error {
	return writeIconsFormat(root, c, to, first, false, say)
}

func writeIconsETC2(root string, c Config, to string, first *[4]map[byte]*rgba, say func(string)) error {
	return writeIconsFormat(root, c, to, first, true, say)
}

func writeIconsFormat(root string, c Config, to string, first *[4]map[byte]*rgba, etc2Icons bool, say func(string)) error {
	why := errors.New("no global.bld and RitesOfPassage.bld in the game folder")
	for _, d := range append([]string{findGameDir(root, c)}, scriptGameDirs(root, 1)...) {
		g, r := filepath.Join(d, filepath.FromSlash(streamDir+"global.bld")), filepath.Join(d, filepath.FromSlash(streamDir+"RitesOfPassage.bld"))
		if d == "" || !existsArchive(g) || !existsArchive(r) {
			continue
		}
		say("Making the button pictures")
		var b []byte
		if b, why = makeIconsFormat(filepath.Join(root, "icons", "kenney"), first, etc2Icons, g, r); why != nil {
			continue
		}
		if err := os.MkdirAll(stateDir(), 0o755); err != nil {
			return err
		}
		tmp := to + ".tmp"
		if err := os.WriteFile(tmp, b, 0o644); err != nil {
			return err
		}
		return os.Rename(tmp, to)
	}
	return why
}

func makeIcons(kenney string, first *[4]map[byte]*rgba, levels ...string) (out []byte, err error) {
	return makeIconsFormat(kenney, first, false, levels...)
}

func makeIconsFormat(kenney string, first *[4]map[byte]*rgba, etc2Icons bool, levels ...string) (out []byte, err error) {
	defer golfCatch(&err)
	tex := map[string][]byte{}
	for _, f := range levels {
		d, err := readEntry(f, "level.bld")
		if err != nil {
			return nil, err
		}
		l := readLevel(d)
		for _, a := range l.find("igImage2") {
			n := strings.ToLower(path.Base(strings.ReplaceAll(l.name(a), "\\", "/")))
			if n != "contemp.png" && !strings.HasPrefix(n, "xbox_") && !strings.HasPrefix(n, "bulb_xbox_") || tex[n] != nil {
				continue
			}
			h := l.word(a+0x24) & 0xffff
			tex[n] = d[l.base[h]:][:l.word(l.tab+8*h)&0x7ffffff]
		}
	}
	for _, n := range strings.Fields("contemp.png xbox_a.png xbox_b.png xbox_x.png xbox_y.png xbox_a_ps3.png xbox_b_ps3.png xbox_x_ps3.png xbox_y_ps3.png bulb_xbox_a.png bulb_xbox_b.png bulb_xbox_x.png bulb_xbox_y.png") {
		if want := map[bool]int{true: iconFontW * 2048, false: 256 * 256}[n == "contemp.png"]; len(tex[n]) < want {
			return nil, fmt.Errorf("the game files have no picture %s", n)
		}
	}
	// the round button of every set, upright
	var face [iconFirst + 4]map[byte]*rgba
	sets := iconSets
	if first != nil {
		sets = len(face)
		copy(face[iconFirst:], first[:])
	}
	// what stands in for a set of the first game that is not there: this game's
	like := func(s int) int {
		if s >= iconFirst && face[s] == nil {
			return s - iconFirst
		}
		return s
	}
	for s := range iconSets {
		face[s] = map[byte]*rgba{}
		for _, c := range []byte("abxylr") {
			stick := c == 'l' || c == 'r'
			switch {
			case s == 1 && !stick:
				face[s][c] = undxt(tex["xbox_"+string(c)+"_ps3.png"], 256, 256).flip().round()
			case s == 2 && !stick:
				face[s][c] = undxt(tex["xbox_"+string(iconOther[c])+".png"], 256, 256).flip()
			case s >= 3 && s < 6 || s >= 6 && !stick:
				n := ""
				if s < 6 {
					n = iconModel[s-3][c]
				} else {
					n = "keyboard_" + iconKeys[s-6][c]
				}
				m, err := readPNG(filepath.Join(kenney, n+".png"))
				if err != nil {
					return nil, err
				}
				face[s][c] = m.backed(map[bool]int{true: 6, false: 7}[s < 6])
			}
		}
	}
	magic := "M2IC"
	if etc2Icons {
		magic = "M2E2"
	}
	out = binary.LittleEndian.AppendUint32([]byte(magic), uint32(sets))
	out = binary.LittleEndian.AppendUint32(out, 1+8*7)
	rec := func(v ...int) {
		for _, x := range v {
			out = binary.LittleEndian.AppendUint16(out, uint16(x))
		}
	}
	// the font
	rec(iconFontW, 2048, 0, iconRowY, iconRowW, iconRowH)
	var orig []byte
	for y := iconRowY / 4; y < (iconRowY+iconRowH)/4; y++ {
		orig = append(orig, tex["contemp.png"][y*iconFontW*4:][:iconRowW*4]...)
	}
	row := undxt(orig, iconRowW, iconRowH)
	origOut := orig
	if etc2Icons {
		origOut = dxt5BlocksToETC2(orig)
	}
	for s := range sets {
		s = like(s)
		if s == 0 || s >= 6 && s < iconFirst { // the texts show the keys by themselves
			out = append(out, origOut...)
			continue
		}
		im := &rgba{row.w, row.h, slices.Clone(row.p)}
		for c, at := range iconCells {
			f := face[s][c]
			for _, x := range at {
				if s == 2 && f != nil { // the letter as the font has it
					im.put(row.crop(iconCells[iconOther[c]][0]-28, 2, 56, 60), x-28, 2, false)
				} else if f != nil {
					w := 54
					if d := f.w - f.h; d >= 4 || d <= -4 {
						w = (f.w*54 + f.h/2) / f.h
					}
					im.put(&rgba{56, 62, make([]uint8, 4*56*62)}, x-28, 1, false)
					im.put(f.resize(w, 54), x-w/2, 5, true)
				}
			}
		}
		if etc2Icons {
			out = append(out, im.etc2RGBA8()...)
		} else {
			out = append(out, im.dxt5()...)
		}
	}
	// the light bulbs over things in the world (drawn 2:3 wide, so the button on them is an ellipse) and the signs of Rites of Passage; stored upside down
	for _, kind := range []string{"bulb_xbox_", "xbox_"} {
		for _, c := range []byte("abxy") {
			t := tex[kind+string(c)+".png"]
			im := make([]*rgba, sets)
			for s := 1; s < sets; s++ {
				f := face[like(s)][c]
				switch {
				case kind != "xbox_":
					im[s] = undxt(t, 256, 256)
					if s == iconFirst+2 && like(s) == s && (c == 'x' || c == 'y') { // the GameCube's beans: a plain disc in the color of the glass hides the game's own button
						glass := &rgba{256, 256, bytes.Repeat([]uint8{250, 246, 196, 255}, 256*256)}
						glass.put(f.resize(226, 226), 15, 15, true)
						f = glass.round()
					}
					im[s].put(f.resize(191, 127).flip(), 32, 107, true)
				case s < 6 || s >= iconFirst:
					im[s] = f.resize(256, 256).flip()
				default:
					im[s] = &rgba{256, 256, make([]uint8, 4*256*256)}
					im[s].put(f.resize(226, 226), 15, 15, false)
					im[s] = im[s].flip()
				}
			}
			for w, o := 256, 0; w >= 4; w /= 2 {
				rec(w, w, 0, 0, w, w)
				if etc2Icons {
					out = append(out, dxt5BlocksToETC2(t[o:o+w*w])...)
				} else {
					out = append(out, t[o:][:w*w]...)
				}
				o += w * w
				for s := 1; s < sets; s++ {
					if etc2Icons {
						out = append(out, im[s].resize(w, w).etc2RGBA8()...)
					} else {
						out = append(out, im[s].resize(w, w).dxt5()...)
					}
				}
			}
		}
	}
	return out, nil
}

func readPNG(f string) (*rgba, error) {
	r, err := os.Open(f)
	if err != nil {
		return nil, err
	}
	defer r.Close()
	im, err := png.Decode(r)
	if err != nil {
		return nil, fmt.Errorf("%s: %w", filepath.Base(f), err)
	}
	b := im.Bounds()
	m := &rgba{b.Dx(), b.Dy(), nil}
	if m.w < 8 || m.h < 8 || m.w > 2048 || m.h > 2048 {
		return nil, fmt.Errorf("%s: size %d x %d", filepath.Base(f), m.w, m.h)
	}
	for y := b.Min.Y; y < b.Max.Y; y++ {
		for x := b.Min.X; x < b.Max.X; x++ {
			c := color.NRGBAModel.Convert(im.At(x, y)).(color.NRGBA)
			m.p = append(m.p, c.R, c.G, c.B, c.A)
		}
	}
	return m, nil
}

func undxt(b []byte, w, h int) *rgba {
	m := &rgba{w, h, make([]uint8, 4*w*h)}
	for k := range w * h / 16 {
		q := b[16*k:][:16]
		al := [8]int{int(q[0]), int(q[1])}
		for i := 1; i < 7; i++ {
			if al[0] > al[1] {
				al[i+1] = ((7-i)*al[0] + i*al[1]) / 7
			} else if i < 5 {
				al[i+1] = ((5-i)*al[0] + i*al[1]) / 5
			} else {
				al[i+1] = (i - 5) * 255
			}
		}
		var pal [4][3]int
		for i := range 2 {
			v := int(q[8+2*i]) | int(q[9+2*i])<<8
			r, g, b := v>>11, v>>5&63, v&31
			pal[i] = [3]int{r<<3 | r>>2, g<<2 | g>>4, b<<3 | b>>2}
		}
		for c := range 3 {
			pal[2][c], pal[3][c] = (2*pal[0][c]+pal[1][c])/3, (pal[0][c]+2*pal[1][c])/3
		}
		ab, cb := binary.LittleEndian.Uint64(q)>>16, binary.LittleEndian.Uint32(q[12:])
		for i := range 16 {
			o := 4 * ((k/(w/4)*4+i/4)*w + k%(w/4)*4 + i%4)
			c := pal[cb>>(2*i)&3]
			m.p[o], m.p[o+1], m.p[o+2], m.p[o+3] = uint8(c[0]), uint8(c[1]), uint8(c[2]), uint8(al[ab>>(3*i)&7])
		}
	}
	return m
}

// dxt5 packs one step. Pixels that cannot be seen first get the color of the visible ones around them: the game blends between pixels, and black
// ones would show as a dark rim.
func (m *rgba) bled() []uint8 {
	w, h, q := m.w, m.h, max(1, min(m.w, m.h)/16)
	p, seen := slices.Clone(m.p), make([]bool, m.w*m.h)
	for i := range seen {
		seen[i] = m.p[4*i+3] > 8
	}
	for range q {
		next := slices.Clone(seen)
		for i := range seen {
			if seen[i] {
				continue
			}
			var sum [3]int
			n := 0
			for y := max(0, i/w-1); y <= min(h-1, i/w+1); y++ {
				for x := max(0, i%w-1); x <= min(w-1, i%w+1); x++ {
					if j := y*w + x; seen[j] {
						for c := range sum {
							sum[c] += int(p[4*j+c])
						}
						n++
					}
				}
			}
			if n > 0 {
				p[4*i], p[4*i+1], p[4*i+2], next[i] = uint8(sum[0]/n), uint8(sum[1]/n), uint8(sum[2]/n), true
			}
		}
		seen = next
	}
	return p
}

func (m *rgba) dxt5() (out []byte) {
	w, h := m.w, m.h
	p := m.bled()
	for by := 0; by < h; by += 4 {
		for bx := 0; bx < w; bx += 4 {
			var b [16][4]float64
			for i := range b {
				for c := range 4 {
					b[i][c] = float64(p[4*((by+i/4)*w+bx+i%4)+c])
				}
			}
			out = dxtBlock(out, &b, true)
		}
	}
	return
}

// etc2RGBA8 packs this picture as ETC2 RGBA8 blocks (for the phone's converted
// textures), with the same unseen-pixel colour bleed as dxt5.
func (m *rgba) etc2RGBA8() (out []byte) {
	w, h := m.w, m.h
	p := m.bled()
	for by := 0; by < h; by += 4 {
		for bx := 0; bx < w; bx += 4 {
			var bp etc2.BlockPixels
			for y := 0; y < 4; y++ {
				for x := 0; x < 4; x++ {
					o := 4 * ((by+y)*w + bx + x)
					bp[x*4+y] = etc2.RGBA{p[o], p[o+1], p[o+2], p[o+3]}
				}
			}
			b := etc2.EncodeRGBA8(&bp)
			out = append(out, b[:]...)
		}
	}
	return
}

// dxt5BlocksToETC2 converts DXT5 blocks exactly as the game-data converter
// does, so set 0 of an ETC2 icon file matches the converted game atlas.
func dxt5BlocksToETC2(d []byte) []byte {
	out := make([]byte, len(d))
	for off := 0; off+16 <= len(d); off += 16 {
		bp := etc2.DecodeBC3(d[off : off+16])
		b := etc2.EncodeRGBA8(&bp)
		copy(out[off:off+16], b[:])
	}
	return out
}

func (m *rgba) flip() *rgba {
	o := &rgba{m.w, m.h, make([]uint8, 0, len(m.p))}
	for y := m.h - 1; y >= 0; y-- {
		o.p = append(o.p, m.p[4*y*m.w:][:4*m.w]...)
	}
	return o
}

func (m *rgba) crop(x, y, w, h int) *rgba {
	o := &rgba{w, h, make([]uint8, 0, 4*w*h)}
	for r := range h {
		o.p = append(o.p, m.p[4*((y+r)*m.w+x):][:4*w]...)
	}
	return o
}

// put copies a picture into this one, or lays it over it; what does not fit is left out.
func (m *rgba) put(s *rgba, x0, y0 int, over bool) {
	for y := range s.h {
		for x := range s.w {
			if x+x0 < 0 || y+y0 < 0 || x+x0 >= m.w || y+y0 >= m.h {
				continue
			}
			d, c := m.p[4*((y+y0)*m.w+x+x0):][:4], s.p[4*(y*s.w+x):][:4]
			if !over {
				copy(d, c)
				continue
			}
			a, b := float64(c[3])/255, float64(d[3])/255
			t := a + b*(1-a)
			for i := range 3 {
				if t > 0 {
					d[i] = uint8((float64(c[i])*a+float64(d[i])*b*(1-a))/t + .5)
				}
			}
			d[3] = uint8(t*255 + .5)
		}
	}
}

// round cuts away the corners around a disc that fills the picture.
func (m *rgba) round() *rgba {
	r := float64(m.w) / 2
	for y := range m.h {
		for x := range m.w {
			in := r - 1.5 - math.Hypot(float64(x)+.5-r, float64(y)+.5-r)
			m.p[4*(y*m.w+x)+3] = uint8(gclamp(in, 0, 1) * 255)
		}
	}
	return m
}

// backed cuts a picture to its shape and puts a dark one behind it, ring pixels larger and without holes: Kenney's letters are holes, and they have to
// be readable on every background.
func (m *rgba) backed(ring int) *rgba {
	x0, y0, x1, y1 := m.w, m.h, 0, 0
	for i := range m.w * m.h {
		if m.p[4*i+3] > 0 {
			x0, y0, x1, y1 = min(x0, i%m.w), min(y0, i/m.w), max(x1, i%m.w+1), max(y1, i/m.w+1)
		}
	}
	if x1 <= x0 {
		golfFail("an empty picture in icons/kenney")
	}
	im := m.crop(x0, y0, x1-x0, y1-y0)
	w, h := im.w+2*ring, im.h+2*ring
	in := func(x, y int) bool {
		x, y = x-ring, y-ring
		return x >= 0 && y >= 0 && x < im.w && y < im.h && im.p[4*(y*im.w+x)+3] > 127
	}
	back := &rgba{w, h, make([]uint8, 4*w*h)}
	far := make([]bool, w*h) // clearly outside the ring
	for i := range far {
		near := math.Inf(1)
		for dy := -ring - 1; dy <= ring+1; dy++ {
			for dx := -ring - 1; dx <= ring+1; dx++ {
				if in(i%w+dx, i/w+dy) {
					near = min(near, math.Hypot(float64(dx), float64(dy)))
				}
			}
		}
		a := gclamp(float64(ring)+.5-near, 0, 1)
		far[i] = a == 0
		copy(back.p[4*i:], []uint8{30, 34, 42, uint8(a * 255)})
	}
	// what of that cannot be reached from the edge is a hole
	open, todo := make([]bool, w*h), []int{}
	visit := func(x, y int) {
		if x >= 0 && y >= 0 && x < w && y < h && far[y*w+x] && !open[y*w+x] {
			open[y*w+x] = true
			todo = append(todo, y*w+x)
		}
	}
	for x := range w {
		visit(x, 0)
		visit(x, h-1)
	}
	for y := range h {
		visit(0, y)
		visit(w-1, y)
	}
	for len(todo) > 0 {
		i := todo[len(todo)-1]
		todo = todo[:len(todo)-1]
		visit(i%w-1, i/w)
		visit(i%w+1, i/w)
		visit(i%w, i/w-1)
		visit(i%w, i/w+1)
	}
	for i := range far {
		if far[i] && !open[i] {
			back.p[4*i+3] = 255
		}
	}
	back.put(im, ring, ring, true)
	return back
}

// resize is Lanczos in both directions; colors count by how much of them can be seen.
func (m *rgba) resize(w, h int) *rgba {
	if w == m.w && h == m.h {
		return m
	}
	src := make([]float64, 4*m.w*m.h)
	for i := range m.w * m.h {
		a := float64(m.p[4*i+3]) / 255
		for c := range 3 {
			src[4*i+c] = float64(m.p[4*i+c]) * a
		}
		src[4*i+3] = a
	}
	sinc := func(x float64) float64 {
		if x == 0 {
			return 1
		}
		return math.Sin(math.Pi*x) / (math.Pi * x)
	}
	// one direction: n lines of a pixels, step apart, become b pixels
	pass := func(src []float64, a, b, step, n, line, step2, line2 int) []float64 {
		dst := make([]float64, 4*n*b)
		k := float64(a) / float64(b)
		wide := max(k, 1)
		for i := range b {
			mid := (float64(i) + .5) * k
			lo, hi := max(0, int(mid-3*wide)), min(a, int(math.Ceil(mid+3*wide)))
			var ws []float64
			sum := 0.
			for j := lo; j < hi; j++ {
				v := 0.
				if x := (float64(j) + .5 - mid) / wide; math.Abs(x) < 3 {
					v = sinc(x) * sinc(x/3)
				}
				ws, sum = append(ws, v), sum+v
			}
			for y := range n {
				for j, v := range ws {
					for c := range 4 {
						dst[4*(y*line2+i*step2)+c] += src[4*(y*line+(lo+j)*step)+c] * v / sum
					}
				}
			}
		}
		return dst
	}
	t := pass(src, m.w, w, 1, m.h, m.w, 1, w)
	t = pass(t, m.h, h, w, w, 1, w, 1)
	o := &rgba{w, h, make([]uint8, 4*w*h)}
	for i := range w * h {
		a := gclamp(t[4*i+3], 0, 1)
		for c := 0; c < 3 && a > 0; c++ {
			o.p[4*i+c] = uint8(gclamp(t[4*i+c]/a, 0, 255) + .5)
		}
		o.p[4*i+3] = uint8(a*255 + .5)
	}
	return o
}

// existsArchive: as a file or, in an install, as a list of pieces.
func existsArchive(p string) bool { _, err := iga.Stat(p); return err == nil }
