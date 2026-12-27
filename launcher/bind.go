package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"
	"strings"
)

// The engine is 30 DLLs. A call from one to another reads its target from the caller's import table, which never changes once the
// modules are bound (bind_imports in linux_runtime.c). The translation knows both sides, so bindImports makes them direct calls, and
// copies very small functions (empty constructors, getters) into the caller. Many functions only jump to one in another module (every module has
// its own copy of the templates' members): their callers call that one. What the runtime may look at stays as it was:
// any target or return address that is written as a number anywhere in source/runtime, any function whose export name is written
// there, the calls of the widescreen window, and all of bindNot. MAD2_CHECK_BIND=<build/gen> makes the game check every bound call
// against the runtime's hooks (mad2_check_bind in linux_runtime.c): run it after adding a hook that is found in another way.

const bindVersion = "bind 5"

// modules that are never bound to: the C library and FMOD are partly answered by the runtime, AWL is the start-up code
var bindNot = map[string]bool{"msvcr80": true, "fmod": true, "AWL": true}

// The code after ViewerCommonLib's calls of getTraversalContext: native_widescreen.h acts on the calls that return into it.
const bindWideLo, bindWideHi = 0x56023200, 0x56023270

const bindTiny = 14 // a function of at most so many instructions, without calls and jumps, is copied into the caller

type bindFunc struct {
	xd   bool   // has the entry with arguments in registers
	xs   bool   // has the one of short.go
	ret  uint32 // bytes of arguments it takes from the stack
	tiny string // the text of its body, when it is copied into callers
	jump uint32 // all it does is jump to what this place of the import table names
}

func (f *bindFunc) declare(b *strings.Builder, t uint32) {
	fmt.Fprintf(b, "void XRC_CC xf_%08x(XCtx *c);\n", t)
	head := ""
	switch {
	case f.xd:
		head = "u32 XRC_CC x%c_%08x(XCtx *c, XEA_T e, u32 x_c, u32 x_d)"
		fmt.Fprintf(b, head+";\n", 'd', t)
	case f.xs:
		head = "u32 XRC_CC x%c_%08x(XCtx *c, XEA_T e, u32 x_c)"
		fmt.Fprintf(b, head+";\n", 's', t)
	default:
		head = "void XRC_CC x%c_%08x(XCtx *c)"
	}
	if f.tiny != "" {
		fmt.Fprintf(b, "static inline __attribute__((always_inline)) "+strings.Replace(head, " XRC_CC", "", 1)+" {\n%s\n}\n", 'i', t, f.tiny)
	}
}

// declare puts text for the functions ts behind the first include of a translated file.
func declare(ls []string, what string, ts []uint32, one func(t uint32) string) {
	if len(ts) == 0 {
		return
	}
	sort.Slice(ts, func(i, j int) bool { return ts[i] < ts[j] })
	var d strings.Builder
	d.WriteString("#include \"xrc.h\"\n/* " + what + " */")
	for _, t := range ts {
		d.WriteString("\n" + strings.TrimSuffix(one(t), "\n"))
	}
	for i := range ls {
		if ls[i] == "#include \"xrc.h\"" || strings.HasPrefix(ls[i], "#include \"xrc.h\"\n") {
			ls[i] = d.String() + ls[i][len("#include \"xrc.h\""):]
			return
		}
	}
	panic("no include in a translated file")
}

type importSlot struct {
	va, target uint32
}

func (p *peImage) cstring(va uint32) string {
	o, ok := p.offset(va)
	if !ok {
		return ""
	}
	n := bytes.IndexByte(p.b[o:], 0)
	if n < 0 {
		return ""
	}
	return string(p.b[o : o+n])
}

func (p *peImage) u32(va uint32) uint32 {
	if o, ok := p.offset(va); ok && o+4 <= len(p.b) {
		return binary.LittleEndian.Uint32(p.b[o:])
	}
	return 0
}

// exports: name -> address, and "#ordinal" -> address. Forwarded ones are left out.
func (p *peImage) exports() map[string]uint32 {
	out := map[string]uint32{}
	dir, size := binary.LittleEndian.Uint32(p.b[p.opt+96:]), binary.LittleEndian.Uint32(p.b[p.opt+100:])
	if dir == 0 {
		return out
	}
	first, nf, nn, fs, ns, os := p.u32(dir+16), p.u32(dir+20), p.u32(dir+24), p.u32(dir+28), p.u32(dir+32), p.u32(dir+36)
	add := func(k string, i uint32) {
		if i < nf {
			if a := p.u32(fs + 4*i); a != 0 && !(a >= dir && a < dir+size) {
				out[k] = p.base + a
			}
		}
	}
	for i := uint32(0); i < nf; i++ {
		add(fmt.Sprintf("#%d", first+i), i)
	}
	for i := uint32(0); i < nn; i++ {
		add(p.cstring(p.u32(ns+4*i)), p.u32(os+2*i)&0xffff)
	}
	return out
}

// imports: the slots of the import table with the DLL (small letters) and the name or "#ordinal"
func (p *peImage) imports(f func(slot uint32, dll, name string)) {
	d := binary.LittleEndian.Uint32(p.b[p.opt+96+8:])
	for ; d != 0; d += 20 {
		names, dll, slots := p.u32(d), p.u32(d+12), p.u32(d+16)
		if dll == 0 || slots == 0 {
			return
		}
		if names == 0 {
			names = slots
		}
		for i := uint32(0); ; i += 4 {
			n := p.u32(names + i)
			if n == 0 {
				break
			}
			s := ""
			if n&0x80000000 != 0 {
				s = fmt.Sprintf("#%d", n&0xffff)
			} else {
				s = p.cstring(n + 2)
			}
			f(p.base+slots+i, strings.ToLower(p.cstring(dll)), s)
		}
	}
}

var (
	hexNumber  = regexp.MustCompile(`0[xX][0-9a-fA-F]{8,}`)
	exportName = regexp.MustCompile(`"\?[A-Za-z_][^"\s]{7,}"`)
)

// runtimeNumbers: every address and every (start of an) export name the runtime's source mentions
func runtimeNumbers(root string) (map[uint32]bool, []string, error) {
	out, seen := map[uint32]bool{}, map[string]bool{}
	dir := filepath.Join(root, "source", "runtime")
	es, err := os.ReadDir(dir)
	if err != nil {
		return nil, nil, err
	}
	for _, e := range es {
		if x := filepath.Ext(e.Name()); x != ".c" && x != ".h" {
			continue
		}
		b, err := os.ReadFile(filepath.Join(dir, e.Name()))
		if err != nil {
			return nil, nil, err
		}
		for _, n := range exportName.FindAll(b, -1) {
			seen[string(n[1:len(n)-1])] = true
		}
		for _, h := range hexNumber.FindAll(b, -1) {
			if v, err := strconv.ParseUint(string(h[2:]), 16, 64); err == nil && v >= 0x10000000 && v < 0x70000000 {
				out[uint32(v)] = true
			}
		}
	}
	var names []string
	for n := range seen {
		names = append(names, n)
	}
	sort.Strings(names)
	return out, names, nil
}

var (
	reWrap  = regexp.MustCompile(`^void XRC_CC xf_([0-9a-f]{8})\(XCtx \*c\) XRC_DWRAP\([0-9a-f]{8}, 0x([0-9a-f]+)u\)`)
	rePlain = regexp.MustCompile(`^void XRC_CC xf_([0-9a-f]{8})\(XCtx \*c\) \{`)
	reWrapS = regexp.MustCompile(`^void XRC_CC xf_([0-9a-f]{8})\(XCtx \*c\) XRC_SWRAP\([0-9a-f]{8}, 0x([0-9a-f]+)u\)`)
	reShort = regexp.MustCompile(`^u32 XRC_CC xs_([0-9a-f]{8})\(XCtx \*c, XEA_T e, u32 x_c\) \{`)
	reJump  = regexp.MustCompile(`(?m)^    /\* [0-9a-f]{8} jmp jmp\.d \[0x([0-9a-f]+)\] \*/\n    \{ u32 _ea = \(0x([0-9a-f]{8})u\);$`)
	reDirec = regexp.MustCompile(`^u32 XRC_CC xd_([0-9a-f]{8})\(XCtx \*c, XEA_T e, u32 x_c, u32 x_d\) \{`)
	reNot   = regexp.MustCompile(`\{0x([0-9a-f]{8})u, "`)
	reSite  = regexp.MustCompile(`^    \{ u32 _ea = \(0x([0-9a-f]{8})u\);$`)
	reRA    = regexp.MustCompile(`^    x_ra_ = 0x([0-9a-f]{8})u;$`)
	reCall  = regexp.MustCompile(`^(    \{ enum \{ x_sm_ = 0x[0-9a-f]+, x_fm_ = 0x[0-9a-f]+ \}; )XCALL(X?)(M?)\(M32\(_ea\)(, \d, \d)?\); \}$`)
)

func hex32(s string) uint32 { v, _ := strconv.ParseUint(s, 16, 32); return uint32(v) }

// scanFuncs reads the functions of one translated file.
func scanFuncs(text string, fs map[uint32]*bindFunc) {
	ls := strings.Split(text, "\n")
	get := func(a string) *bindFunc {
		k := hex32(a)
		if fs[k] == nil {
			fs[k] = &bindFunc{}
		}
		return fs[k]
	}
	for i := 0; i < len(ls); i++ {
		l := ls[i]
		if !strings.HasPrefix(l, "void XRC_CC xf_") && !strings.HasPrefix(l, "u32 XRC_CC xd_") && !strings.HasPrefix(l, "u32 XRC_CC xs_") {
			continue
		}
		var f *bindFunc
		if m := reWrap.FindStringSubmatch(l); m != nil {
			f = get(m[1])
			f.xd, f.ret = true, hex32(m[2])
			continue
		} else if m := reWrapS.FindStringSubmatch(l); m != nil {
			f = get(m[1])
			f.xs, f.ret = true, hex32(m[2])
			continue
		} else if m := reShort.FindStringSubmatch(l); m != nil {
			f = get(m[1])
		} else if m := rePlain.FindStringSubmatch(l); m != nil {
			f = get(m[1])
		} else if m := reDirec.FindStringSubmatch(l); m != nil {
			f = get(m[1])
		} else {
			continue
		}
		n, end := 0, i+1
		for ; end < len(ls) && ls[end] != "}"; end++ {
			if strings.HasPrefix(ls[end], "    /* ") {
				n++
			}
		}
		if n == 1 {
			if m := reJump.FindStringSubmatch(strings.Join(ls[i+1:end], "\n")); m != nil {
				f.jump = hex32(m[2])
			}
		}
		if n > 0 && n <= bindTiny {
			b := strings.Join(ls[i+1:end], "\n")
			ok := strings.Count(b, "XRC_RETURN") == 1
			for _, w := range []string{"XCALL", "goto", "XRC_XDECL", "static", "XRC_TAIL", "xrc_", "XRC_FLDCW", "L_"} {
				ok = ok && !strings.Contains(b, w)
			}
			if ok {
				f.tiny = b
			}
		}
		i = end
	}
}

// binder: what is known of all modules
type binder struct {
	fs    map[uint32]*bindFunc
	slots map[uint32]uint32 // the places of all import tables -> the functions
	not   map[uint32]bool
	usual map[uint32][]uint32 // return address of a call through a register or a table of functions -> where it goes nearly always
}

// call: how to call the function t names, in place of XCALL, X and M as in the macro's name, kinds "0, 1," for X; nil: not at all. hops: the
// jumps that were followed (place of the import table, function).
func (b *binder) call(t uint32, x, m, kinds string) (text string, to uint32, hops [][2]uint32) {
	for i := 0; ; i++ {
		f := b.fs[t]
		if f == nil || b.not[t] || i > 8 {
			return "", 0, nil
		}
		n, ok := b.slots[f.jump]
		if g := b.fs[n]; f.jump == 0 || !ok || b.not[f.jump] || b.not[n] || g == nil {
			break
		}
		hops = append(hops, [2]uint32{f.jump, n})
		t = n
	}
	f := b.fs[t]
	pre, all := map[bool]string{true: "xi", false: "xf"}[f.tiny != ""], m
	if f.tiny != "" {
		m = "" // it does not touch the SSE registers
	}
	switch {
	case f.xd && x == "":
		if f.tiny == "" {
			pre = "xd"
		}
		// c->eax: the caller was translated for a call through the table, after which XCtx is up to date (its next SM mask says so)
		return fmt.Sprintf("XCALL%sRDK(0x%08xu, %s_%08x, 15); c->eax = r_eax; r_esp += 0x%xu;", m, t, pre, t, 4+f.ret), t, hops
	case f.xs:
		if f.tiny == "" {
			pre = "xs"
		}
		return fmt.Sprintf("XCALL%s%sSDK(0x%08xu, %s%s_%08x, 0x%x, 15);", x, m, t, kinds, pre, t, f.ret), t, hops
	}
	if f.xd { // (its small text has the other form)
		pre, m = "xf", all
	}
	return fmt.Sprintf("XCALL%s%sDK(0x%08xu, %s%s_%08x, 15);", x, m, t, kinds, pre, t), t, hops
}

var reGuess = regexp.MustCompile(`^(    \{ enum \{ x_sm_ = 0x[0-9a-f]+, x_fm_ = 0x[0-9a-f]+ \}; )XCALL(X?)(M?)\((r_e..|MX?32\(_ea\)|_t)(, \d, \d)?\); \}$`)

// guess: the call in line i+1 goes to the function it usually goes to, if that is the one it means now
func (b *binder) guess(ls []string, i int, ra uint32, used map[uint32]bool, note func(slot, target, ra uint32)) {
	ts := b.usual[ra]
	if len(ts) == 0 {
		return
	}
	c := reGuess.FindStringSubmatch(ls[i+1])
	if c == nil {
		return
	}
	kinds := c[5]
	if kinds != "" {
		kinds = kinds[2:] + ", "
	}
	s := ""
	for _, t := range ts {
		if call, to, hops := b.call(t, c[2], c[3], kinds); call != "" {
			s += fmt.Sprintf("if (g_ == 0x%08xu) { %s } else ", t, call)
			used[to] = true
			note(0, t, ra)
			for _, h := range hops {
				note(h[0], h[1], ra)
			}
		}
	}
	if s != "" {
		ls[i+1] = fmt.Sprintf("%s{ u32 g_ = %s; %sXCALL%s%s(g_%s); } }", c[1], c[4], s, c[2], c[3], c[5])
	}
}

// bindFile rewrites the calls of one file. Every bound one is noted: slot, target, return address.
func (b *binder) file(text string, note func(slot, target, ra uint32)) string {
	ls := strings.Split(text, "\n")
	used := map[uint32]bool{}
	hidden := func(ra uint32) bool { return b.not[ra] || ra-bindWideLo < bindWideHi-bindWideLo }
	for i := 0; i+1 < len(ls); i++ {
		r := reRA.FindStringSubmatch(ls[i])
		if r == nil || hidden(hex32(r[1])) {
			continue
		}
		ra := hex32(r[1])
		if c := reCall.FindStringSubmatch(ls[i+1]); c != nil && i >= 2 && ls[i-1] == "    { XEA_T x_s_ = r_esp;" { // through the import table
			m := reSite.FindStringSubmatch(ls[i-2])
			if m == nil {
				b.guess(ls, i, ra, used, note)
				continue
			}
			slot := hex32(m[1])
			t, ok := b.slots[slot]
			if !ok {
				b.guess(ls, i, ra, used, note)
				continue
			} else if b.not[slot] {
				continue
			}
			kinds := c[4]
			if kinds != "" {
				kinds = kinds[2:] + ", "
			}
			if call, to, hops := b.call(t, c[2], c[3], kinds); call != "" {
				ls[i+1] = c[1] + call + " }"
				used[to] = true
				note(slot, t, ra)
				for _, h := range hops {
					note(h[0], h[1], ra)
				}
			}
		} else if strings.Contains(ls[i+1], "DK(0x") { // a function of this module that only jumps on
			ls[i+1] = reLong.ReplaceAllStringFunc(ls[i+1], func(s string) string {
				c := reLong.FindStringSubmatch(s)
				t := hex32(c[3])
				if f := b.fs[t]; f == nil || f.jump == 0 || c[3] != c[5] {
					return s
				}
				call, to, hops := b.call(t, c[1], c[2], c[4])
				if call == "" || len(hops) == 0 {
					return s
				}
				used[to] = true
				for _, h := range hops {
					note(h[0], h[1], ra)
				}
				return strings.TrimSuffix(call, ";")
			})
		} else {
			b.guess(ls, i, ra, used, note)
		}
	}
	var ts []uint32
	for t := range used {
		ts = append(ts, t)
	}
	declare(ls, "functions of other modules (launcher/bind.go)", ts, func(t uint32) string {
		var d strings.Builder
		b.fs[t].declare(&d, t)
		return d.String()
	})
	return strings.Join(ls, "\n")
}

// bindImports does it for the translated modules (name -> image file); done says which are bound already.
func bindImports(root string, images map[string]string, prof profile, done func(name string) bool, jobs int) error {
	not, hooked, err := runtimeNumbers(root)
	if err != nil {
		return err
	}
	pes, exps, names := map[string]*peImage{}, map[string]map[string]uint32{}, []string{}
	for n, f := range images {
		b, err := os.ReadFile(f)
		if err != nil {
			return err
		}
		p, err := parsePE(b)
		if err != nil {
			return fmt.Errorf("%s: %v", n, err)
		}
		pes[n] = p
		names = append(names, n)
		if !bindNot[n] {
			e := p.exports()
			exps[strings.ToLower(filepath.Base(f))] = e
			for name, va := range e {
				for _, h := range hooked {
					if strings.Contains(name, h) {
						not[va] = true
					}
				}
			}
		}
	}
	sort.Strings(names)
	files := map[string][]string{}
	fss := make([]map[uint32]*bindFunc, len(names))
	if err := parallel(min(jobs, 6), len(names), func(i int) error {
		fss[i] = map[uint32]*bindFunc{}
		dir := filepath.Join(root, "build", "gen", names[i])
		if b, err := os.ReadFile(filepath.Join(dir, "xrc_table.c")); err == nil {
			for _, m := range reNot.FindAllSubmatch(b, -1) { // what xrc could not translate goes through the runtime
				fss[i][hex32(string(m[1]))] = nil
			}
		}
		if bindNot[names[i]] {
			return nil
		}
		ps, _ := filepath.Glob(filepath.Join(dir, "src", "*.c"))
		for _, f := range ps {
			b, err := os.ReadFile(f)
			if err != nil {
				return err
			}
			skip := map[uint32]bool{}
			for k, v := range fss[i] {
				if v == nil {
					skip[k] = true
				}
			}
			scanFuncs(string(b), fss[i])
			for k := range skip {
				fss[i][k] = nil
			}
		}
		return nil
	}); err != nil {
		return err
	}
	fs := map[uint32]*bindFunc{}
	for _, m := range fss {
		for k, v := range m {
			if v != nil {
				fs[k] = v
			}
		}
	}
	for _, n := range names {
		files[n], _ = filepath.Glob(filepath.Join(root, "build", "gen", n, "src", "*.c"))
	}
	b := &binder{fs, map[uint32]uint32{}, not, prof.usual}
	for _, n := range names {
		pes[n].imports(func(slot uint32, dll, name string) {
			if t, ok := exps[dll][name]; ok {
				b.slots[slot] = t
			}
		})
	}
	if err := parallel(min(jobs, 6), len(names), func(i int) error {
		n := names[i]
		if done(n) {
			return nil
		}
		var log strings.Builder
		var cut []string
		for _, f := range files[n] {
			text, err := os.ReadFile(f)
			if err != nil {
				return err
			}
			s := b.file(string(text), func(slot, t, ra uint32) { fmt.Fprintf(&log, "%08x %08x %08x\n", slot, t, ra) })
			s, c := cutHot(s, map[bool]map[uint32]bool{false: prof.hot}[hotNever[n]], prof.native)
			cut = append(cut, c...)
			if err := os.WriteFile(f, []byte(s), 0o644); err != nil {
				return err
			}
		}
		if err := b.writeHot(filepath.Join(root, "build", "gen", n, "hot.inc"), n, cut); err != nil {
			return err
		}
		return os.WriteFile(filepath.Join(root, "build", "gen", n, "bound.txt"), []byte(log.String()), 0o644) // checked by MAD2_CHECK_BIND
	}); err != nil {
		return err
	}
	return writeHotUnit(root, names)
}
