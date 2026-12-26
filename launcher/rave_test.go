package main

import (
	"bytes"
	"os"
	"testing"
)

// The first game's songs read and written again are the same; Mad2's songs become scripts. RAVE_OUT = a file for the parts of the kit.
func TestRaveSongs(t *testing.T) {
	stream := mad1File(mad1Levels(os.Getenv("MAD1_GAME")), storyOf("rave").stream+".stream")
	raw, err := os.ReadFile(stream)
	if err != nil {
		t.Skip("no first game (MAD1_GAME)")
	}
	as, _ := m1Assets(raw)
	n := 0
	for _, a := range as {
		if a.kind != "SCRIPT" {
			continue
		}
		s := readM1Script(a.data)
		if b := s.bytes(); !bytes.Equal(b, a.data[:min(len(b), len(a.data))]) {
			t.Errorf("%s is not the same after reading and writing", a.name)
		}
		n++
	}
	if n < 20 {
		t.Fatal(n, "scripts")
	}
	kit, notes, err := raveKit(raw, os.Getenv("MAD2_GAME"))
	if err != nil {
		t.Fatal(err)
	}
	t.Log(len(kit), "bytes\n"+notes)
	if o := os.Getenv("RAVE_OUT"); o != "" {
		if err := os.WriteFile(o, kit, 0o644); err != nil {
			t.Fatal(err)
		}
	}
}
