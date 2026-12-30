package main

import (
	"io"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func uwpTestRoot(t *testing.T) string {
	t.Helper()
	root := t.TempDir()
	manifest := `<?xml version="1.0" encoding="utf-8"?>
<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10">
  <Identity Name="Mad2Recomp.Game" Publisher="CN=mad2recomp" Version="0.1.0.0" ProcessorArchitecture="x64" />
  <Properties><DisplayName>game</DisplayName><PublisherDisplayName>mad2recomp</PublisherDisplayName><Logo>Assets\StoreLogo.png</Logo></Properties>
  <Dependencies><TargetDeviceFamily Name="Windows.Universal" MinVersion="10.0.17763.0" MaxVersionTested="10.0.26100.0" /></Dependencies>
  <Applications><Application Id="App" Executable="Mad2Uwp.exe" EntryPoint="App" /></Applications>
</Package>`
	put(t, filepath.Join(root, "source", "uwp", "AppxManifestGame.xml"), []byte(manifest))
	put(t, filepath.Join(root, "source", "uwp", "Assets", "StoreLogo.png"), []byte("logo"))
	put(t, filepath.Join(root, "lib", "uwp", "d3d9on11.dll"), []byte("renderer"))
	put(t, filepath.Join(root, "lib", "uwp", "libvkd3d-shader-1.dll"), []byte("vkd3d"))
	put(t, filepath.Join(root, "lib", "uwp", "SDL3.dll"), []byte("sdl3"))
	put(t, filepath.Join(root, "override-retail", "alchemy.xml"), []byte("<root/>"))
	put(t, filepath.Join(root, "source", "metadata", "dlls.json"), []byte(`{"modules":{
		"fmod":{"file":"fmod.dll"},
		"FmodAlias":{"file":"fmod.dll"},
		"igCore":{"file":"igCore.dll"}
	}}`))
	put(t, filepath.Join(root, "input", "recomp-retail", "fmod.dll"), []byte("runtime module image"))
	put(t, filepath.Join(root, "build", "images", "fmod.dll"), []byte("patched translation image"))
	put(t, filepath.Join(root, "input", "recomp-retail", "igCore.dll"), []byte("igCore image"))
	put(t, filepath.Join(root, "build", "obj-uwp", "Mad2Uwp.exe"), []byte("runtime"))
	return root
}

func uwpTestInstall(t *testing.T) string {
	t.Helper()
	dir := t.TempDir()
	put(t, filepath.Join(dir, "mad2-install.json"), []byte(`{"complete":true,"redirects":[{"from":"a.arc","to":"b.arc"},{"from":"c.bld","to":"d.bld","var":"X","value":2}]}`))
	put(t, filepath.Join(dir, "Mad2Demo.exe"), []byte("exe"))
	put(t, filepath.Join(dir, "Content", "Streams", "win", "Waterhole.bld"), []byte("level"))
	put(t, filepath.Join(dir, "Content", "Streams", "win", "Waterhole.arc"), []byte("arc"))
	put(t, filepath.Join(dir, "saves", "slot1.sav"), []byte("save"))
	put(t, filepath.Join(dir, "saves.dat"), []byte("save"))
	return dir
}

func uwpReadInput(t *testing.T, f uwpStreamInput) []byte {
	t.Helper()
	if f.Open == nil {
		return f.Data
	}
	r, err := f.Open()
	if err != nil {
		t.Fatal(err)
	}
	defer r.Close()
	b, err := io.ReadAll(r)
	if err != nil {
		t.Fatal(err)
	}
	return b
}

func TestPlanUwpGamePackage(t *testing.T) {
	root := uwpTestRoot(t)
	game := uwpTestInstall(t)
	exe := filepath.Join(root, "build", "obj-uwp", "Mad2Uwp.exe")
	files, err := planUwpGamePackage(root, game, exe, uwpBackendOwn)
	if err != nil {
		t.Fatal(err)
	}
	byName := map[string]uwpStreamInput{}
	for _, f := range files {
		if _, dup := byName[f.Name]; dup {
			t.Fatalf("duplicate package path %s", f.Name)
		}
		byName[f.Name] = f
	}
	want := []string{
		"AppxManifest.xml", "Assets/StoreLogo.png", "Mad2Uwp.exe",
		"d3d9on11.dll", "libvkd3d-shader-1.dll", "SDL3.dll",
		"game/Mad2Demo.exe", "game/Content/Streams/win/Waterhole.bld", "game/Content/Streams/win/Waterhole.arc",
		"input/recomp-retail/fmod.dll", "input/recomp-retail/igCore.dll",
		"override-retail/alchemy.xml", "override-retail/redirects.txt",
	}
	for _, n := range want {
		if _, ok := byName[n]; !ok {
			t.Errorf("missing %s", n)
		}
	}
	if len(byName) != len(want) {
		var names []string
		for n := range byName {
			names = append(names, n)
		}
		t.Errorf("package has %d files, want %d: %v", len(byName), len(want), names)
	}
	for n := range byName {
		if strings.HasPrefix(strings.ToLower(n), "game/saves") || n == "game/mad2-install.json" {
			t.Errorf("installed-only file packaged: %s", n)
		}
	}
	m, err := parseAppxManifest(uwpReadInput(t, byName["AppxManifest.xml"]))
	if err != nil {
		t.Fatal(err)
	}
	if m.Identity.Name != "Mad2Recomp.Game" || m.Identity.Publisher != uwpPublisher || m.Applications.Application[0].Executable != "Mad2Uwp.exe" {
		t.Fatalf("manifest wrong: %+v", m)
	}
	if got := string(uwpReadInput(t, byName["Mad2Uwp.exe"])); got != "runtime" {
		t.Errorf("runtime payload %q", got)
	}
	if got := string(uwpReadInput(t, byName["Assets/StoreLogo.png"])); got != "logo" {
		t.Errorf("logo payload %q", got)
	}
	if got := string(uwpReadInput(t, byName["SDL3.dll"])); got != "sdl3" {
		t.Errorf("SDL3 payload %q", got)
	}
	if _, ok := byName[uwpBackendSdl3Marker]; ok {
		t.Error("default package has the SDL3 backend marker")
	}
	// The runtime image is the rebased copy in input/recomp-retail, not the
	// build/images copy patched only for translation (fmod.txt).
	if got := string(uwpReadInput(t, byName["input/recomp-retail/fmod.dll"])); got != "runtime module image" {
		t.Errorf("fmod payload %q", got)
	}
	if got := string(uwpReadInput(t, byName["input/recomp-retail/igCore.dll"])); got != "igCore image" {
		t.Errorf("igCore payload %q", got)
	}
	if got := string(uwpReadInput(t, byName["override-retail/alchemy.xml"])); got != "<root/>" {
		t.Errorf("alchemy payload %q", got)
	}
	if got := string(uwpReadInput(t, byName["override-retail/redirects.txt"])); got != "a.arc\tb.arc\nc.bld\td.bld\tX\t2\n" {
		t.Errorf("redirects payload %q", got)
	}
	if !byName["Mad2Uwp.exe"].Compress || byName["game/Mad2Demo.exe"].Compress || !byName["input/recomp-retail/fmod.dll"].Compress {
		t.Error("compression flags wrong")
	}
}

func TestPlanUwpGameDefaultSettings(t *testing.T) {
	root := uwpTestRoot(t)
	if err := os.Remove(filepath.Join(root, "override-retail", "alchemy.xml")); err != nil {
		t.Fatal(err)
	}
	files, err := planUwpGamePackage(root, uwpTestInstall(t), filepath.Join(root, "build", "obj-uwp", "Mad2Uwp.exe"), uwpBackendOwn)
	if err != nil {
		t.Fatal(err)
	}
	found := false
	for _, f := range files {
		if f.Name == "override-retail/alchemy.xml" {
			found = true
			if got := string(uwpReadInput(t, f)); got != engineSettings() {
				t.Errorf("default alchemy settings differ:\n%s", got)
			}
		}
	}
	if !found {
		t.Fatal("no default alchemy.xml packaged")
	}
}

func TestPlanUwpGameSdl3Backend(t *testing.T) {
	root := uwpTestRoot(t)
	game := uwpTestInstall(t)
	exe := filepath.Join(root, "build", "obj-uwp", "Mad2Uwp.exe")
	files, err := planUwpGamePackage(root, game, exe, uwpBackendSdl3)
	if err != nil {
		t.Fatal(err)
	}
	foundSDL3, foundMarker := false, false
	for _, f := range files {
		switch f.Name {
		case "SDL3.dll":
			foundSDL3 = true
		case uwpBackendSdl3Marker:
			foundMarker = true
			if len(uwpReadInput(t, f)) == 0 {
				t.Error("empty SDL3 backend marker")
			}
		}
	}
	if !foundSDL3 || !foundMarker {
		t.Errorf("sdl3 package: SDL3.dll=%v marker=%v", foundSDL3, foundMarker)
	}
	if _, err := planUwpGamePackage(root, game, exe, "vulkan"); err == nil || !strings.Contains(err.Error(), "unknown Xbox backend") {
		t.Errorf("accepted unknown backend: %v", err)
	}
	for _, s := range []string{"", "own", "builtin", "default"} {
		if got, err := normalizeUwpBackend(s); err != nil || got != uwpBackendOwn {
			t.Errorf("normalize %q = %q, %v", s, got, err)
		}
	}
	for _, s := range []string{"sdl", "SDL3"} {
		if got, err := normalizeUwpBackend(s); err != nil || got != uwpBackendSdl3 {
			t.Errorf("normalize %q = %q, %v", s, got, err)
		}
	}
}

func TestPlanUwpGameErrors(t *testing.T) {
	root := uwpTestRoot(t)
	exe := filepath.Join(root, "build", "obj-uwp", "Mad2Uwp.exe")
	if _, err := planUwpGamePackage(root, "", exe, uwpBackendOwn); err == nil {
		t.Error("accepted empty game folder")
	}
	if _, err := planUwpGamePackage(root, t.TempDir(), exe, uwpBackendOwn); err == nil || !strings.Contains(err.Error(), "installed game") {
		t.Errorf("accepted a folder that is not an install: %v", err)
	}
	game := uwpTestInstall(t)
	put(t, filepath.Join(game, "mad2-install.json"), []byte(`{"complete":false}`))
	if _, err := planUwpGamePackage(root, game, exe, uwpBackendOwn); err == nil || !strings.Contains(err.Error(), "not finished") {
		t.Errorf("accepted an unfinished install: %v", err)
	}
	put(t, filepath.Join(game, "mad2-install.json"), []byte(`{"complete":true}`))
	if err := os.Remove(filepath.Join(game, "Mad2Demo.exe")); err != nil {
		t.Fatal(err)
	}
	if _, err := planUwpGamePackage(root, game, exe, uwpBackendOwn); err == nil || !strings.Contains(err.Error(), "Mad2Demo.exe") {
		t.Errorf("accepted an install without Mad2Demo.exe: %v", err)
	}
	// A symlink inside the game folder must be refused, not followed out of it.
	game = uwpTestInstall(t)
	if err := os.Symlink("/etc/passwd", filepath.Join(game, "link")); err == nil {
		if _, err := planUwpGamePackage(root, game, exe, uwpBackendOwn); err == nil || !strings.Contains(err.Error(), "symlink") {
			t.Errorf("accepted a symlink in the installed game: %v", err)
		}
	}
	if err := os.Remove(filepath.Join(root, "lib", "uwp", "SDL3.dll")); err != nil {
		t.Fatal(err)
	}
	game = uwpTestInstall(t)
	if _, err := planUwpGamePackage(root, game, exe, uwpBackendOwn); err == nil || !strings.Contains(err.Error(), "SDL3.dll") {
		t.Errorf("accepted a package without SDL3.dll: %v", err)
	}
}

func TestBuildUwpGameNeedsFolder(t *testing.T) {
	if _, err := buildUwpGame(t.TempDir(), "", "", t.TempDir(), 1, uwpBackendOwn, nil, nil); err == nil || !strings.Contains(err.Error(), "installed game") {
		t.Errorf("buildUwpGame with no game folder: %v", err)
	}
	if _, err := buildUwpGame(t.TempDir(), "", "", t.TempDir(), 1, "vulkan", nil, nil); err == nil || !strings.Contains(err.Error(), "unknown Xbox backend") {
		t.Errorf("buildUwpGame with unknown backend: %v", err)
	}
}
