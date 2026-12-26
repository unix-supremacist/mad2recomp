//go:build !windows

package main

import (
	"os"
	"os/exec"
	"strings"
	"syscall"
)

func lockFile(file string) (unlock func(), err error) {
	f, err := os.OpenFile(file, os.O_CREATE|os.O_RDWR, 0o644)
	if err != nil {
		return nil, err
	}
	if err := syscall.Flock(int(f.Fd()), syscall.LOCK_EX); err != nil {
		f.Close()
		return nil, err
	}
	return func() { f.Close() }, nil
}

// The game is a 32-bit program. What it uses of the system cannot come along: the C library and the graphics driver have to fit each other.
var (
	needed32 = []string{"libX11.so.6", "libXext.so.6", "libvulkan.so.1"}
	sound32  = []string{"libpulse.so.0", "libpipewire-0.3.so.0", "libasound.so.2"} // one of them
)

// packages32 is how to get them: for the IDs of /etc/os-release.
var packages32 = []struct{ ids, cmd string }{
	{"arch", "sudo pacman -S lib32-glibc lib32-vulkan-icd-loader lib32-libx11 lib32-libxext lib32-libxfixes lib32-libxcursor lib32-libxi lib32-libxrandr lib32-libxss lib32-systemd lib32-libpulse\nand for the graphics card one of these: sudo pacman -S lib32-vulkan-radeon | lib32-nvidia-utils | lib32-vulkan-intel"},
	{"ubuntu debian", "sudo dpkg --add-architecture i386; sudo apt update; sudo apt install libc6:i386 libvulkan1:i386 mesa-vulkan-drivers:i386 libx11-6:i386 libxext6:i386 libxfixes3:i386 libxcursor1:i386 libxi6:i386 libxrandr2:i386 libxss1:i386 libudev1:i386 libpulse0:i386"},
	{"fedora", "sudo dnf install glibc.i686 vulkan-loader.i686 mesa-vulkan-drivers.i686 libX11.i686 libXext.i686 libXfixes.i686 libXcursor.i686 libXi.i686 libXrandr.i686 libXScrnSaver.i686 systemd-libs.i686 pulseaudio-libs.i686"},
}

// libs32 reads the 32-bit libraries out of what `ldconfig -p` prints.
func libs32(list string) map[string]bool {
	out := map[string]bool{}
	for _, l := range strings.Split(list, "\n") {
		name, kind, ok := strings.Cut(strings.TrimSpace(l), " (")
		if ok && strings.HasPrefix(kind, "libc6") && !strings.Contains(strings.SplitN(kind, ")", 2)[0], "64") && !strings.Contains(strings.SplitN(kind, ")", 2)[0], "x32") {
			out[name] = true
		}
	}
	return out
}

func missing32(have map[string]bool) (out []string) {
	for _, n := range needed32 {
		if !have[n] {
			out = append(out, n)
		}
	}
	for _, n := range sound32 {
		if have[n] {
			return out
		}
	}
	return append(out, sound32[0])
}

func packageHelp(osRelease string) string {
	ids := ""
	for _, l := range strings.Split(osRelease, "\n") {
		if k, v, _ := strings.Cut(l, "="); k == "ID" || k == "ID_LIKE" {
			ids += " " + strings.Trim(v, `"'`)
		}
	}
	for _, p := range packages32 {
		for _, id := range strings.Fields(p.ids) {
			for _, have := range strings.Fields(ids) {
				if have == id {
					return p.cmd
				}
			}
		}
	}
	return ""
}

// systemNeeds says what the system lacks to run the game ("" = nothing, or it cannot be told), short for the window and with the command.
func systemNeeds() (short, command string) {
	var miss []string
	if !exists("/lib/ld-linux.so.2") {
		miss = []string{"the 32-bit C library"}
	}
	for _, p := range []string{"ldconfig", "/sbin/ldconfig", "/usr/sbin/ldconfig"} {
		if b, err := exec.Command(p, "-p").Output(); err == nil && strings.Contains(string(b), "libc.so.6") {
			miss = append(miss, missing32(libs32(string(b)))...)
			break
		}
	}
	if len(miss) == 0 {
		return "", ""
	}
	b, _ := os.ReadFile("/etc/os-release")
	return "This system lacks 32-bit libraries for the game: " + strings.Join(miss, ", "), packageHelp(string(b))
}
