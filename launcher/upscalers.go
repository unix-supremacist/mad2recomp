package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"
)

// FSR, XeSS and DLSS: closed files of AMD, Intel and NVIDIA that are not part of this project. The player asks for them, and they come from the makers' own pages,
// always the same version, checked against its SHA-256. Only the 64-bit Windows program with our Direct3D 11 can use them (source/d3d9on11/upscale.h).
// DLSS is not tried on an NVIDIA card here (our test PC has a Radeon).
type upscalerFile struct {
	name, url, sum string // sum "" = the licence text, not checked
	size           int64
}
type upscaler struct {
	key, name, maker, licence string
	files                     []upscalerFile
}

const (
	fsrBase  = "https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v2.3.0/"
	xessBase = "https://raw.githubusercontent.com/intel/xess/v3.0.2/"
	dlssBase = "https://raw.githubusercontent.com/NVIDIA/DLSS/v310.9.1/"
)

var upscalers = []upscaler{
	{"fsr", "FSR", "AMD", "github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK, docs/license.md", []upscalerFile{
		{"FSR-license.md", fsrBase + "docs/license.md", "", 60891},
		{"amd_fidelityfx_loader_dx12.dll", fsrBase + "Kits/FidelityFX/signedbin/amd_fidelityfx_loader_dx12.dll", "e2d85aa05a9bd9ed8b38935fdf5199372cca6f74c12015143bb6f945ee1608aa", 26376},
		{"amd_fidelityfx_upscaler_dx12.dll", fsrBase + "Kits/FidelityFX/signedbin/amd_fidelityfx_upscaler_dx12.dll", "d0dcccc74a43c44ba435b7a369b456e0970d8a4464e4bd683119b374f2c9fb46", 28761864}}},
	{"xess", "XeSS", "Intel", "github.com/intel/xess, LICENSE.txt", []upscalerFile{
		{"XeSS-LICENSE.txt", xessBase + "LICENSE.txt", "", 4194},
		{"libxess.dll", xessBase + "bin/libxess.dll", "251659dd84a3e84de67c886a4186e01f3eca49b00641906fe38bb6b807e5d5b7", 77795704}}},
	{"dlss", "DLSS", "NVIDIA", "github.com/NVIDIA/DLSS, LICENSE.txt", []upscalerFile{
		{"DLSS-LICENSE.txt", dlssBase + "LICENSE.txt", "", 26620},
		{"nvngx_dlss.dll", dlssBase + "lib/Windows_x86_64/rel/nvngx_dlss.dll", "3975567b8943c53acce397f2b72380092f84f162d00b0d2c7d08a1025c563983", 58956912}}},
}

func upscalerDir(root string) string { return filepath.Join(root, "upscalers") }

func findUpscaler(key string) *upscaler {
	for i := range upscalers {
		if upscalers[i].key == key {
			return &upscalers[i]
		}
	}
	return nil
}

// there: the libraries are in the folder, ours or the player's own newer ones.
func (s *upscaler) there(root string) bool {
	for _, f := range s.files {
		if f.sum != "" && !exists(filepath.Join(upscalerDir(root), f.name)) {
			return false
		}
	}
	return true
}

func (s *upscaler) megabytes() int64 {
	n := int64(0)
	for _, f := range s.files {
		n += f.size
	}
	return (n + 500000) / 1000000
}

// hint is what the player reads before anything is loaded from the net.
func (s *upscaler) hint(root string, c Config) string {
	if !s.there(root) {
		return fmt.Sprintf("%s is a file of %s (%d MB). Press Enter, or click the name of this row, to download it; with that you accept its licence: %s", s.name, s.maker, s.megabytes(), s.licence)
	}
	if !c.canUpscale() {
		return s.name + " needs the renderer Direct3D 11 (64-bit); until then the game uses TAA."
	}
	return ""
}

// missingUpscaler: the chosen one if its files are not there yet and this row is the one to get them with.
func (u *ui) missingUpscaler(row int) *upscaler {
	if s := findUpscaler(aaModes[u.cfg.aaIndex()][0]); row == rAA && s != nil && !s.there(u.root) {
		return s
	}
	return nil
}

func (u *ui) getUpscaler(s *upscaler) {
	root, c := u.root, u.cfg
	u.run.job("Downloading "+s.name, func(progress func(int, string), cancel func() bool) (string, error) {
		err := s.get(upscalerDir(root), http.DefaultClient, progress, cancel)
		if h := s.hint(root, c); err == nil && h != "" {
			return h, nil
		}
		return s.name + " is ready.", err
	})
}

// canUpscale: the chosen program can use them at all.
func (c Config) canUpscale() bool {
	r := winRenderers[c.winIndex()][0]
	return strings.HasPrefix(r, "d3d11") && strings.HasSuffix(r, "-64")
}

// get downloads what is missing. A file gets its name only when its sum is right.
func (s *upscaler) get(dir string, client *http.Client, progress func(int, string), cancel func() bool) error {
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return err
	}
	all, done := int64(1), int64(0)
	for _, f := range s.files {
		all += f.size
	}
	ctx, stop := context.WithCancel(context.Background())
	defer stop()
	go func() { // a connection that hangs can be stopped too
		for ctx.Err() == nil {
			if cancel() {
				stop()
			}
			time.Sleep(100 * time.Millisecond)
		}
	}()
	for _, f := range s.files {
		if exists(filepath.Join(dir, f.name)) {
			done += f.size
			continue
		}
		if err := f.get(ctx, dir, client, func(n int64) { progress(int(min((done+n)*100/all, 100)), f.name) }); err != nil {
			if ctx.Err() != nil {
				return context.Canceled
			}
			return err
		}
		done += f.size
	}
	return nil
}

func (f upscalerFile) get(ctx context.Context, dir string, client *http.Client, at func(int64)) error {
	req, err := http.NewRequestWithContext(ctx, "GET", f.url, nil)
	if err != nil {
		return err
	}
	req.Header.Set("User-Agent", "launcher")
	resp, err := client.Do(req)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return fmt.Errorf("%s: %s", f.name, resp.Status)
	}
	part := filepath.Join(dir, f.name+".part")
	out, err := os.Create(part)
	if err != nil {
		return err
	}
	h, n, buf := sha256.New(), int64(0), make([]byte, 1<<16)
	for {
		k, rerr := resp.Body.Read(buf)
		if n += int64(k); n > f.size+1<<20 { // never more than expected
			err = errors.New(f.name + " is larger than it should be")
			break
		}
		h.Write(buf[:k])
		if _, err = out.Write(buf[:k]); err != nil {
			break
		}
		at(n)
		if rerr == io.EOF {
			break
		}
		if err = rerr; err != nil {
			break
		}
	}
	if cerr := out.Close(); err == nil {
		err = cerr
	}
	if err == nil && f.sum != "" && hex.EncodeToString(h.Sum(nil)) != f.sum {
		err = errors.New(f.name + " is not the file it should be (wrong checksum); not used")
	}
	if err == nil {
		err = os.Rename(part, filepath.Join(dir, f.name))
	}
	if err != nil {
		_ = os.Remove(part)
	}
	return err
}
