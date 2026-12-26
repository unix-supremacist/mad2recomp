package main

import (
	"archive/zip"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func makeBundle(t *testing.T, file string, entries map[string]string) {
	t.Helper()
	f, err := os.Create(file)
	if err != nil {
		t.Fatal(err)
	}
	z := zip.NewWriter(f)
	for n, c := range entries {
		w, err := z.Create(n)
		if err != nil {
			t.Fatal(err)
		}
		w.Write([]byte(c))
	}
	if err := z.Close(); err != nil {
		t.Fatal(err)
	}
	f.Close()
}

func TestBundles(t *testing.T) {
	root := t.TempDir()
	if _, err := prepareInstall(root, "", nil, nil); err == nil || !strings.Contains(err.Error(), "mad2recomp-patches.zip") {
		t.Fatalf("no packs: %v", err)
	}
	makeBundle(t, filepath.Join(root, "mad2recomp-patches.zip"), map[string]string{"patches/a/patch.json": `{"name":"a","files":[]}`})
	if err := unpackBundles(root); err != nil {
		t.Fatal(err)
	}
	p := filepath.Join(root, "patches", "a", "patch.json")
	if b, _ := os.ReadFile(p); len(b) == 0 {
		t.Fatal("not unpacked")
	}
	if err := unpackBundles(root); err != nil { // a second time changes nothing
		t.Fatal(err)
	}
	for _, bad := range []string{"patches/../../x", "launcher/main.go", "/etc/x"} {
		r := t.TempDir()
		makeBundle(t, filepath.Join(r, "mad2recomp-patches.zip"), map[string]string{bad: "x"})
		if unpackBundles(r) == nil {
			t.Errorf("%s accepted", bad)
		}
	}
}
