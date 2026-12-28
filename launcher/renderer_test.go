package main

import (
	"path/filepath"
	"testing"
)

// The Windows setting Renderer chooses two things: the program (32 or 64 bits) and what draws. They must fit together, or the program loads a library of the other kind.
func TestWindowsRenderer(t *testing.T) {
	defer func() { use64 = false }()
	for _, w := range []struct {
		key, dll string
		x64      bool
	}{{"", "", false}, {"dxvk", `dxvk\x86\d3d9.dll`, false}, {"d3d9-64", "", true}, {"dxvk-64", `dxvk\x64\d3d9.dll`, true}, {"unknown", "", false}} {
		c := Config{WinRenderer: w.key}
		c.apply()
		if use64 != w.x64 || c.dxvkLib() != w.dll {
			t.Errorf("%q: 64 bits %v, library %q", w.key, use64, c.dxvkLib())
		}
	}
	if a, b := recompPath("r", pcWin32), recompPath("r", pcWin64); filepath.Dir(a) == filepath.Dir(b) {
		t.Errorf("%s and %s would share their DLLs", a, b)
	}
}
