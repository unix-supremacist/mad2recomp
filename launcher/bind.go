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
// copies very small functions (empty constructors, getters) into the caller. What the runtime may look at stays as it was:
// any target or return address that is written as a number anywhere in source/runtime, any function whose export name is written
// there, the calls of the widescreen window, and all of bindNot. MAD2_CHECK_BIND=<build/gen> makes the game check every bound call
// against the runtime's hooks (mad2_check_bind in linux_runtime.c): run it after adding a hook that is found in another way.

const bindVersion = "bind 3"

// modules that are never bound to: the C library and FMOD are partly answered by the runtime, AWL is the start-up code
var bindNot = map[string]bool{"msvcr80": true, "fmod": true, "AWL": true}

// The code after ViewerCommonLib's calls of getTraversalContext: native_widescreen.h acts on the calls that return into it.
const bindWideLo, bindWideHi = 0x56023200, 0x56023270

const bindTiny = 14 // a function of at most so many instructions, without calls and jumps, is copied into the caller

type bindFunc struct {
	xd   bool   // has the entry with arguments in registers
	ret  uint32 // bytes of arguments it takes from the stack
	tiny string // the text of its body, when it is copied into callers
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
		if !strings.HasPrefix(l, "void XRC_CC xf_") && !strings.HasPrefix(l, "u32 XRC_CC xd_") {
			continue
		}
		var f *bindFunc
		if m := reWrap.FindStringSubmatch(l); m != nil {
			f = get(m[1])
			f.xd, f.ret = true, hex32(m[2])
			continue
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

// bindFile rewrites the calls of one file. Every bound one is noted: slot, target, return address.
func bindFile(text string, slots map[uint32]uint32, fs map[uint32]*bindFunc, not map[uint32]bool, note func(slot, target, ra uint32)) string {
	ls := strings.Split(text, "\n")
	used := map[uint32]bool{}
	for i := 0; i+3 < len(ls); i++ {
		m := reSite.FindStringSubmatch(ls[i])
		if m == nil || ls[i+1] != "    { XEA_T x_s_ = r_esp;" {
			continue
		}
		slot := hex32(m[1])
		t, ok := slots[slot]
		r, c := reRA.FindStringSubmatch(ls[i+2]), reCall.FindStringSubmatch(ls[i+3])
		if !ok || r == nil || c == nil || not[t] || not[hex32(r[1])] || not[slot] || hex32(r[1])-bindWideLo < bindWideHi-bindWideLo {
			continue
		}
		f := fs[t]
		if f == nil {
			continue
		}
		sse, pre := c[3], "xd"
		if f.tiny != "" {
			sse, pre = "", "xi" // it does not touch the SSE registers
		}
		var call string
		if f.xd && c[2] == "" {
			// c->eax: the caller was translated for a call through the table, after which XCtx is up to date (its next SM mask says so)
			call = fmt.Sprintf("XCALL%sRDK(0x%08xu, %s_%08x, 15); c->eax = r_eax; r_esp = x_s_ + 0x%xu; }", sse, t, pre, t, f.ret)
		} else {
			if f.tiny == "" || f.xd {
				pre = "xf"
			}
			kinds := c[4]
			if kinds != "" {
				kinds = kinds[1:] + ","
			}
			if f.xd {
				sse = c[3]
			}
			call = fmt.Sprintf("XCALL%s%sDK(0x%08xu,%s %s_%08x, 15); }", c[2], sse, t, kinds, pre, t)
		}
		ls[i+3] = c[1] + call
		used[t] = true
		note(slot, t, hex32(r[1]))
	}
	if len(used) == 0 {
		return text
	}
	var ts []uint32
	for t := range used {
		ts = append(ts, t)
	}
	sort.Slice(ts, func(i, j int) bool { return ts[i] < ts[j] })
	var d strings.Builder
	d.WriteString("/* functions of other modules (launcher/bind.go) */\n")
	for _, t := range ts {
		f := fs[t]
		fmt.Fprintf(&d, "void XRC_CC xf_%08x(XCtx *c);\n", t)
		if f.xd {
			fmt.Fprintf(&d, "u32 XRC_CC xd_%08x(XCtx *c, XEA_T e, u32 x_c, u32 x_d);\n", t)
		}
		if f.tiny != "" && f.xd {
			fmt.Fprintf(&d, "static inline __attribute__((always_inline)) u32 xi_%08x(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {\n%s\n}\n", t, f.tiny)
		} else if f.tiny != "" {
			fmt.Fprintf(&d, "static inline __attribute__((always_inline)) void xi_%08x(XCtx *c) {\n%s\n}\n", t, f.tiny)
		}
	}
	return strings.Replace(strings.Join(ls, "\n"), "#include \"xrc.h\"\n", "#include \"xrc.h\"\n"+d.String(), 1)
}

// bindImports does it for the translated modules (name -> image file); done says which are bound already.
func bindImports(root string, images map[string]string, done func(name string) bool, jobs int) error {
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
	return parallel(min(jobs, 6), len(names), func(i int) error {
		n := names[i]
		if done(n) {
			return nil
		}
		slots := map[uint32]uint32{}
		pes[n].imports(func(slot uint32, dll, name string) {
			if t, ok := exps[dll][name]; ok {
				slots[slot] = t
			}
		})
		var log strings.Builder
		for _, f := range files[n] {
			b, err := os.ReadFile(f)
			if err != nil {
				return err
			}
			s := bindFile(string(b), slots, fs, not, func(slot, t, ra uint32) { fmt.Fprintf(&log, "%08x %08x %08x\n", slot, t, ra) })
			if err := os.WriteFile(f, []byte(s), 0o644); err != nil {
				return err
			}
		}
		return os.WriteFile(filepath.Join(root, "build", "gen", n, "bound.txt"), []byte(log.String()), 0o644) // checked by MAD2_CHECK_BIND
	})
}
