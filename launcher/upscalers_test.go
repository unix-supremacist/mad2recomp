package main

import (
	"crypto/sha256"
	"encoding/hex"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"testing"
)

func TestUpscalerDownload(t *testing.T) {
	body := []byte("a library")
	sum := sha256.Sum256(body)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path == "/none" {
			http.NotFound(w, r)
			return
		}
		_, _ = w.Write(body)
	}))
	defer srv.Close()
	quiet, never := func(int, string) {}, func() bool { return false }
	for _, c := range []struct {
		name, path, sum string
		size            int64
		ok              bool
	}{{"right", "/a", hex.EncodeToString(sum[:]), 9, true}, {"wrong sum", "/a", hex.EncodeToString(make([]byte, 32)), 9, false}, {"missing", "/none", hex.EncodeToString(sum[:]), 9, false}} {
		root := t.TempDir()
		s := upscaler{key: "x", files: []upscalerFile{{"x.dll", srv.URL + c.path, c.sum, c.size}}}
		err := s.get(upscalerDir(root), srv.Client(), quiet, never)
		if (err == nil) != c.ok || s.there(root) != c.ok {
			t.Errorf("%s: %v, there %v", c.name, err, s.there(root))
		}
		if exists(filepath.Join(upscalerDir(root), "x.dll.part")) {
			t.Errorf("%s: a half file is left", c.name)
		}
	}
	root := t.TempDir()
	s := upscaler{files: []upscalerFile{{"x.dll", srv.URL + "/a", hex.EncodeToString(sum[:]), 9}}}
	if s.get(upscalerDir(root), srv.Client(), quiet, func() bool { return true }); s.there(root) {
		t.Log("stopped too late, which is fine")
	}
}

// the real files, only when asked for: MAD2_TEST_NET=1
func TestUpscalerReal(t *testing.T) {
	if os.Getenv("MAD2_TEST_NET") == "" {
		t.Skip("MAD2_TEST_NET=1 loads about 166 MB")
	}
	for _, s := range upscalers {
		if err := s.get(t.TempDir(), http.DefaultClient, func(int, string) {}, func() bool { return false }); err != nil {
			t.Error(s.name, err)
		}
	}
}

func TestCanUpscale(t *testing.T) {
	for r, want := range map[string]bool{"": false, "dxvk": false, "d3d11": false, "d3d11dxvk": false, "d3d11-64": true, "d3d11dxvk-64": true, "dxvk-64": false} {
		if got := (Config{WinRenderer: r}).canUpscale(); got != want {
			t.Errorf("%q: %v", r, got)
		}
	}
}
