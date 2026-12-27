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
