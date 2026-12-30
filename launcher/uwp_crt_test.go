package main

import (
	"strings"
	"testing"
)

func TestUwpCrtLinkPrefersUcrt(t *testing.T) {
	if got := uwpCrtLink(func(string) bool { return true }); got != "-lucrt" {
		t.Errorf("with libucrt.a and libmsvcrt.a: %q, want -lucrt", got)
	}
	if got := uwpCrtLink(func(l string) bool { return l == "msvcrt" }); got != "-lmsvcrt" {
		t.Errorf("with only libmsvcrt.a: %q, want -lmsvcrt", got)
	}
	if got := uwpCrtLink(func(string) bool { return false }); got != "" {
		t.Errorf("without either library: %q, want empty", got)
	}
}

func TestUwpTargetFlagsSelectUcrt(t *testing.T) {
	flags := strings.Join(uwpTargetFlags("/nonexistent", "/system/mingw/lib"), " ")
	if !strings.Contains(flags, "-D_UCRT") {
		t.Errorf("UWP target flags lack -D_UCRT: %s", flags)
	}
	if !strings.Contains(flags, "-D_WIN32_WINNT=0x0A00") {
		t.Errorf("UWP target flags lack Windows 10 target: %s", flags)
	}
}

func TestSourcePathForSystem(t *testing.T) {
	yes := func(string) bool { return true }
	no := func(string) bool { return false }
	if sourcePathForSystem("windows", "/games/madagascar", yes) {
		t.Error("accepted a POSIX path on Windows")
	}
	if !sourcePathForSystem("windows", `C:\Games\Madagascar`, yes) {
		t.Error("rejected a Windows path")
	}
	if !sourcePathForSystem("linux", "/games/madagascar", yes) {
		t.Error("rejected a POSIX path on Linux")
	}
	if sourcePathForSystem("windows", `C:\Games\Madagascar`, no) {
		t.Error("accepted a missing source folder")
	}
	if sourcePathForSystem("linux", "", yes) {
		t.Error("accepted an empty source folder")
	}
}
