package main

import (
	"path/filepath"
	"testing"
)

// The Windows setting Renderer chooses two things: the program (32 or 64 bits) and what draws. They must fit together, or the program loads a library of the other kind.
func TestWindowsRenderer(t *testing.T) {
	defer func() { use64 = false }()
	for _, w := range []struct {
		key, dll, below string
		x64             bool
	}{{"", "", "", false}, {"dxvk", `dxvk\x86\d3d9.dll`, "", false}, {"d3d9-64", "", "", true}, {"dxvk-64", `dxvk\x64\d3d9.dll`, "", true}, {"unknown", "", "", false},
		{"d3d11", `d3d11\x86\d3d9.dll`, "", false}, {"d3d11-64", `d3d11\x64\d3d9.dll`, "", true}, {"d3d11dxvk", `d3d11\x86\d3d9.dll`, `dxvk\x86\d3d11.dll`, false}, {"d3d11dxvk-64", `d3d11\x64\d3d9.dll`, `dxvk\x64\d3d11.dll`, true}} {
		c := Config{WinRenderer: w.key}
		c.apply()
		if dll, below := c.winLibs(); use64 != w.x64 || dll != w.dll || below != w.below {
			t.Errorf("%q: 64 bits %v, libraries %q %q", w.key, use64, dll, below)
		}
	}
	if a, b := recompPath("r", pcWin32), recompPath("r", pcWin64); filepath.Dir(a) == filepath.Dir(b) {
		t.Errorf("%s and %s would share their DLLs", a, b)
	}
}
