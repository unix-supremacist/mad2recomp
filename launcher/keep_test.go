package main

import (
	"fmt"
	"maps"
	"os"
	"path/filepath"
	"slices"
	"sort"
	"strings"
	"sync"
	"testing"
)

// KEEP_DIR=DIR: what the pass makes of translated files (they are changed), DIR/MODULE/src, with the DLLs in KEEP_DLL; KEEP_MOD=NAME[,NAME]:
// report these only; KEEP_WHY=REASON lists the functions left alone for it, KEEP_FN=ADDRESS prints one function's result.
func TestKeepDir(t *testing.T) {
	dirs := os.Getenv("KEEP_DIR")
	if dirs == "" {
		t.Skip("KEEP_DIR is not set")
	}
	images := map[string]string{}
	es, _ := os.ReadDir(dirs)
	for _, e := range es {
		if f, _ := filepath.Glob(filepath.Join(os.Getenv("KEEP_DLL"), "*.dll")); len(f) > 0 {
			for _, p := range f {
				if strings.EqualFold(strings.TrimSuffix(filepath.Base(p), ".dll"), e.Name()) {
					images[e.Name()] = p
				}
			}
		}
	}
	type cause struct {
		k  int
		to uint32
	}
	var mu sync.Mutex
	why := map[*keepFunc]*[3]cause{} // the first item that made it need, change or pass on something
	if os.Getenv("KEEP_ROOTS") != "" {
		keepTrace = func(f *keepFunc, k int, n, c, m uint8) {
			if n|c|m == 0 {
				return
			}
			mu.Lock()
			defer mu.Unlock()
			w := why[f]
			if w == nil {
				w = &[3]cause{{k: -1}, {k: -1}, {k: -1}}
				why[f] = w
			}
			for i, b := range []uint8{n, c, m} {
				if b != 0 && w[i].k < 0 {
					w[i] = cause{k, f.items[k].to}
				}
			}
		}
	}
	not, _, err := runtimeNumbers("..")
	if err != nil {
		t.Fatal(err)
	}
	res, err := keepRegisters(dirs, images, not, func(string) bool { return false }, 8)
	if err != nil {
		t.Fatal(err)
	}
	for _, d := range slices.Sorted(maps.Keys(res)) {
		st, fs := res[d].st, res[d].fs
		if m := os.Getenv("KEEP_MOD"); m != "" && !strings.Contains(","+m+",", ","+d+",") {
			continue
		}
		n := max(st.funcs-st.bad, 1)
		var needs, changes, must int
		for _, f := range fs {
			if f.bad == "" {
				if f.needs != 0 {
					needs++
				}
				if f.changes != 0 {
					changes++
				}
				if f.must != 0 {
					must++
				}
				if os.Getenv("KEEP_WHY") == "changes" && f.changes != 0 || os.Getenv("KEEP_WHY") == "needs" && f.needs != 0 {
					fmt.Printf("  %08x needs %02x changes %02x\n", f.addr, f.needs, f.changes)
				}
			} else if os.Getenv("KEEP_WHY") == f.bad {
				fmt.Printf("  %08x\n", f.addr)
			}
			if fmt.Sprintf("%08x", f.addr) == os.Getenv("KEEP_FN") {
				fmt.Printf("%08x bad %q needs %02x changes %02x must %02x keep %02x, ebp frame %v, saves %v\n", f.addr, f.bad, f.needs, f.changes, f.must, f.keep, f.frameAt, f.groups)
				for k := range f.items {
					it := &f.items[k]
					fmt.Printf("%08x   %4d %-8s in %v out %v kind %d d %d push %x pop %x rd %x wr %x to %08x slot %08x falls %v jumps %v exit %v reach %v\n", f.addr, k, it.mn, f.in[k], f.out[k], it.kind, it.d, it.push, it.pop, it.rd, it.wr, it.to, it.slot, it.falls, it.jumps, it.exit, f.reach[k])
				}
			}
		}
		fmt.Printf("%-28s %6d functions, %d left alone; keep ebx %d ebp %d esi %d edi %d %%; saves %d of %d gone; %d of %d calls with a known stack; %d need, %d change a register, %d must pass one on\n",
			d, st.funcs, st.bad, 100*st.kept[0]/n, 100*st.kept[1]/n, 100*st.kept[2]/n, 100*st.kept[3]/n, st.gone, st.saves, st.calls, st.calls+st.open, needs, changes, must)
		var ws []string
		for k, v := range st.why {
			ws = append(ws, fmt.Sprintf("%6d %s", v, k))
		}
		sort.Sort(sort.Reverse(sort.StringSlice(ws)))
		fmt.Println("      " + strings.Join(ws, ","))
		if keepTrace != nil {
			by := map[uint32]*keepFunc{}
			for _, f := range fs {
				by[f.addr] = f
			}
			for i, name := range []string{"needs", "changes"} {
				roots := map[string]int{}
				for _, f := range fs {
					g, n := f, 0
					for why[g] != nil && why[g][i].k >= 0 && n < 50 {
						c := why[g][i]
						h := by[c.to]
						if c.to == 0 || h == nil || h.bad != "" || why[h] == nil || why[h][i].k < 0 {
							what := fmt.Sprintf("%08x itself, item %d %s", g.addr, c.k, g.items[c.k].mn)
							if c.to != 0 && h == nil {
								what = fmt.Sprintf("%08x (no function)", c.to)
							} else if c.to != 0 && h.bad != "" {
								what = fmt.Sprintf("%08x (%s)", c.to, h.bad)
							}
							roots[what]++
							break
						}
						g, n = h, n+1
					}
				}
				ks := slices.SortedFunc(maps.Keys(roots), func(a, b string) int { return roots[b] - roots[a] })
				fmt.Printf("      %s: %d roots:", name, len(ks))
				for _, k := range ks[:min(len(ks), 14)] {
					fmt.Printf(" %d %s;", roots[k], k)
				}
				fmt.Println()
			}
		}
	}
}

// keepText writes a function as the translator does, from a few instructions of the original: push/pop REG, "mov A, B" (registers), "load A, B+N"
// (also from the stack), "store B+N, A", "jz LABEL", "LABEL:", "call ADDRESS TAKEN" (this module), "import SLOT" and "ret N".
func keepText(addr uint32, code ...string) string {
	var b strings.Builder
	fmt.Fprintf(&b, "/* ---- %08x ---- */\nvoid XRC_CC xf_%08x(XCtx *c) {\n    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;\n", addr, addr)
	b.WriteString("    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;\n    XRC_LOCALS\n    XRC_PROLOGUE\n")
	fmt.Fprintf(&b, "    XRC_FN_ENTER(0x%08xu)\n", addr)
	at := func(s string) string {
		r, n, _ := strings.Cut(s, "+")
		return fmt.Sprintf("{ XEA_T _ea = (XEA_T)(r_%s) + 0x%su;", r, n)
	}
	for i, l := range code {
		pc := addr + uint32(i)*4
		if s, ok := strings.CutSuffix(l, ":"); ok {
			fmt.Fprintf(&b, "L_%s:\n", s)
			continue
		}
		op, rest, _ := strings.Cut(l, " ")
		x, y, _ := strings.Cut(rest, ", ")
		note := map[string]string{"load": "mov mov.d " + x + ", [" + y + "]", "store": "mov mov.d [" + x + "], " + y, "jz": "je je +0x1", "import": "call call.d [" + rest + "]", "call": "call call -0x1"}[op]
		if note == "" {
			note = op + " " + l
		}
		fmt.Fprintf(&b, "    /* %08x %s */\n", pc, note)
		switch op {
		case "push":
			fmt.Fprintf(&b, "    r_esp -= 4; MX32(r_esp) = (r_%s);\n", x)
		case "pop":
			fmt.Fprintf(&b, "    { u32 _v = MX32(r_esp); r_esp += 4; r_%s = (_v); }\n", x)
		case "mov":
			fmt.Fprintf(&b, "    r_%s = (r_%s);\n", x, y)
		case "load":
			fmt.Fprintf(&b, "    %s\n    r_%s = (MX32(_ea));\n    }\n", at(y), x)
		case "store":
			fmt.Fprintf(&b, "    %s\n    MX32(_ea) = (r_%s);\n    }\n", at(x), y)
		case "jz":
			fmt.Fprintf(&b, "    if (((u32)cc_r == 0)) goto L_%s;\n", x)
		case "call":
			to, n, _ := strings.Cut(rest, " ")
			fmt.Fprintf(&b, "    { XEA_T x_s_ = r_esp;\n    x_ra_ = 0x%08xu;\n    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XCALLDK(0x%su, xf_%s, 15); }\n    r_esp = x_s_ + 0x%su; }\n", pc+4, to, to, n)
		case "import":
			fmt.Fprintf(&b, "    { u32 _ea = (0x%su);\n    { XEA_T x_s_ = r_esp;\n    x_ra_ = 0x%08xu;\n    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XCALL(M32(_ea)); }\n    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x%08xu; }\n    }\n", x, pc+4, pc+4)
		case "ret":
			fmt.Fprintf(&b, "    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(%s); }\n", x)
		}
	}
	b.WriteString("}\n\n")
	return b.String()
}

// What the pass does with small functions: which registers it leaves in XCtx, and what a call still hands over.
func TestKeepSmall(t *testing.T) {
	const saver, uses, changes, slot = "10001000", "10002000", "10003000", "10009000"
	common := keepText(0x10001000, "push esi", "push edi", "mov esi, ecx", "mov edi, edx", "import "+slot, "load eax, esi+10", "pop edi", "pop esi", "ret 0") + // a normal function
		keepText(0x10002000, "mov eax, esi", "ret 0") + // wants esi from its caller
		keepText(0x10003000, "mov edi, eax", "ret 0") // changes edi for good
	for _, c := range []struct {
		name string
		code []string
		want []string // each must be there
		not  []string // none may be
	}{
		{"saved and given back", []string{"push esi", "mov esi, ecx", "import " + slot, "mov eax, esi", "pop esi", "ret 0"},
			[]string{"XRC_KSAVE(esi)", "XRC_KREST(esi)", "x_sm_ = 0x7, x_fm_ = 0x7 }; XCALL("}, nil},
		{"calls one that does the same", []string{"push esi", "mov esi, ecx", "call " + saver + " 0", "mov eax, esi", "pop esi", "ret 0"},
			[]string{"XRC_KSAVE(esi)", "XRC_KREST(esi)", "x_sm_ = 0x7, x_fm_ = 0x7 }; XCALLSDK(0x10001000u, xs_10001000, 0x0, 15)"}, nil},
		{"a hidden argument", []string{"push esi", "mov esi, ecx", "call " + uses + " 0", "pop esi", "ret 0"},
			[]string{"XCALLSDK(0x10002000u, xs_10002000, 0x0, 15)"}, []string{"XRC_KSAVE(esi)", "x_sm_ = 0x7, x_fm_ = 0x7 }; XCALL"}},
		{"a called function changes it for good", []string{"push edi", "mov edi, ecx", "call " + changes + " 0", "mov eax, edi", "pop edi", "ret 0"},
			nil, []string{"XRC_KSAVE(edi)"}},
		{"the saved value is looked at", []string{"push esi", "mov esi, ecx", "load eax, esp+0", "pop esi", "ret 0"},
			nil, []string{"XRC_KSAVE(esi)"}},
		{"the saved value is replaced", []string{"push esi", "mov esi, ecx", "store esp+0, eax", "pop esi", "ret 0"},
			nil, []string{"XRC_KSAVE(esi)", "XRC_KREST(esi)"}},
		{"only one way gives it back", []string{"push esi", "mov esi, ecx", "jz a", "pop esi", "ret 0", "a:", "pop ecx", "ret 0"},
			nil, []string{"XRC_KSAVE(esi)"}},
		{"both ways give it back", []string{"push esi", "mov esi, ecx", "jz a", "pop esi", "ret 0", "a:", "mov eax, esi", "pop esi", "ret 0"},
			[]string{"XRC_KSAVE(esi)", "XRC_KREST(esi)"}, nil},
		{"given back into another register", []string{"push esi", "push edi", "mov esi, ecx", "mov edi, ecx", "pop esi", "pop edi", "ret 0"},
			nil, []string{"XRC_KSAVE(esi)", "XRC_KSAVE(edi)"}},
	} {
		dir := t.TempDir()
		if err := os.WriteFile(filepath.Join(dir, "page_1000.c"), []byte("#include \"xrc.h\"\n"+common+keepText(0x10004000, c.code...)), 0o644); err != nil {
			t.Fatal(err)
		}
		m, err := readKeep(dir, nil)
		if err != nil {
			t.Fatal(err)
		}
		if _, err := m.change(func(uint32) int32 { return 0 }, map[uint32]bool{}); err != nil {
			t.Fatal(err)
		}
		b, _ := os.ReadFile(filepath.Join(dir, "page_1000.c"))
		if s := string(b); strings.Contains(s, "XCALLSDK(0x10001000u") { // the function that is called got a short entry, the one that is not kept the long one
			for _, w := range []string{"void XRC_CC xf_10001000(XCtx *c) XRC_SWRAP(10001000, 0x0u)\nu32 XRC_CC xs_10001000(XCtx *c, XEA_T e, u32 x_c) {\n", "r_ecx = x_c, r_edx = c->edx", "XEA_T r_esp = e, r_ebp",
				"    XRC_PROLOGUE_D\n", "XRC_RETURN_S(0)", "void XRC_CC xf_10004000(XCtx *c) {\n"} {
				if !strings.Contains(s, w) {
					t.Errorf("%s: no %q in the file", c.name, w)
				}
			}
		}
		_, text, _ := strings.Cut(string(b), "/* ---- 10004000 ---- */")
		for _, f := range m.fs {
			if f.bad != "" {
				t.Errorf("%s: %08x not understood: %s", c.name, f.addr, f.bad)
			}
		}
		for _, w := range c.want {
			if !strings.Contains(text, w) {
				t.Errorf("%s: no %q in\n%s", c.name, w, text)
			}
		}
		for _, w := range c.not {
			if strings.Contains(text, w) {
				t.Errorf("%s: %q in\n%s", c.name, w, text)
			}
		}
	}
}
