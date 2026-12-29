package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestPhoneSettings(t *testing.T) {
	golf := filepath.Join(t.TempDir(), "first-game-golf")
	text, push := phoneSettings([]string{"PATH=/bin", "MAD2_WINDOW_SIZE=3840x2160", "MAD2_LANGUAGE=de", "MAD2_MAD1GOLF=" + golf, "MAD2_FPS_LIMIT=165", "MAD2_SAVE_DIR=/x"})
	if want := "MAD2_LANGUAGE=de\nMAD2_MAD1GOLF=extra/first-game-golf\n"; !strings.HasSuffix(text, "\n"+want) || strings.Contains(text, "/x") {
		t.Errorf("settings: %q", text)
	}
	if len(push) != 1 || push[0] != [2]string{golf, "extra/first-game-golf"} {
		t.Errorf("push: %v", push)
	}
}

func TestModFiles(t *testing.T) {
	t.Setenv("MAD2_MODS_DIR", "")
	root := t.TempDir()
	for _, n := range []string{"mods/a.lua", "mods/lib/level.lua", "mods/assets/pic.bmp", "mods/data/enabled_mods.txt"} {
		if err := writeIfChanged(filepath.Join(root, filepath.FromSlash(n)), []byte("x")); err != nil {
			t.Fatal(err)
		}
	}
	got, err := modFiles(root)
	if err != nil {
		t.Fatal(err)
	}
	want := map[string]string{
		filepath.Join(root, "mods/a.lua"):  "mods/a.lua",
		filepath.Join(root, "mods/lib"):    "mods/lib",
		filepath.Join(root, "mods/assets"): "mods/assets",
	}
	if len(got) != len(want) {
		t.Fatalf("modFiles = %v", got)
	}
	for _, p := range got {
		if want[p[0]] != p[1] {
			t.Errorf("modFiles entry = %v, want %q", p, want[p[0]])
		}
	}
}

func TestNewest(t *testing.T) {
	d := t.TempDir()
	for _, n := range []string{"9.0.0", "36.1.0", "36.0.0", "35.0.1"} {
		if err := writeIfChanged(filepath.Join(d, n, "aapt2"), []byte("x")); err != nil {
			t.Fatal(err)
		}
	}
	if got := filepath.Base(newest(filepath.Join(d, "*"))); got != "36.1.0" {
		t.Error(got)
	}
}

func TestListFiles(t *testing.T) {
	d := t.TempDir()
	for _, n := range []string{"real.arc", "game/top.exe", "game/Content/a.bld"} {
		if err := writeIfChanged(filepath.Join(d, filepath.FromSlash(n)), []byte("x")); err != nil {
			t.Fatal(err)
		}
	}
	link := filepath.Join(d, "game", "Content", "b.arc")
	if err := os.Symlink(filepath.Join(d, "real.arc"), link); err != nil {
		t.Skip(err)
	}
	got := map[string][]string{}
	if err := listFiles(filepath.Join(d, "game"), "game", got); err != nil {
		t.Fatal(err)
	}
	if len(got["game"]) != 1 || len(got["game/Content"]) != 2 || got["game/Content"][1] != link {
		t.Error(got)
	}
}

func TestPhoneReadsBC(t *testing.T) {
	js := func(api uint32, formats string) []byte {
		return []byte(fmt.Sprintf(`{"devices":[{"properties":{"apiVersion":%d},"formats":[[37,{"optimalTilingFeatures":1}]%s]}]}`, api, formats))
	}
	const bc = `,[133,{"optimalTilingFeatures":54273}],[135,{"optimalTilingFeatures":1}],[137,{"optimalTilingFeatures":1}]`
	for i, c := range []struct {
		js   []byte
		want bool
	}{
		{js(1<<22|4<<12, bc), true},  // Vulkan 1.4 with BC formats
		{js(1<<22|1<<12, bc), false}, // no DXVK below 1.3
		{js(1<<22|3<<12, ""), false}, // no BC
		{js(1<<22|3<<12, `,[133,{"optimalTilingFeatures":1}],[137,{"optimalTilingFeatures":0}]`), false},
		{[]byte("cmd: Can't find service: gpu"), false},
	} {
		if got := phoneReadsBC(c.js); got != c.want {
			t.Errorf("%d: %v", i, got)
		}
	}
}
