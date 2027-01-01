package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io/fs"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"sort"
	"strings"
	"sync"

	"mad2launcher/iga"
)

// The recomp is made on the player's computer from the player's own copy of the game:
//
//  1. the engine DLLs are read from the game folder, checked and moved to their fixed addresses -> input/recomp-retail/
//  2. source/XRC/xrc translates their machine code to C, with the function lists in source/maps   -> build/gen/
//  3. clang compiles that, the game's start program (source/demo-exe) and the runtime            -> bin/mad2-retail
//
// The game itself is not changed. A second build only redoes what changed.

type dllModule struct {
	File string            `json:"file"`
	Base uint32            `json:"base"`
	Sums map[string]string `json:"sums"`
}

type dllManifest struct {
	About   string               `json:"about"`
	Modules map[string]dllModule `json:"modules"`
}

// These three differ between the demo and the full game: own function lists, translated without inlining.
var retailModules = map[string]bool{"AWL": true, "ScriptInfoLib": true, "ViewerCommonLib": true}

// These need the declarations of overrides/mad2-demo; everything else uses overrides/mad2-retail.
var demoConfigModules = map[string]bool{"fmod": true, "SoundRTLib": true}

type buildTarget struct {
	flags   []string // for compiling and linking: where the compiler that comes along has the system files
	windows bool
	x64     bool     // the 64-bit Windows program
	android string   // the phone's processor (arm64-v8a, x86_64); "" = a PC program
	cc      string   // clang
	link    []string // command that links, before the objects
	out     string
	obj     string
}

type buildError struct{ msg string }

func (e buildError) Error() string { return e.msg }

// errNoTools: the compiler (or its 32-bit library) is not on this computer.
type errNoTools struct{ msg string }

func (e errNoTools) Error() string { return e.msg }

// The kinds of PC program. The two Windows ones need DLLs of the same names, so each has a folder of its own.
const (
	pcLinux = "linux"
	pcWin32 = "win32"
	pcWin64 = "win64"
)

// use64 is the setting Renderer of the Windows launcher: the 64-bit program.
var use64 bool

// thisPC is the kind of program that is made and started here.
func thisPC() string {
	switch {
	case runtime.GOOS != "windows":
		return pcLinux
	case use64:
		return pcWin64
	}
	return pcWin32
}

func recompPath(root, pc string) string {
	switch pc {
	case pcWin32:
		return filepath.Join(root, "bin", "mad2-retail.exe")
	case pcWin64:
		return filepath.Join(root, "bin64", "mad2-retail.exe")
	}
	return filepath.Join(root, "bin", "mad2-retail")
}

func recompBuilt(root string) bool {
	st, err := os.Stat(recompPath(root, thisPC()))
	return err == nil && st.Size() > 0
}

// canBuild: the tree has the sources (a playtest package has only the finished program).
func canBuild(root string) bool {
	_, err := os.Stat(filepath.Join(root, "source", "metadata", "dlls.json"))
	return err == nil
}

// ---- PE files -----------------------------------------------------------------

type peSection struct {
	name                    string
	va, size, raw, rawBytes uint32
}

type peImage struct {
	b        []byte
	opt      int // file offset of the optional header
	base     uint32
	relocVA  uint32
	relocLen uint32
	sections []peSection
}

func parsePE(b []byte) (*peImage, error) {
	u16 := binary.LittleEndian.Uint16
	u32 := binary.LittleEndian.Uint32
	bad := errors.New("not a 32-bit Windows program file")
	if len(b) < 0x40 || string(b[:2]) != "MZ" {
		return nil, bad
	}
	pe := int(u32(b[0x3c:]))
	if pe < 0 || pe+24+224 > len(b) || string(b[pe:pe+4]) != "PE\x00\x00" || u16(b[pe+24:]) != 0x10b {
		return nil, bad
	}
	p := &peImage{b: b, opt: pe + 24}
	p.base, p.relocVA, p.relocLen = u32(b[p.opt+28:]), u32(b[p.opt+96+5*8:]), u32(b[p.opt+100+5*8:])
	at := p.opt + int(u16(b[pe+20:]))
	for i := 0; i < int(u16(b[pe+6:])); i, at = i+1, at+40 {
		if at+40 > len(b) {
			return nil, bad
		}
		s := peSection{name: strings.TrimRight(string(b[at:at+8]), "\x00"), size: u32(b[at+8:]), va: u32(b[at+12:]), rawBytes: u32(b[at+16:]), raw: u32(b[at+20:])}
		if uint64(s.raw)+uint64(s.rawBytes) > uint64(len(b)) {
			return nil, bad
		}
		p.sections = append(p.sections, s)
	}
	return p, nil
}

func (p *peImage) offset(va uint32) (int, bool) {
	for _, s := range p.sections {
		if va >= s.va && va-s.va < s.rawBytes {
			return int(s.raw + va - s.va), true
		}
	}
	return 0, false
}

// rebase moves the image to another address: all DLLs want 0x10000000, the recomp gives each its own place.
func (p *peImage) rebase(to uint32) error {
	u16 := binary.LittleEndian.Uint16
	u32 := binary.LittleEndian.Uint32
	put := binary.LittleEndian.PutUint32
	delta := to - p.base
	if delta == 0 {
		return nil
	}
	pos, ok := p.offset(p.relocVA)
	if !ok || p.relocLen == 0 || pos+int(p.relocLen) > len(p.b) {
		return errors.New("has no relocations")
	}
	for end := pos + int(p.relocLen); pos+8 <= end; {
		page, block := u32(p.b[pos:]), int(u32(p.b[pos+4:]))
		if block < 8 || pos+block > end {
			break
		}
		for q := pos + 8; q+2 <= pos+block; q += 2 {
			e := u16(p.b[q:])
			switch e >> 12 {
			case 0:
			case 3:
				at, ok := p.offset(page + uint32(e&0xfff))
				if !ok || at+4 > len(p.b) {
					return errors.New("has a relocation outside the file")
				}
				put(p.b[at:], u32(p.b[at:])+delta)
			default:
				return fmt.Errorf("has relocations of a kind (%d) this build does not know", e>>12)
			}
		}
		pos += block
	}
	put(p.b[p.opt+28:], to)
	put(p.b[p.opt+64:], 0) // checksum: not used
	p.base = to
	return nil
}

// sums are the checksums of code and data. Build dates, debug ids and signatures differ between pressings and do not matter.
func (p *peImage) sums() map[string]string {
	m := map[string]string{}
	for _, s := range p.sections {
		if s.name == ".text" || s.name == ".data" {
			h := sha256.Sum256(p.b[s.raw : s.raw+s.rawBytes])
			m[s.name] = hex.EncodeToString(h[:16])
		}
	}
	return m
}

// ---- steps ----------------------------------------------------------------------

func readManifest(root string) (dllManifest, error) {
	var m dllManifest
	b, err := os.ReadFile(filepath.Join(root, "source", "metadata", "dlls.json"))
	if err == nil {
		err = json.Unmarshal(b, &m)
	}
	return m, err
}

// findDLLs maps the lower-case name of every DLL of the game to its path (the game keeps them in several folders).
func findDLLs(game string) map[string]string {
	out := map[string]string{}
	_ = filepath.WalkDir(game, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return nil
		}
		n := strings.ToLower(d.Name())
		if d.IsDir() {
			if p != game && (n == "content" || n == "docs" || strings.HasPrefix(n, "saves")) {
				return filepath.SkipDir
			}
			return nil
		}
		if strings.HasSuffix(n, ".dll") && out[n] == "" {
			out[n] = p
		}
		return nil
	})
	return out
}

func writeIfChanged(path string, b []byte) error {
	if old, err := os.ReadFile(path); err == nil && bytes.Equal(old, b) {
		return nil
	}
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return err
	}
	return os.WriteFile(path, b, 0o644)
}

// prepareImages reads, checks and moves the DLLs. It returns the image the translator reads for every module.
func prepareImages(root, game string, man dllManifest) (map[string]string, error) {
	dlls, out := findDLLs(game), map[string]string{}
	var bad []string
	for name, m := range man.Modules {
		dst := filepath.Join(root, "input", "recomp-retail", m.File)
		if name == "msvcr80" { // Wine's free C library, already at its address
			b, err := os.ReadFile(filepath.Join(root, "source", "third_party", "wine", "msvcr80.dll"))
			if err == nil {
				err = writeIfChanged(dst, b)
			}
			if err != nil {
				return nil, err
			}
			out[name] = dst
			continue
		}
		src := dlls[strings.ToLower(m.File)]
		if src == "" {
			bad = append(bad, m.File+" is missing")
			continue
		}
		b, err := os.ReadFile(src)
		if err != nil {
			return nil, err
		}
		p, err := parsePE(b)
		if err == nil {
			err = p.rebase(m.Base)
		}
		if err != nil {
			bad = append(bad, m.File+" "+err.Error())
			continue
		}
		same := len(m.Sums) > 0
		for k, v := range m.Sums {
			same = same && p.sums()[k] == v
		}
		if !same {
			bad = append(bad, m.File+" is not the version this build knows")
			continue
		}
		if err := writeIfChanged(dst, p.b); err != nil {
			return nil, err
		}
		out[name] = dst
		if name == "fmod" {
			out[name] = filepath.Join(root, "build", "images", "fmod.dll")
			if err := patchBytes(p.b, filepath.Join(root, "source", "patches", "fmod.txt")); err != nil {
				return nil, err
			}
			if err := writeIfChanged(out[name], p.b); err != nil {
				return nil, err
			}
		}
	}
	if len(bad) > 0 {
		sort.Strings(bad)
		n := len(bad)
		if n > 4 {
			bad = append(bad[:4], fmt.Sprintf("and %d more", n-4))
		}
		return nil, buildError{"this is not the international (English) PC version of the full game: " + strings.Join(bad, ", ")}
	}
	return out, nil
}

// patchBytes applies a list of "offset old new" lines.
func patchBytes(b []byte, list string) error {
	txt, err := os.ReadFile(list)
	if err != nil {
		return err
	}
	for _, l := range strings.Split(string(txt), "\n") {
		if l = strings.TrimSpace(l); l == "" || l[0] == '#' {
			continue
		}
		var at int
		var olds, news string
		if _, err := fmt.Sscanf(l, "%x %s %s", &at, &olds, &news); err != nil {
			return fmt.Errorf("%s: %q: %v", list, l, err)
		}
		o, e1 := hex.DecodeString(olds)
		n, e2 := hex.DecodeString(news)
		if e1 != nil || e2 != nil || len(o) != len(n) || at < 0 || at+len(o) > len(b) || !bytes.Equal(b[at:at+len(o)], o) {
			return fmt.Errorf("%s: the bytes at %x are not the expected ones", list, at)
		}
		copy(b[at:], n)
	}
	return nil
}

func xrcPath(root string) string {
	n := "xrc"
	if runtime.GOOS == "windows" {
		n = "xrc.exe"
	}
	return filepath.Join(root, "source", "XRC", n)
}

// translateModule turns one DLL into C, unless its inputs are the same as last time.
// world stands for all inputs of all modules (bind.go joins them): one change translates everything again.
func translateModule(ctx context.Context, root, name, image, world string) (key string, err error) {
	src := filepath.Join(root, "source")
	list := filepath.Join(src, "maps", "ghidra-merged-demo", name, "function_map.csv")
	cfg := "mad2-retail"
	env := append(os.Environ(), "XRC_NO_COPYRUN=1", "XRC_XMASK=0")
	if retailModules[name] {
		list = filepath.Join(src, "maps", "retail-fixed", name+".csv")
		env = append(env, "XRC_INLINE=0")
	}
	if demoConfigModules[name] {
		cfg = "mad2-demo"
	}
	h := sha256.New()
	fmt.Fprintln(h, "translate 1", name, cfg, world)
	inputs := []string{image, list, xrcPath(root), filepath.Join(src, "overrides", cfg, "xrc.cfg"), filepath.Join(src, "overrides", cfg, "overrides.tsv")}
	edits, _ := filepath.Glob(filepath.Join(src, "patches", name+".*.edit"))
	for _, f := range append(inputs, edits...) {
		b, err := os.ReadFile(f)
		if err != nil {
			return "", err
		}
		h.Write(b)
	}
	key = hex.EncodeToString(h.Sum(nil))
	out := filepath.Join(root, "build", "gen", name)
	if world == "" || stamped(root, name, key) {
		return key, nil
	}
	if err := os.RemoveAll(out); err != nil {
		return "", err
	}
	b, err := os.ReadFile(list)
	if err == nil {
		err = writeIfChanged(filepath.Join(out, "data", "function_map.csv"), b)
	}
	if err != nil {
		return "", err
	}
	cmd := toolCommand(ctx, xrcPath(root), "--exe", image, "--data", filepath.Join(out, "data"), "--override", cfg, "--all",
		"--out", filepath.Join(out, "src"), "--table", filepath.Join(out, "xrc_table.c"), "--report", filepath.Join(out, "report.tsv"))
	cmd.Dir, cmd.Env = src, env
	if msg, err := cmd.CombinedOutput(); err != nil {
		return "", fmt.Errorf("translating %s: %v\n%s", name, err, tail(msg, 1500))
	}
	for _, e := range edits {
		if err := applyEdit(e, filepath.Join(out, "src")); err != nil {
			return "", err
		}
	}
	return key, nil // the stamp is written when the calls are bound too
}

func stamped(root, name, key string) bool {
	b, err := os.ReadFile(filepath.Join(root, "build", "gen", name, "stamp"))
	return err == nil && string(b) == key
}

// translate makes the C of all modules.
func translate(ctx context.Context, root string, names []string, images map[string]string, jobs int, check func() error) error {
	not, hooked, err := runtimeNumbers(root)
	if err != nil {
		return err
	}
	var ns []int
	for n := range not {
		ns = append(ns, int(n))
	}
	sort.Ints(ns)
	h := sha256.New()
	fmt.Fprintln(h, bindVersion, bindTiny, ns, hooked)
	fmt.Fprintln(h, keepVersion, keepMode(), shortVersion, os.Getenv("MAD2_SHORT"))
	prof, err := readProfile(root)
	if err != nil {
		return err
	}
	fmt.Fprintln(h, hotVersion, prof.text)
	for _, n := range names {
		k, err := translateModule(ctx, root, n, images[n], "")
		if err != nil {
			return err
		}
		fmt.Fprintln(h, k)
	}
	world := hex.EncodeToString(h.Sum(nil))
	keys := make([]string, len(names))
	if err := parallel(min(jobs, 6), len(names), func(i int) error {
		if err := check(); err != nil {
			return err
		}
		k, err := translateModule(ctx, root, names[i], images[names[i]], world)
		keys[i] = k
		return err
	}); err != nil {
		return err
	}
	old := map[string]bool{}
	for i, n := range names {
		if stamped(root, n, keys[i]) {
			old[n] = true
		}
	}
	if len(old) == len(names) {
		return nil
	}
	if _, err := keepRegisters(filepath.Join(root, "build", "gen"), images, not, func(n string) bool { return old[n] }, jobs); err != nil {
		return err
	}
	if err := bindImports(root, images, prof, func(n string) bool { return old[n] }, jobs); err != nil {
		return err
	}
	for i, n := range names {
		if err := os.WriteFile(filepath.Join(root, "build", "gen", n, "stamp"), []byte(keys[i]), 0o644); err != nil {
			return err
		}
	}
	return nil
}

// applyEdit changes one place of the generated C. The file: comment lines (#), "file NAME", then the old text after a line
// "<<<<", the new text after "====", ended by ">>>>". The old text must be there exactly once.
func applyEdit(edit, dir string) error {
	b, err := os.ReadFile(edit)
	if err != nil {
		return err
	}
	s := strings.ReplaceAll(string(b), "\r\n", "\n")
	head, rest, ok1 := strings.Cut(s, "\n<<<<\n")
	old, rest, ok2 := strings.Cut(rest, "====\n")
	repl, _, ok3 := strings.Cut(rest, ">>>>")
	file := ""
	for _, l := range strings.Split(head, "\n") {
		if f, ok := strings.CutPrefix(l, "file "); ok {
			file = filepath.Join(dir, strings.TrimSpace(f))
		}
	}
	if !ok1 || !ok2 || !ok3 || file == "" {
		return fmt.Errorf("%s: cannot read this edit", edit)
	}
	c, err := os.ReadFile(file)
	if err != nil {
		return err
	}
	if n := strings.Count(string(c), old); n != 1 {
		return fmt.Errorf("%s: expected the place once, found it %d times", edit, n)
	}
	return os.WriteFile(file, []byte(strings.Replace(string(c), old, repl, 1)), 0o644)
}

func tail(b []byte, n int) string {
	if len(b) > n {
		b = b[len(b)-n:]
	}
	return strings.TrimSpace(string(b))
}

// ---- compiling ------------------------------------------------------------------

type unit struct {
	src, obj string
	cmd      []string
	size     int64
}

// fresh: the object is newer than everything it was made from and the command is the same.
func (u unit) fresh() bool {
	st, err := os.Stat(u.obj)
	if err != nil {
		return false
	}
	if b, err := os.ReadFile(u.obj + ".cmd"); err != nil || string(b) != strings.Join(u.cmd, "\n") {
		return false
	}
	b, err := os.ReadFile(u.obj + ".d")
	if err != nil {
		return false
	}
	s := strings.ReplaceAll(strings.ReplaceAll(string(b), "\\\r\n", " "), "\\\n", " ")
	i := strings.Index(s, ".o:")
	if i < 0 {
		return false
	}
	for _, f := range strings.Fields(strings.ReplaceAll(s[i+3:], "\\ ", "\x00")) {
		ds, err := os.Stat(strings.ReplaceAll(f, "\x00", " "))
		if err != nil || ds.ModTime().After(st.ModTime()) {
			return false
		}
	}
	return true
}

// toolCommand is a program that works in the background (compiler, translator): no console window of its own on Windows.
func toolCommand(ctx context.Context, name string, args ...string) *exec.Cmd {
	cmd := exec.CommandContext(ctx, name, args...)
	hideConsole(cmd)
	return cmd
}

func firstTool(names ...string) string {
	for _, n := range names {
		if n == "" {
			continue
		}
		if p, err := exec.LookPath(n); err == nil {
			return p
		}
	}
	return ""
}

const linuxToolsHelp = "Install clang and the 32-bit C library first (Arch: clang lib32-glibc lib32-gcc-libs; Debian/Ubuntu: clang gcc-multilib; Fedora: clang glibc-devel.i686 libgcc.i686)."

// findTools looks for the compiler and tries it on a small program.
func findTools(root, pc string) (buildTarget, error) {
	windows := pc != pcLinux
	t := buildTarget{windows: windows, x64: pc == pcWin64, out: recompPath(root, pc), obj: filepath.Join(root, "build", map[string]string{pcLinux: "obj", pcWin32: "obj-win32", pcWin64: "obj-win64"}[pc])}
	t.cc = firstTool(os.Getenv("CLANG"), "clang")
	if own := filepath.Join(root, "toolchain", "bin", "clang.exe"); runtime.GOOS == "windows" && windows && exists(own) {
		// The Windows package brings its compiler along: clang and the 32-bit system files of llvm-mingw, and GNU ld, because LLVM's
		// linker cannot put sections at fixed addresses (tools/ship/build_parts.sh).
		t.cc = own
		if t.x64 {
			t.link = []string{own, "--target=x86_64-w64-mingw32", "-rtlib=compiler-rt", "-unwindlib=none", "-fuse-ld=lld"}
			return t, nil
		}
		t.link = []string{own, "--target=i686-w64-mingw32", "-rtlib=compiler-rt", "-unwindlib=none", "-fuse-ld=" + filepath.Join(root, "toolchain", "bin", "ld.exe")}
		return t, nil
	}
	if own := filepath.Join(root, "toolchain", "bin", "clang"); runtime.GOOS == "linux" && !windows && os.Getenv("CLANG") == "" && exists(own) {
		// The AppImage brings its compiler along: clang, GNU ld and the 32-bit system files of Debian 12 (tools/ship/libs/toolchain_linux.sh).
		t.cc = own
		t.flags = []string{"--target=i686-linux-gnu", "--sysroot=" + filepath.Join(root, "toolchain", "sysroot")}
		t.link = append([]string{own, "-no-pie", "-static-libgcc", "-fuse-ld=" + filepath.Join(root, "toolchain", "bin", "ld")}, t.flags...)
		return t, nil
	}
	if windows {
		gcc := firstTool(map[bool]string{false: "i686-w64-mingw32-gcc", true: "x86_64-w64-mingw32-gcc"}[t.x64])
		if t.cc == "" || gcc == "" {
			return t, errNoTools{"The Windows program needs clang and i686-w64-mingw32-gcc, the 64-bit one x86_64-w64-mingw32-gcc (on Windows: MSYS2, packages mingw-w64-clang-x86_64-clang and mingw-w64-i686-gcc or mingw-w64-x86_64-gcc)."}
		}
		t.link = []string{gcc}
		return t, nil
	}
	if t.cc == "" {
		return t, errNoTools{"There is no C compiler. " + linuxToolsHelp}
	}
	t.link = []string{t.cc, "-m32", "-no-pie"}
	dir, err := os.MkdirTemp("", "mad2-cc")
	if err != nil {
		return t, err
	}
	defer os.RemoveAll(dir)
	c := filepath.Join(dir, "t.c")
	if err := os.WriteFile(c, []byte("#include <stdio.h>\n#include <math.h>\n#include <pthread.h>\nint main(int c, char **v) { return printf(\"%f\", sin(c)) < 0; }\n"), 0o644); err != nil {
		return t, err
	}
	if msg, err := toolCommand(context.Background(), t.cc, "-m32", c, "-lm", "-lgcc_s", "-o", filepath.Join(dir, "t")).CombinedOutput(); err != nil {
		return t, errNoTools{"The C compiler cannot make 32-bit programs. " + linuxToolsHelp + "\n" + tail(msg, 400)}
	}
	return t, nil
}

func compileUnits(root string, t buildTarget, modules []string) ([]unit, error) {
	src := filepath.Join(root, "source")
	cc := []string{t.cc, "-m32"}
	if t.android != "" {
		cc = append(append([]string{}, t.link...), "-fPIC", "-fvisibility=hidden", "-fsigned-char")
	} else if t.windows {
		cc = []string{t.cc, map[bool]string{false: "--target=i686-w64-mingw32", true: "--target=x86_64-w64-mingw32"}[t.x64], "-DXRC_NATIVE_TLS=1", "-fno-emulated-tls"}
	} else {
		cc = append(append(cc, t.flags...), "-fno-pie")
	}
	if t.android == "" {
		cc = append(cc, "-msse2", "-mfpmath=sse")
	}
	base := append(cc, "-fno-strict-aliasing", "-fwrapv", "-w", "-ffunction-sections", "-fdata-sections")
	game := append(append([]string{}, base...), "-ffp-contract=off", "-fno-delete-null-pointer-checks", "-DMAD2_NATIVE32=1", map[bool]string{true: "-DXRC_FIXED_BASE=0", false: "-DXRC_NO_FIXED_BASE"}[t.android == "" && !t.x64])
	if keepMode() == "check" {
		game = append(game, "-DMAD2_KEEP_CHECK")
	}
	if profileMode() == "count" {
		game = append(game, "-DXRC_COUNT_CALLS")
	}
	for _, d := range []string{"XRC/include", "XRC/examples/linux-i386/runtime", "runtime", "third_party/include", "third_party/include/vkd3d"} {
		game = append(game, "-I", filepath.Join(src, filepath.FromSlash(d)))
	}
	var us []unit
	add := func(c, obj string, flags []string, more ...string) {
		us = append(us, unit{src: c, obj: obj, cmd: append(append(append([]string{}, flags...), more...), "-MMD", "-MF", obj+".d", "-c", c, "-o", obj)})
	}
	for _, name := range append(append([]string{}, modules...), "Mad2_exe") {
		dir := filepath.Join(root, "build", "gen", name)
		if name == "Mad2_exe" {
			dir = filepath.Join(src, "demo-exe")
		}
		pages, _ := filepath.Glob(filepath.Join(dir, "src", "*.c"))
		if len(pages) == 0 {
			return nil, fmt.Errorf("no translated code in %s", dir)
		}
		for _, c := range pages {
			add(c, filepath.Join(t.obj, name, strings.TrimSuffix(filepath.Base(c), ".c")+".o"), game, "-O1")
		}
		var defs []string
		for _, s := range []string{"xrc_fns", "xrc_nfns", "xrc_overrides", "xrc_noverrides", "xrc_entry", "xrc_hash_ranges", "xrc_nhash_ranges", "xrc_data_hash"} {
			defs = append(defs, "-D"+s+"="+s+"_"+name)
		}
		add(filepath.Join(dir, "xrc_table.c"), filepath.Join(t.obj, name, "xrc_table.o"), game, append(defs, "-O1")...)
	}
	prof := profileFlags(root, cc)
	if exists(hotUnit(root)) {
		add(hotUnit(root), filepath.Join(t.obj, "hot", "hot.o"), game, append([]string{"-O2"}, prof...)...)
	}
	add(filepath.Join(src, "runtime", map[bool]string{true: "linux_runtime32.c", false: "linux_runtime64.c"}[t.android == "" && !t.x64]), filepath.Join(t.obj, "runtime.o"), game, append([]string{"-O2", "-Wno-return-mismatch"}, prof...)...)
	lua := filepath.Join(src, "runtime", "third_party", "lua")
	ls, _ := filepath.Glob(filepath.Join(lua, "*.c"))
	for _, c := range ls {
		if n := filepath.Base(c); n != "lua.c" && n != "luac.c" && n != "onelua.c" && n != "ltests.c" {
			more := []string{"-O2", "-I", lua}
			if t.android != "" {
				more = append(more, "-DLUA_USE_POSIX")
			} else if !t.windows {
				more = append(more, "-DLUA_USE_LINUX")
			}
			add(c, filepath.Join(t.obj, "lua", strings.TrimSuffix(n, ".c")+".o"), base, more...)
		}
	}
	return us, nil
}

// buildRecomp makes the game program. progress gets 0-100 and what is being done.
// android: "" or the phone's processor (then the result is bin/mad2.apk).
func buildRecomp(root, game, pc, android string, jobs int, progress func(percent int, now string), cancel func() bool) error {
	ctx, stop := context.WithCancel(context.Background())
	defer stop()
	check := func() error {
		if cancel() {
			stop()
			return iga.ErrCancelled
		}
		return ctx.Err()
	}
	if jobs < 1 {
		jobs = runtime.NumCPU()
	}
	man, err := readManifest(root)
	if err != nil {
		return err
	}
	progress(0, "looking for the compiler")
	var t buildTarget
	if android != "" {
		t, err = findAndroidTools(root, android)
	} else {
		t, err = findTools(root, pc)
	}
	if err != nil {
		return err
	}
	progress(0, "reading the game's program files")
	images, err := prepareImages(root, game, man)
	if err != nil {
		return err
	}
	var names []string
	for n := range images {
		names = append(names, n)
	}
	sort.Strings(names)
	progress(1, "translating")
	if err := translate(ctx, root, names, images, jobs, check); err != nil {
		return err
	}
	us, err := compileUnits(root, t, names)
	if err != nil {
		return err
	}
	var todo []unit
	var total, done int64
	for _, u := range us {
		if u.fresh() {
			continue
		}
		st, err := os.Stat(u.src)
		if err != nil {
			return err
		}
		u.size = st.Size() + 1
		if u.src == hotUnit(root) { // it only includes the others
			u.size += hotSize(root, names)
		}
		total += u.size
		todo = append(todo, u)
	}
	sort.Slice(todo, func(i, j int) bool { return todo[i].size > todo[j].size }) // big files first: the end is not one slow file
	var mu sync.Mutex
	if err := parallel(jobs, len(todo), func(i int) error {
		u := todo[i]
		if err := check(); err != nil {
			return err
		}
		if err := os.MkdirAll(filepath.Dir(u.obj), 0o755); err != nil {
			return err
		}
		if msg, err := toolCommand(ctx, u.cmd[0], u.cmd[1:]...).CombinedOutput(); err != nil {
			if e := check(); e != nil {
				return e
			}
			return fmt.Errorf("compiling %s: %v\n%s", filepath.Base(u.src), err, tail(msg, 1500))
		}
		if err := os.WriteFile(u.obj+".cmd", []byte(strings.Join(u.cmd, "\n")), 0o644); err != nil {
			return err
		}
		mu.Lock()
		done += u.size
		progress(2+int(done*96/total), "compiling")
		mu.Unlock()
		return nil
	}); err != nil {
		return err
	}
	if len(todo) > 0 || !exists(t.out) {
		if err := linkRecomp(ctx, root, t, us, progress); err != nil {
			if e := check(); e != nil {
				return e
			}
			return err
		}
	}
	if android != "" {
		progress(99, "packing the app")
		if err := makeAPK(root, android, t.out); err != nil {
			return err
		}
	}
	if t.out == recompPath(root, thisPC()) {
		os.Remove(staleFile(root))
	}
	progress(100, "ready")
	return nil
}

// ensureRecomp builds the game program when it is missing or older than its sources; note is something the player should know.
func ensureRecomp(root, game string, progress func(int, string), cancel func() bool) (note string, err error) {
	if game == "" {
		return "", errors.New("choose the Game folder first (the one with Mad2.exe)")
	}
	have := recompBuilt(root)
	if !canBuild(root) {
		if have {
			return "", nil
		}
		return "", errors.New("this folder has neither the game program nor its sources")
	}
	if have && findDLLs(game)["igcore.dll"] == "" { // updating from a copy that has only the data
		return "", nil
	}
	err = buildRecomp(root, game, thisPC(), "", 0, progress, cancel)
	var nt errNoTools
	if have && errors.As(err, &nt) {
		return "The game program was not rebuilt: " + nt.msg, nil
	}
	return "", err
}

func exists(p string) bool { _, err := os.Stat(p); return err == nil }

func linkRecomp(ctx context.Context, root string, t buildTarget, us []unit, progress func(int, string)) error {
	progress(99, "linking")
	var list strings.Builder
	for _, u := range us {
		fmt.Fprintf(&list, "\"%s\"\n", filepath.ToSlash(u.obj))
	}
	lf := filepath.Join(t.obj, "link.txt")
	if err := os.WriteFile(lf, []byte(list.String()), 0o644); err != nil {
		return err
	}
	if err := os.MkdirAll(filepath.Dir(t.out), 0o755); err != nil {
		return err
	}
	tmp := t.out + ".new"
	args := append(append([]string{}, t.link[1:]...), "@"+lf)
	if t.android != "" {
		args = append(args, "-shared", "-s", "-Wl,-soname,libmain.so", "-Wl,--gc-sections", "-Wl,-z,max-page-size=16384", "-Wl,-z,defs", "-lm", "-ldl", "-llog")
	} else if t.x64 {
		args = append(args, "-static", "-Wl,--gc-sections", "-Wl,--stack,16777216", "-lws2_32", "-lwinhttp", "-lwinmm", "-luser32", "-lpthread", "-lkernel32", "-ladvapi32")
	} else if t.windows {
		// The guest Mad2.exe range 0x400000-0x13d14c8 must be free at start-up (Windows puts heaps there otherwise): the program is based
		// at 0x400000 and owns that range as its .gx section; its own code is above, and it may use addresses over 2 GB.
		args = append(args, "-static", "-Wl,--gc-sections", "-Wl,-u,_mad2_gx", "-Wl,--large-address-aware", "-Wl,--disable-dynamicbase",
			"-Wl,--image-base=0x400000", "-Wl,--section-start=.gx=0x401000", "-Wl,--section-start=.text=0x6400000", "-Wl,--stack,8388608",
			"-lws2_32", "-lwinhttp", "-lwinmm", "-luser32", "-lpthread", "-lkernel32", "-ladvapi32")
	} else {
		args = append(args, "-Wl,-Ttext-segment=0x08048000", "-Wl,--gc-sections", "-Wl,-z,noexecstack")
		args = append(append(args, profileLink()...), "-lm", "-lpthread", "-ldl")
		if len(t.flags) == 0 {
			args = append(args, "-lgcc_s")
		}
	}
	if msg, err := toolCommand(ctx, t.link[0], append(args, "-o", tmp)...).CombinedOutput(); err != nil {
		return fmt.Errorf("linking: %v\n%s", err, tail(msg, 2000))
	}
	if t.windows && !t.x64 {
		b, err := os.ReadFile(tmp)
		if err == nil {
			err = checkSections(b)
		}
		if err != nil {
			return fmt.Errorf("linking: %v", err)
		}
	}
	return os.Rename(tmp, t.out)
}

// checkSections: whether Windows starts this program. Its sections must follow each other in memory without a gap; Wine does not mind one.
func checkSections(b []byte) error {
	u16 := func(o int) int { return int(binary.LittleEndian.Uint16(b[o:])) }
	u32 := func(o int) uint64 { return uint64(binary.LittleEndian.Uint32(b[o:])) }
	if len(b) < 0x40 || int(u32(0x3c))+0x108 > len(b) {
		return errors.New("the program file is cut short")
	}
	pe := int(u32(0x3c))
	n, opt := u16(pe+6), pe+24
	table, align := opt+u16(pe+20), u32(opt+32)
	if align == 0 || table+40*n > len(b) {
		return errors.New("the program file has a broken header")
	}
	up := func(v uint64) uint64 { return (v + align - 1) / align * align }
	next := up(u32(opt + 60))
	for i := 0; i < n; i++ {
		s := table + 40*i
		name, size, at := strings.TrimRight(string(b[s:s+8]), "\x00"), u32(s+8), u32(s+12)
		if size == 0 {
			size = u32(s + 16)
		}
		if size == 0 || at != next {
			return fmt.Errorf("section %s is at %x instead of %x, Windows would not start this program", name, at, next)
		}
		next = up(at + size)
	}
	if up(u32(opt+56)) != next {
		return fmt.Errorf("the program's size is %x instead of %x, Windows would not start it", u32(opt+56), next)
	}
	return nil
}

// parallel runs f(0..n-1) on several workers and returns the first error; the rest is not started after one.
func parallel(workers, n int, f func(int) error) error {
	var wg sync.WaitGroup
	var mu sync.Mutex
	var first error
	next := 0
	for w := 0; w < min(max(workers, 1), n); w++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for {
				mu.Lock()
				i := next
				next++
				quit := first != nil
				mu.Unlock()
				if quit || i >= n {
					return
				}
				if err := f(i); err != nil {
					mu.Lock()
					if first == nil {
						first = err
					}
					mu.Unlock()
				}
			}
		}()
	}
	wg.Wait()
	return first
}

// printProgress shows each step once, for the command line.
func printProgress() func(int, string) {
	last := ""
	return func(p int, now string) {
		if s := fmt.Sprintf("%3d%% %s", p, now); s != last {
			last = s
			fmt.Println(s)
		}
	}
}

// cliBuild is --build: the first half of the Install button.
func cliBuild(root, game, pc, android string, jobs int) error {
	if game == "" {
		return errors.New("tell me where the game is: --build --game FOLDER")
	}
	err := buildRecomp(root, game, pc, android, jobs, printProgress(), func() bool { return false })
	if err == nil {
		if android != "" {
			fmt.Println("made", apkPath(root, android))
			return nil
		}
		fmt.Println("made", recompPath(root, pc))
	}
	return err
}
