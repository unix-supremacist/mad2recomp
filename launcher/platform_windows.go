//go:build windows

package main

import (
	"os"
	"os/exec"
	"strconv"
	"syscall"
	"unsafe"
)

// The Windows recomp is a plain PE: bin\mad2.exe (demo) / bin\mad2-retail.exe, run from the recomp folder.
var variantRun = []string{`bin\mad2.exe`, `bin\mad2-retail.exe`}

func gameCommand(script string) *exec.Cmd { return exec.Command(script) }

// setProcAttr is for the game: it is a console program (its messages go to the launcher's log), so no black window beside it.
func setProcAttr(cmd *exec.Cmd) { hideConsole(cmd) }

// hideConsole: CREATE_NO_WINDOW, or every compile would open a black window for a moment (the launcher itself has no console).
func hideConsole(cmd *exec.Cmd) { cmd.SysProcAttr = &syscall.SysProcAttr{CreationFlags: 0x08000000} }

// killTree ends the game and anything it started (taskkill /T walks the tree).
func killTree(pid int, force bool) {
	args := []string{"/T", "/PID", strconv.Itoa(pid)}
	if force {
		args = append([]string{"/F"}, args...)
	}
	cmd := exec.Command("taskkill", args...)
	hideConsole(cmd)
	_ = cmd.Run()
}

// openSDL loads SDL3.dll from $SDL3_LIB, next to the launcher, or the normal DLL search path.
func openSDL() (uintptr, error) {
	var err error
	for _, name := range []string{os.Getenv("SDL3_LIB"), "SDL3.dll"} {
		if name == "" {
			continue
		}
		var h syscall.Handle
		if h, err = syscall.LoadLibrary(name); err == nil {
			return uintptr(h), nil
		}
	}
	return 0, err
}

// freeSpace is the number of bytes the user can still write to the disk that holds dir.
func freeSpace(dir string) (int64, error) {
	p, err := syscall.UTF16PtrFromString(dir)
	if err != nil {
		return 0, err
	}
	var free uint64
	r, _, err := syscall.NewLazyDLL("kernel32.dll").NewProc("GetDiskFreeSpaceExW").Call(uintptr(unsafe.Pointer(p)), uintptr(unsafe.Pointer(&free)), 0, 0)
	if r == 0 {
		return 0, err
	}
	return int64(free), nil
}

// fatal says why the launcher cannot open its window, and ends it. A windowsgui program has no console, so the reason goes into a message box.
func fatal(msg string) {
	text, _ := syscall.UTF16PtrFromString(msg + "\n\nThe launcher needs the 64-bit SDL3.dll next to mad2launcher.exe.")
	title, _ := syscall.UTF16PtrFromString("Madagascar 2 Recomp Launcher")
	_, _, _ = syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(text)), uintptr(unsafe.Pointer(title)), 0x10)
	os.Exit(1)
}
