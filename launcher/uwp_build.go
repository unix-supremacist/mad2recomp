package main

import (
	"context"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
)

const uwpMingwHelp = "Xbox builds need clang with the Windows x64 target and the x64 mingw-w64 headers, UCRT and compiler runtime. On Linux, install clang and g++-mingw-w64-x86-64 (Debian/Ubuntu). On Windows, use the toolchain in the Windows download. The two Store import libraries are included in lib/uwp. No Microsoft SDK or xwin download is needed."

// buildUwpTest compiles source/uwp (our empty probe app) with clang + the
// mingw-w64 store import libraries, patches the PE for the app container, and
// packs and signs Mad2UwpTest.appx with our own Go packer. The public .cer
// and setup notes go beside it; the private key stays in the settings folder.
func buildUwpTest(root, outDir string, progress func(int, string), cancel func() bool) (string, error) {
	if progress == nil {
		progress = func(int, string) {}
	}
	if cancel == nil {
		cancel = func() bool { return false }
	}
	check := func() error {
		if cancel() {
			return errors.New("stopped")
		}
		return nil
	}
	root, err := filepath.Abs(root)
	if err != nil {
		return "", err
	}
	clang, ld, mingwLib, gccLib, err := findUwpTools(root)
	if err != nil {
		return "", err
	}
	src := filepath.Join(root, "source", "uwp")
	obj := filepath.Join(root, "build", "obj-uwp")
	if err := os.MkdirAll(obj, 0o755); err != nil {
		return "", err
	}
	progress(5, "compiling the test app")
	targetFlags := uwpTargetFlags(root, mingwLib)
	cppFlags := append(append([]string{}, targetFlags...),
		"-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti",
		"-fno-threadsafe-statics", "-fms-extensions", "-fno-stack-protector",
		"-fno-asynchronous-unwind-tables", "-ffunction-sections", "-fdata-sections", "-w",
	)
	cFlags := append(append([]string{}, targetFlags...), "-O2", "-ffunction-sections", "-fdata-sections", "-w")
	mustRun := func(name string, args ...string) error {
		if err := check(); err != nil {
			return err
		}
		cmd := exec.CommandContext(context.Background(), name, args...)
		hideConsole(cmd)
		out, err := cmd.CombinedOutput()
		if err != nil {
			return fmt.Errorf("%s: %v\n%s", filepath.Base(name), err, strings.TrimSpace(string(out)))
		}
		return nil
	}
	if err := mustRun(clang, append(cppFlags, "-c", filepath.Join(src, "uwp_test.cpp"), "-o", filepath.Join(obj, "uwp_test.o"))...); err != nil {
		return "", err
	}
	if err := mustRun(clang, append(cppFlags, "-c", filepath.Join(src, "uwp_seh.cpp"), "-o", filepath.Join(obj, "uwp_seh.o"))...); err != nil {
		return "", err
	}
	if err := mustRun(clang, append(cFlags, "-c", filepath.Join(src, "uwp_crt.c"), "-o", filepath.Join(obj, "uwp_crt.o"))...); err != nil {
		return "", err
	}
	progress(45, "linking")
	exe := filepath.Join(obj, "Mad2UwpTest.exe")
	link := []string{
		"-m", "i386pep", "--subsystem", "windows:6.02", "--gc-sections", "-o", exe,
		filepath.Join(mingwLib, "crt2.o"),
		filepath.Join(obj, "uwp_test.o"), filepath.Join(obj, "uwp_seh.o"), filepath.Join(obj, "uwp_crt.o"),
		"-L", uwpOwnLib(root), "-L", mingwLib,
	}
	if gccLib != "" {
		link = append(link, "-L", gccLib)
	}
	hasLib := func(l string) bool {
		return exists(filepath.Join(mingwLib, "lib"+l+".a")) || exists(filepath.Join(uwpOwnLib(root), "lib"+l+".a")) || (gccLib != "" && exists(filepath.Join(gccLib, "lib"+l+".a")))
	}
	link = append(link, "--start-group")
	for _, l := range []string{"xinputuap", "windowsapp", "mingw32", "moldname", "mingwex"} {
		if hasLib(l) {
			link = append(link, "-l"+l)
		}
	}
	if l := uwpCrtLink(hasLib); l != "" {
		link = append(link, l)
	}
	// compiler runtime: libgcc if present, else compiler-rt builtins (llvm-mingw on Windows)
	if gccLib != "" && exists(filepath.Join(gccLib, "libgcc.a")) {
		link = append(link, "-lgcc", "-lgcc_eh")
	} else if p := findUwpBuiltins(root); p != "" {
		link = append(link, p)
	}
	link = append(link, "-lwindowsapp", "--end-group")
	if err := mustRun(ld, link...); err != nil {
		return "", err
	}
	raw, err := os.ReadFile(exe)
	if err != nil {
		return "", err
	}
	if err := patchUwpPE(raw); err != nil {
		return "", err
	}
	if err := os.WriteFile(exe, raw, 0o755); err != nil {
		return "", err
	}
	progress(70, "packing and signing")
	k, err := loadUwpKey()
	if err != nil {
		return "", err
	}
	man, err := os.ReadFile(filepath.Join(src, "AppxManifest.xml"))
	if err != nil {
		return "", err
	}
	logo, err := os.ReadFile(filepath.Join(src, "Assets", "StoreLogo.png"))
	if err != nil {
		return "", err
	}
	pkg, err := writeUwpPackage([]uwpFile{
		{Name: "AppxManifest.xml", Data: man},
		{Name: "Mad2UwpTest.exe", Data: raw},
		{Name: "Assets/StoreLogo.png", Data: logo},
	}, k)
	if err != nil {
		return "", err
	}
	if _, err := checkUwpPackage(pkg); err != nil {
		return "", fmt.Errorf("finished package failed own check: %v", err)
	}
	if err := os.MkdirAll(outDir, 0o755); err != nil {
		return "", err
	}
	appx := filepath.Join(outDir, "Mad2UwpTest.appx")
	if err := os.WriteFile(appx, pkg, 0o644); err != nil {
		return "", err
	}
	if err := exportUwpCert(k, filepath.Join(outDir, "mad2recomp-uwp.cer")); err != nil {
		return "", err
	}
	if b, err := os.ReadFile(filepath.Join(src, "XBOX-PROBE.md")); err == nil {
		if err := os.WriteFile(filepath.Join(outDir, "XBOX-PROBE.md"), b, 0o644); err != nil {
			return "", err
		}
	}
	progress(100, "ready")
	return appx, nil
}

func findUwpBuiltins(root string) string {
	pats := []string{filepath.Join(root, "toolchain", "lib", "clang", "*", "lib", "windows", "libclang_rt.builtins-x86_64.a")}
	if runtime.GOOS != "windows" {
		pats = append(pats, "/usr/lib/clang/*/lib/windows/libclang_rt.builtins-x86_64.a")
	}
	for _, p := range pats {
		if m, _ := filepath.Glob(p); len(m) > 0 {
			return m[len(m)-1]
		}
	}
	return ""
}

// uwpOwnLib is the folder with our own copies of mingw-w64's libxinputuap.a and libwindowsapp.a: Debian and Ubuntu lack the first, and their second has no XAudio2Create.
func uwpOwnLib(root string) string { return filepath.Join(root, "lib", "uwp") }

func uwpTargetFlags(root, mingwLib string) []string {
	// The headers of the Windows package say Windows 7 otherwise, without
	// VirtualAllocFromApp. _UCRT selects the UWP C runtime declarations even
	// when setjmp.h is included before _mingw.h.
	flags := []string{"--target=x86_64-w64-mingw32", "-D_WIN32_WINNT=0x0A00", "-D_UCRT"}
	bundled := filepath.Join(root, "toolchain")
	if inside(mingwLib, bundled) {
		flags = append(flags, "--sysroot="+filepath.Join(bundled, "x86_64-w64-mingw32"), "-isystem", filepath.Join(bundled, "include"))
	}
	return flags
}

// uwpCrtLink chooses the C runtime import library. UWP apps ship the UCRT and
// cannot import msvcrt.dll; Ubuntu's mingw-w64 offers both libucrt.a and
// libmsvcrt.a, while older toolchains may only have the latter.
func uwpCrtLink(hasLib func(string) bool) string {
	if hasLib("ucrt") {
		return "-lucrt"
	}
	if hasLib("msvcrt") {
		return "-lmsvcrt"
	}
	return ""
}

// findUwpTools finds clang, a linker for x86_64-w64-mingw32 (GNU ld or LLD),
// and the mingw-w64 store import libraries.
func findUwpTools(root string) (clang, ld, mingwLib, gccLib string, err error) {
	exe := exeSuffix()
	if v := os.Getenv("MAD2_UWP_CLANG"); v != "" {
		clang = firstTool(v)
		if clang == "" {
			return "", "", "", "", fmt.Errorf("MAD2_UWP_CLANG does not point to a runnable clang: %q", v)
		}
	} else if runtime.GOOS == "windows" {
		if p := filepath.Join(root, "toolchain", "bin", "clang"+exe); exists(p) {
			clang = p
		}
	}
	if clang == "" {
		clang = firstTool(os.Getenv("CLANG"), "clang")
	}
	if clang == "" {
		return "", "", "", "", errNoTools{"Xbox builds need clang with the Windows x64 target. Install clang or use the compiler in the Windows download."}
	}
	if v := os.Getenv("MAD2_UWP_LD"); v != "" {
		ld = firstTool(v)
		if ld == "" {
			return "", "", "", "", fmt.Errorf("MAD2_UWP_LD does not point to a runnable linker: %q", v)
		}
	}
	if ld == "" {
		if runtime.GOOS == "windows" {
			for _, p := range []string{filepath.Join(root, "toolchain", "bin", "ld.lld"+exe), filepath.Join(root, "toolchain", "bin", "ld"+exe)} {
				if exists(p) {
					ld = p
					break
				}
			}
		}
		if ld == "" {
			ld = firstTool("x86_64-w64-mingw32-ld", "ld.lld")
		}
		if ld == "" {
			if p := filepath.Join(root, "toolchain", "bin", "ld.lld"+exe); exists(p) {
				ld = p
			}
		}
	}
	if ld == "" {
		return "", "", "", "", errNoTools{"Xbox builds need a Windows x64 linker. Install x86_64-w64-mingw32-ld or ld.lld."}
	}
	libDirs := []string{
		filepath.Join(root, "toolchain", "x86_64-w64-mingw32", "lib"),
		"/usr/x86_64-w64-mingw32/lib",
	}
	for _, d := range libDirs {
		if exists(filepath.Join(d, "crt2.o")) && (uwpHasLib(d, "", "windowsapp") || uwpHasLib(uwpOwnLib(root), "", "windowsapp")) &&
			(uwpHasLib(d, "", "xinputuap") || uwpHasLib(uwpOwnLib(root), "", "xinputuap")) && (uwpHasLib(d, "", "msvcrt") || uwpHasLib(d, "", "ucrt")) {
			mingwLib = d
			break
		}
	}
	if mingwLib == "" {
		return "", "", "", "", errNoTools{uwpMingwHelp}
	}
	// libgcc.a: ask x86_64-w64-mingw32-gcc, else look in the usual places.
	if gcc := firstTool("x86_64-w64-mingw32-gcc"); gcc != "" {
		if out, e := exec.Command(gcc, "-print-libgcc-file-name").Output(); e == nil {
			p := strings.TrimSpace(string(out))
			if exists(p) {
				gccLib = filepath.Dir(p)
			}
		}
	}
	if gccLib == "" {
		for _, pat := range []string{
			"/usr/lib/gcc/x86_64-w64-mingw32/*/libgcc.a",
			filepath.Join(root, "toolchain", "lib", "gcc", "x86_64-w64-mingw32", "*", "libgcc.a"),
		} {
			if m, _ := filepath.Glob(pat); len(m) > 0 {
				gccLib = filepath.Dir(m[len(m)-1])
				break
			}
		}
	}
	if (gccLib == "" || !exists(filepath.Join(gccLib, "libgcc_eh.a"))) && findUwpBuiltins(root) == "" {
		return "", "", "", "", errNoTools{uwpMingwHelp + " The Windows x64 compiler runtime (libgcc or compiler-rt builtins) is also missing."}
	}
	return clang, ld, mingwLib, gccLib, nil
}
