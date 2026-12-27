package main

import (
	"bytes"
	"context"
	"fmt"
	"hash/crc32"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
)

// What a picture spends its time on is known beforehand: source/profile holds the result of runs in many levels (tools/perf/profile.py makes it).
//
//   - hot.txt: the functions that run in every picture. There are more than 100000 calls a picture, nearly all of them to a few hundred functions,
//     and those are spread over the 180 files the engine's 30 libraries become; the compiler only inlines within a file. So these functions
//     move out of their files: every module's into build/gen/MODULE/hot.inc, and build/gen/hot/hot.c includes them all. It is compiled with
//     -O2, and as one file the hot functions also end up side by side in the program.
//   - calls.txt: calls through a register or a table of functions, and where they go: "RETURN-ADDRESS TARGET [TARGET]". bind.go puts a comparison
//     with that target before the call and calls it directly when it is the one.
//
//   - mad2.profdata: the compiler's own counts for the hot file and the runtime (which way the branches go, what is worth copying into its
//     caller). It fits a function as long as its text is the same; a compiler that does not know the format goes without.
//
// For the build: MAD2_PROFILE=0: without all this. MAD2_PROFILE=count: a program that writes the counts for the lists
// (source/runtime/native_count.h). MAD2_PROFILE=record:LIBRARY: one that writes the compiler's (clang's libclang_rt.profile for 32-bit x86).

const hotVersion = "hot 4"

type profile struct {
	hot    map[uint32]bool
	usual  map[uint32][]uint32
	native map[uint32]bool // functions of the hot file with a hand-written version (source/runtime/native_hot.h)
	text   string
}

var reNative = regexp.MustCompile(`\bxn_([0-9a-f]{8})\(XCtx`)

// hotNever: libraries that stay as they are. fmod mixes the sound, on a thread of its own.
var hotNever = map[string]bool{"fmod": true}

func profileMode() string { return os.Getenv("MAD2_PROFILE") }

// profileFlags: what the compiler gets for the hot file and the runtime.
func profileFlags(root string, cc []string) []string {
	name := []string{"-mllvm", "-static-func-full-module-prefix=false"} // a function that is not visible outside has its file's name in front: not with this folder
	if strings.HasPrefix(profileMode(), "record:") {
		return append([]string{"-fprofile-generate"}, name...)
	}
	data := filepath.Join(root, "source", "profile", "mad2.profdata")
	text, err := os.ReadFile(data)
	if profileMode() != "" || err != nil {
		return nil
	}
	dir, err := os.MkdirTemp("", "mad2-prof")
	if err != nil {
		return nil
	}
	defer os.RemoveAll(dir)
	c := filepath.Join(dir, "t.c")
	use := append([]string{"-fprofile-use=" + data}, name...)
	if os.WriteFile(c, []byte("int main(void) { return 0; }\n"), 0o644) != nil ||
		toolCommand(context.Background(), cc[0], append(append(append([]string{}, cc[1:]...), use...), "-w", "-O2", "-c", c, "-o", filepath.Join(dir, "t.o"))...).Run() != nil {
		return nil
	}
	return append(use, fmt.Sprintf("-DMAD2_PROFDATA=0x%08x", crc32.ChecksumIEEE(text))) // (another profile, another command: compiled again)
}

// profileLink: the library that writes the compiler's counts
func profileLink() []string {
	if mode, lib, _ := strings.Cut(profileMode(), ":"); mode == "record" {
		return []string{"-Wl,-u,__llvm_profile_runtime", lib}
	}
	return nil
}

func readProfile(root string) (p profile, err error) {
	p = profile{map[uint32]bool{}, map[uint32][]uint32{}, map[uint32]bool{}, ""}
	if m := profileMode(); m == "0" || m == "count" {
		return p, nil
	}
	for _, n := range []string{"hot.txt", "calls.txt"} {
		f := filepath.Join(root, "source", "profile", n)
		b, err := os.ReadFile(f)
		if os.IsNotExist(err) {
			continue
		} else if err != nil {
			return p, err
		}
		p.text += string(b)
		for _, l := range strings.Split(string(b), "\n") {
			l, _, _ = strings.Cut(l, "#")
			var as []uint32
			for _, w := range strings.Fields(l) {
				a := hex32(w)
				if a == 0 {
					return p, fmt.Errorf("%s: %q is no address", f, w)
				}
				as = append(as, a)
			}
			switch {
			case len(as) == 0:
			case n == "hot.txt":
				p.hot[as[0]] = true
			default:
				p.usual[as[0]] = as[1:]
			}
		}
	}
	b, err := os.ReadFile(filepath.Join(root, "source", "runtime", "native_hot.h"))
	if err != nil && !os.IsNotExist(err) {
		return p, err
	}
	for _, m := range reNative.FindAllStringSubmatch(string(b), -1) {
		p.native[hex32(m[1])] = true
		p.text += m[0]
	}
	return p, nil
}

const hotMark = "/* ---- " // .. ADDRESS ---- */: XRC writes it before every function

var reName = regexp.MustCompile(`\bx([fdsi])_([0-9a-f]{8})\b`)

// cutHot takes the functions of the list out of the text of a file (behind binder.file).
func cutHot(text string, hot, native map[uint32]bool) (rest string, cut []string) {
	if len(hot) == 0 {
		return text, nil
	}
	var b strings.Builder
	parts := strings.Split(text, "\n"+hotMark)
	b.WriteString(parts[0])
	for _, p := range parts[1:] {
		if len(p) > 8 && hot[hex32(p[:8])] {
			if a := p[:8]; native[hex32(a)] {
				p = strings.Replace(p, "\nu32 XRC_CC xd_"+a+"(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {\n", "\n#ifdef MAD2_HOT_NATIVE\nstatic u32 XRC_CC xt_"+a+
					"(XCtx *c, XEA_T e, u32 x_c, u32 x_d);\nu32 XRC_CC xd_"+a+"(XCtx *c, XEA_T e, u32 x_c, u32 x_d) HOT_NATIVE("+a+")\nstatic u32 XRC_CC xt_"+a+
					"(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {\n#else\nu32 XRC_CC xd_"+a+"(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {\n#endif\n", 1)
			}
			cut = append(cut, hotMark+p+"\n")
			continue
		}
		b.WriteString("\n" + hotMark + p)
	}
	return b.String() + "\n", cut
}

// writeHot writes a module's hot.inc: what its functions call, and the functions.
func (b *binder) writeHot(path, name string, cut []string) error {
	if len(cut) == 0 {
		if err := os.Remove(path); err != nil && !os.IsNotExist(err) {
			return err
		}
		return nil
	}
	seen := map[string]bool{}
	var names []string
	for _, p := range cut {
		for _, m := range reName.FindAllString(p, -1) {
			if !seen[m] {
				seen[m] = true
				names = append(names, m)
			}
		}
	}
	sort.Strings(names)
	var d strings.Builder
	fmt.Fprintf(&d, "/* %s: functions that run all the time (launcher/hot.go) */\n", name)
	for _, n := range names {
		switch t := hex32(n[3:]); n[1] {
		case 'f':
			fmt.Fprintf(&d, "void XRC_CC %s(XCtx *c);\n", n)
		case 'd':
			fmt.Fprintf(&d, "u32 XRC_CC %s(XCtx *c, XEA_T e, u32 x_c, u32 x_d);\n", n)
		case 's':
			fmt.Fprintf(&d, "u32 XRC_CC %s(XCtx *c, XEA_T e, u32 x_c);\n", n)
		case 'i': // the text of a very small one, once for all modules
			f := b.fs[t]
			if f == nil || f.tiny == "" {
				return fmt.Errorf("%s: no text for %s", path, n)
			}
			fmt.Fprintf(&d, "#ifndef HOT_%08x\n#define HOT_%08x\n", t, t)
			f.declare(&d, t)
			d.WriteString("#endif\n")
		}
	}
	return os.WriteFile(path, []byte(d.String()+"\n"+strings.Join(cut, "\n")), 0o644)
}

// writeHotUnit writes the file that includes them. Without any there is none.
func writeHotUnit(root string, names []string) error {
	var d strings.Builder
	for _, n := range names {
		if _, err := os.Stat(filepath.Join(root, "build", "gen", n, "hot.inc")); err == nil {
			fmt.Fprintf(&d, "#include \"../%s/hot.inc\"\n", n)
		}
	}
	p := hotUnit(root)
	if d.Len() == 0 {
		if err := os.Remove(p); err != nil && !os.IsNotExist(err) {
			return err
		}
		return nil
	}
	text := []byte("/* the functions that run all the time (launcher/hot.go) */\n#define XRC_PAGE 1\n#include \"xrc.h\"\n#include \"native_hot.h\"\n" + d.String())
	if old, err := os.ReadFile(p); err == nil && bytes.Equal(old, text) {
		return nil
	}
	if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
		return err
	}
	return os.WriteFile(p, text, 0o644)
}

func hotUnit(root string) string { return filepath.Join(root, "build", "gen", "hot", "hot.c") }

// hotSize: bytes of what hotUnit includes
func hotSize(root string, names []string) (n int64) {
	for _, m := range names {
		if st, err := os.Stat(filepath.Join(root, "build", "gen", m, "hot.inc")); err == nil {
			n += st.Size()
		}
	}
	return n
}
