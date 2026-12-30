//go:build !windows

package main

import (
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"syscall"

	"github.com/ebitengine/purego"
)

// The Linux recomp is started through its run script.
var variantRun = []string{"run.sh", "run-retail.sh"}

func gameCommand(script string) *exec.Cmd { return exec.Command("sh", script) }

func setProcAttr(cmd *exec.Cmd) { cmd.SysProcAttr = &syscall.SysProcAttr{Setpgid: true} }

func hideConsole(cmd *exec.Cmd) {}

// killTree signals the game's whole process group.
func killTree(pid int, force bool) {
	sig := syscall.SIGTERM
	if force {
		sig = syscall.SIGKILL
	}
	_ = syscall.Kill(-pid, sig)
}

func openSDL() (uintptr, error) {
	var lib uintptr
	var err error
	names := []string{os.Getenv("SDL3_LIB"), "libSDL3.so.0", "libSDL3.so", "/usr/lib/libSDL3.so.0", "/usr/lib64/libSDL3.so.0"}
	if exe, err := os.Executable(); err == nil { // the one that comes along, for systems without SDL 3 (lib/ itself has the game's 32-bit one)
		d := filepath.Dir(exe)
		names = append(names, filepath.Join(d, "lib", "launcher", "libSDL3.so.0"), filepath.Join(d, "..", "lib", "launcher", "libSDL3.so.0"))
	}
	for _, name := range names {
		if name == "" {
			continue
		}
		if lib, err = purego.Dlopen(name, purego.RTLD_NOW|purego.RTLD_GLOBAL); err == nil {
			return lib, nil
		}
	}
	return 0, err
}

// freeSpace is the number of bytes a normal user can still write to the disk that holds dir.
func freeSpace(dir string) (int64, error) {
	var st syscall.Statfs_t
	if err := syscall.Statfs(dir, &st); err != nil {
		return 0, err
	}
	return int64(st.Bavail) * int64(st.Bsize), nil
}

// fatal says why the launcher cannot open its window, and ends it.
func fatal(msg string) {
	fmt.Fprintln(os.Stderr, "mad2launcher:", msg)
	os.Exit(1)
}

func uwpBuildMessage(msg string, failed bool) {
	out := os.Stdout
	if failed {
		out = os.Stderr
	}
	fmt.Fprintln(out, msg)
}
