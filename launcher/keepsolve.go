package main

import (
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"strconv"
	"strings"
)

// keepStats: what became of a module's functions
type keepStats struct {
	funcs, bad  int
	why         map[string]int
	kept        [4]int
	saves, gone int
	calls, open int // calls after which the stack pointer is known, and not
	short       int // functions that got a short entry (short.go)
}

// solveKeep decides for all functions of a module together. pops: what a call through a place of the import table takes off the stack (-1: not
// known)
func solveKeep(fs []*keepFunc, pops func(slot uint32) int32) {
	by := map[uint32]*keepFunc{}
	for _, f := range fs {
		by[f.addr] = f
	}
	good := func(a uint32) *keepFunc {
		if f := by[a]; f != nil && f.bad == "" {
			return f
		}
		return nil
	}
	// what a function of the module takes off, also when it ends with a jump to another one
	var own func(a uint32, deep int) int32
	own = func(a uint32, deep int) int32 {
		f := good(a)
		if f == nil || f.pops == -2 || deep > 8 {
			return -1
		}
		n := f.pops
		for k := range f.items {
			if it := &f.items[k]; it.exit && !it.ret {
				v := int32(-1)
				if it.to != 0 {
					v = own(it.to, deep+1)
				} else if it.slot != 0 {
					v = pops(it.slot)
				}
				if n < 0 {
					n = v
				}
				if v < 0 || v != n {
					return n // (a jump to something unknown says nothing, and the returns are right)
				}
			}
		}
		return n
	}
	for again := true; again; { // a function that turned out to be odd says nothing about the stack of others
		again = false
		for _, f := range fs {
			if f.bad == "" {
				f.stack(func(it *keepItem) int32 {
					switch {
					case it.to != 0:
						return own(it.to, 0)
					case it.slot != 0:
						return pops(it.slot)
					}
					return -1
				}, func(a uint32) bool { return good(a) == nil })
				again = again || f.bad != ""
			}
		}
	}
	for _, f := range fs {
		if f.bad == "" {
			f.saves()
		}
	}
	for _, f := range fs {
		if f.bad != "" {
			continue
		}
		seen := map[uint32]bool{}
		for k := range f.items {
			if it := &f.items[k]; it.call && it.to != 0 && !seen[it.to] {
				seen[it.to] = true
				if g := good(it.to); g != nil {
					g.callers = append(g.callers, f)
				}
			}
		}
	}
	var todo []*keepFunc
	for _, f := range fs {
		if f.bad == "" {
			f.queued = true
			todo = append(todo, f)
		}
	}
	for len(todo) > 0 {
		f := todo[0]
		todo = todo[1:]
		f.queued = false
		n, c := f.needs, f.changes
		f.flow(good) // (both only grow)
		if f.needs != n || f.changes != c {
			for _, g := range f.callers {
				if !g.queued {
					g.queued = true
					todo = append(todo, g)
				}
			}
		}
	}
	for _, f := range fs {
		if f.bad == "" {
			f.keep = keepAll &^ f.changes &^ f.must
			f.takes = own(f.addr, 0)
			for k := range f.items { // (two ways out that differ: something is not as it looks)
				if it := &f.items[k]; f.reach[k] && it.exit && !it.ret {
					v := int32(-1)
					if it.to != 0 {
						v = own(it.to, 0)
					} else if it.slot != 0 {
						v = pops(it.slot)
					}
					if v >= 0 && v != f.takes {
						f.takes = -1
						break
					}
				}
			}
		}
	}
}

// rewrite changes the lines of a function.
func (f *keepFunc) rewrite(ls []string, look func(uint32) *keepFunc, st *keepStats) {
	for k := range f.items {
		it := &f.items[k]
		if !f.reach[k] {
			continue
		}
		s := &f.st[k]
		switch {
		case it.push != 0:
			if s.reg(it.push) != 1 {
				break
			}
			st.saves++
			if g := f.group(f.in[k].add(-4), it.push); f.keep&it.push != 0 && !f.groups[g].store {
				ls[it.line] = "    XRC_KSAVE(" + keepName(it.push) + ")"
				st.gone++
			}
		case it.pop != 0:
			if g := f.group(f.in[k], it.pop); g >= 0 && f.keep&it.pop != 0 && s.grp(g) == 1 {
				ls[it.line] = "    XRC_KREST(" + keepName(it.pop) + ")"
			}
		case it.leave:
			if g := f.group(f.frameAt, keepEBP); g >= 0 && f.keep&keepEBP != 0 && s.grp(g) == 1 {
				ls[it.line] = "    r_esp = r_ebp; XRC_KREST(ebp)"
			}
		case it.line < 0:
		case it.kind == keepCall && f.out[k].base == f.in[k].base:
			ls[it.line] = fmt.Sprintf("    XRC_KESP(0x%xu) }", f.out[k].off-f.in[k].off)
			st.calls++
		case it.kind == keepCall:
			st.open++
		}
		if it.call && it.to != 0 && f.keep != 0 { // (for the checking program: a register the callee wants is not to be spoiled)
			n := uint8(keepAll)
			if g := look(it.to); g != nil {
				if n = g.needs; g.dead {
					n = 0
				}
			}
			if n&f.keep != 0 {
				if l := ls[it.cl]; !strings.Contains(l, "x_kv_") {
					j := strings.Index(l, "XC")
					ls[it.cl] = l[:j] + fmt.Sprintf("{ enum { x_kv_ = 0x%x }; ", f.keep&^n) + l[j:] + " }"
				}
			}
		}
	}
	if f.keep == 0 {
		return
	}
	m := uint64(0x7f &^ f.keep)
	for i := f.head + 1; i < f.end; i++ {
		l := ls[i]
		for _, w := range []string{"x_sm_ = 0x", "x_fm_ = 0x"} {
			if j := strings.Index(l, w); j >= 0 {
				j += len(w)
				e := j
				for e < len(l) && (l[e] >= '0' && l[e] <= '9' || l[e] >= 'a' && l[e] <= 'f') {
					e++
				}
				v, _ := strconv.ParseUint(l[j:e], 16, 32)
				l = l[:j] + strconv.FormatUint(v&m, 16) + l[e:]
			}
		}
		ls[i] = l
	}
	ls[f.head] += fmt.Sprintf("\n    enum { x_sm_ = 0x%x, x_fm_ = 0x%x, x_kv_ = 0x%x };", m, m, f.keep)
}

// keepHead: the address of the function whose body starts at this line
func keepHead(l string) (uint32, bool) {
	switch {
	case strings.HasPrefix(l, "u32 XRC_CC xd_") && strings.HasSuffix(l, "(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {"):
		return hex32(l[14:22]), true
	case strings.HasPrefix(l, "u32 XRC_CC xs_") && strings.HasSuffix(l, "(XCtx *c, XEA_T e, u32 x_c) {"):
		return hex32(l[14:22]), true
	case strings.HasPrefix(l, "void XRC_CC xf_") && strings.HasSuffix(l, "(XCtx *c) {"):
		return hex32(l[15:23]), true
	}
	return 0, false
}

// keepModule: the translated files of one module
type keepModule struct {
	files []string
	texts [][]string
	fs    []*keepFunc
}

func readKeep(dir string, not map[uint32]bool) (*keepModule, error) {
	m := &keepModule{}
	m.files, _ = filepath.Glob(filepath.Join(dir, "*.c"))
	sort.Strings(m.files)
	m.texts = make([][]string, len(m.files))
	for n, p := range m.files {
		b, err := os.ReadFile(p)
		if err != nil {
			return nil, err
		}
		ls := strings.Split(string(b), "\n")
		m.texts[n] = ls
		for i := 0; i < len(ls); i++ {
			if a, ok := keepHead(ls[i]); ok {
				f := parseKeep(ls, i)
				f.addr, f.file = a, n
				for _, r := range f.ras {
					if not[r] && f.bad == "" { // code of the runtime that knows this call may look at the saved registers
						f.bad = "the runtime knows a call"
					}
				}
				if not[f.addr] && f.bad == "" { // a target the runtime hooks must stay on the dispatcher (launcher/bind.go)
					f.bad = "the runtime hooks this function"
				}
				i = f.end
				m.fs = append(m.fs, f)
			}
		}
	}
	return m, nil
}

// change does the work for one module. pops: what a call through a place of the import table takes off the stack (-1: not known)
func (m *keepModule) change(pops func(slot uint32) int32, want map[uint32]bool) (*keepStats, error) {
	fs, texts := m.fs, m.texts
	solveKeep(fs, pops)
	st := &keepStats{why: map[string]int{}}
	by := map[uint32]*keepFunc{}
	for _, f := range fs {
		by[f.addr] = f
	}
	for _, f := range fs {
		st.funcs++
		if f.bad != "" {
			st.bad++
			st.why[f.bad]++
			continue
		}
		for i, r := range keepBits {
			if f.keep&r != 0 {
				st.kept[i]++
			}
		}
		f.rewrite(texts[f.file], func(a uint32) *keepFunc {
			if g := by[a]; g != nil && g.bad == "" {
				return g
			}
			return nil
		}, st)
	}
	if os.Getenv("MAD2_SHORT") != "0" {
		st.short = m.shorten(want)
	}
	for n, p := range m.files {
		if err := os.WriteFile(p, []byte(strings.Join(texts[n], "\n")), 0o644); err != nil {
			return nil, err
		}
	}
	return st, nil
}

// keepResult: what the pass made of a module (for the tests)
type keepResult struct {
	st *keepStats
	fs []*keepFunc
}

// keepRegisters does it for all translated modules (name -> image file) in gen/NAME/src; done says which had it already. The C library, FMOD
// and the start-up code (bindNot) stay as they are, but tell how much their functions take off the stack. not: the numbers in the runtime's
// source (runtimeNumbers).
func keepRegisters(gen string, images map[string]string, not map[uint32]bool, done func(name string) bool, jobs int) (map[string]keepResult, error) {
	var names []string
	for n := range images {
		names = append(names, n)
	}
	sort.Strings(names)
	ms, pes := make([]*keepModule, len(names)), make([]*peImage, len(names))
	if err := parallel(min(jobs, 8), len(names), func(i int) error {
		b, err := os.ReadFile(images[names[i]])
		if err != nil {
			return err
		}
		if pes[i], err = parsePE(b); err != nil {
			return fmt.Errorf("%s: %v", names[i], err)
		}
		ms[i], err = readKeep(filepath.Join(gen, names[i], "src"), not)
		return err
	}); err != nil {
		return nil, err
	}
	pops, exps, want := map[uint32]int32{}, map[string]map[string]uint32{}, map[uint32]bool{}
	for i, n := range names {
		for _, f := range ms[i].fs {
			pops[f.addr] = f.pops
		}
		exps[strings.ToLower(filepath.Base(images[n]))] = pes[i].exports()
	}
	for i := range names { // the functions other modules call
		pes[i].imports(func(slot uint32, dll, name string) {
			if t, ok := exps[dll][name]; ok {
				want[t] = true
			}
		})
	}
	out := make([]keepResult, len(names))
	if err := parallel(min(jobs, 8), len(names), func(i int) error {
		if bindNot[names[i]] || done(names[i]) || !keepWanted(names[i]) {
			return nil
		}
		slots := map[uint32]int32{}
		pes[i].imports(func(slot uint32, dll, name string) {
			if t, ok := exps[dll][name]; ok {
				if n, ok := pops[t]; ok && n >= 0 {
					slots[slot] = n
				}
			}
		})
		st, err := ms[i].change(func(slot uint32) int32 {
			if n, ok := slots[slot]; ok {
				return n
			}
			return -1
		}, want)
		out[i] = keepResult{st, ms[i].fs}
		return err
	}); err != nil {
		return nil, err
	}
	res := map[string]keepResult{}
	for i, n := range names {
		if out[i].st != nil {
			res[n] = out[i]
		}
	}
	return res, nil
}
