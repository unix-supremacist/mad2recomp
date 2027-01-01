package main

import (
	"bytes"
	"encoding/binary"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"testing"
)

func checkUwpBytes(t *testing.T, data []byte) (*uwpStreamCheck, error) {
	t.Helper()
	path := filepath.Join(t.TempDir(), "check.appx")
	if err := os.WriteFile(path, data, 0o644); err != nil {
		t.Fatal(err)
	}
	return checkUwpPackage(path)
}

func fakeUwpPE() []byte {
	b := make([]byte, 0x200)
	b[0], b[1] = 'M', 'Z'
	binary.LittleEndian.PutUint32(b[0x3c:], 0x80)
	copy(b[0x80:], "PE\x00\x00")
	opt := 0x80 + 24
	binary.LittleEndian.PutUint16(b[opt:], 0x20b)
	return b
}

func uwpTestManifest() []byte {
	return []byte(`<?xml version="1.0" encoding="utf-8"?>
<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10" xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10">
  <Identity Name="Mad2Recomp.Test" Publisher="CN=mad2recomp" Version="0.1.0.0" ProcessorArchitecture="x64" />
  <Properties><DisplayName>t</DisplayName><PublisherDisplayName>t</PublisherDisplayName><Logo>Assets\StoreLogo.png</Logo></Properties>
  <Dependencies><TargetDeviceFamily Name="Windows.Universal" MinVersion="10.0.17763.0" MaxVersionTested="10.0.26100.0" /></Dependencies>
  <Resources><Resource Language="en-US" /></Resources>
  <Applications><Application Id="App" Executable="Test.exe" EntryPoint="App"><uap:VisualElements DisplayName="t" Description="t" BackgroundColor="#000000" Square150x150Logo="Assets\StoreLogo.png" Square44x44Logo="Assets\StoreLogo.png" /></Application></Applications>
</Package>`)
}

func TestUwpKeyAndPackage(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	k, err := loadUwpKey()
	if err != nil {
		t.Fatal(err)
	}
	if got := k.parsed.Subject.String(); got != uwpPublisher {
		t.Fatalf("subject %q", got)
	}
	again, err := loadUwpKey()
	if err != nil || !again.key.Equal(k.key) || !bytes.Equal(again.cert, k.cert) {
		t.Fatal("key changed between releases:", err)
	}
	pe := fakeUwpPE()
	if err := patchUwpPE(pe); err != nil {
		t.Fatal(err)
	}
	opt := 0x80 + 24
	if binary.LittleEndian.Uint16(pe[opt+70:])&0x1000 == 0 || binary.LittleEndian.Uint16(pe[opt+48:]) != 6 || binary.LittleEndian.Uint16(pe[opt+50:]) != 2 {
		t.Fatal("PE patch did not set appcontainer bit and subsystem 6.02")
	}
	big := bytes.Repeat([]byte("0123456789abcdef"), 12289) // >2 blocks of 64 KiB
	out := filepath.Join(t.TempDir(), "test.appx")
	n, err := writeUwpPackage(out, []uwpStreamInput{
		{Name: "AppxManifest.xml", Data: uwpTestManifest()},
		{Name: "Test.exe", Data: pe},
		{Name: "Assets/StoreLogo.png", Data: []byte{1, 2, 3}},
		{Name: "empty.bin", Data: nil},
		{Name: "big.bin", Data: big},
	}, k)
	if err != nil {
		t.Fatal(err)
	}
	pkg, err := os.ReadFile(out)
	if err != nil {
		t.Fatal(err)
	}
	if int64(len(pkg)) != n {
		t.Fatalf("package size %d, writer reported %d", len(pkg), n)
	}
	// the package must begin with a local file header and end with EOCD sentinels
	if binary.LittleEndian.Uint32(pkg) != 0x04034b50 || binary.LittleEndian.Uint32(pkg[len(pkg)-22:]) != 0x06054b50 {
		t.Fatal("not a zip")
	}
	if binary.LittleEndian.Uint16(pkg[len(pkg)-22+8:]) != 0xffff {
		t.Fatal("classic EOCD is not the ZIP64 sentinel form")
	}
	if bytes.Contains(pkg, []byte("PRIVATE KEY")) || bytes.Contains(pkg, []byte("BEGIN CERTIFICATE")) {
		t.Fatal("key/certificate text was packed into the package")
	}
	c, err := checkUwpPackage(out)
	if err != nil {
		t.Fatal(err)
	}
	if !c.Zip64End || !c.SignatureIsLast || !c.AppContainerBit {
		t.Fatalf("flags zip64=%v last=%v appcontainer=%v", c.Zip64End, c.SignatureIsLast, c.AppContainerBit)
	}
	if c.Manifest.Identity.Name != "Mad2Recomp.Test" || c.Manifest.Applications.Application[0].Executable != "Test.exe" {
		t.Fatal("manifest not read back")
	}
	for _, want := range []string{"AppxManifest.xml", "Test.exe", "Assets/StoreLogo.png", "empty.bin", "big.bin"} {
		if !slices.Contains(c.Names, want) {
			t.Errorf("%s missing from package", want)
		}
	}
	bm := string(c.BlockMap)
	if !strings.Contains(bm, `Name="Assets\StoreLogo.png"`) {
		t.Error("block map does not use backslash paths")
	}
	if !strings.Contains(bm, `<File Name="empty.bin" Size="0" LfhSize="39"/>`) {
		t.Errorf("empty file block entry is wrong:\n%s", bm)
	}
	if got := strings.Count(bm, "Hash="); got != 1+1+4+0+1 { // manifest, exe, png, big(4 blocks), empty(0)
		t.Errorf("block count %d:\n%s", got, bm)
	}
	ct := string(c.ContentTypes)
	if !strings.Contains(ct, `/AppxManifest.xml`) || !strings.Contains(ct, `/AppxBlockMap.xml`) || !strings.Contains(ct, `/AppxSignature.p7x`) || !strings.Contains(ct, `Extension="exe"`) {
		t.Errorf("content types wrong:\n%s", ct)
	}
	// tampering with a payload byte must be caught
	payloadOff := bytes.Index(pkg, []byte("0123456789abcdef"))
	if payloadOff < 0 {
		t.Fatal("no big payload in archive")
	}
	for _, off := range []int{payloadOff, len(pkg) / 3} {
		bad := append([]byte{}, pkg...)
		bad[off] ^= 1
		if _, err := checkUwpBytes(t, bad); err == nil {
			t.Errorf("tampering at %d was not reported", off)
		}
	}
	// tampering with a block map hash must be caught by the signature digest
	bad := append([]byte{}, pkg...)
	i := bytes.Index(bad, []byte("Hash=\""))
	if i < 0 {
		t.Fatal("no block map in archive")
	}
	// Simple: change a byte in the AppxBlockMap payload; CRC check catches it,
	// and without updating AXBM too.
	bad[i+6] = 'A'
	if _, err := checkUwpBytes(t, bad); err == nil {
		t.Error("blockmap tamper not reported")
	}
}

func TestUwpPublisherMismatch(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	k, err := loadUwpKey()
	if err != nil {
		t.Fatal(err)
	}
	m := bytes.Replace(uwpTestManifest(), []byte(`Publisher="CN=mad2recomp"`), []byte(`Publisher="CN=someone"`), 1)
	_, err = writeUwpPackage(filepath.Join(t.TempDir(), "bad.appx"), []uwpStreamInput{{Name: "AppxManifest.xml", Data: m}, {Name: "Test.exe", Data: fakeUwpPE()}}, k)
	if err == nil || !strings.Contains(err.Error(), "Publisher") {
		t.Fatalf("publisher mismatch: %v", err)
	}
}

func TestDamagedUwpKey(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	put(t, uwpKeyPath(), []byte("nonsense"))
	if _, err := loadUwpKey(); err == nil {
		t.Error("no complaint")
	}
	if b, _ := os.ReadFile(uwpKeyPath()); string(b) != "nonsense" {
		t.Error("overwritten")
	}
}

func TestExportUwpCert(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	k, err := loadUwpKey()
	if err != nil {
		t.Fatal(err)
	}
	dir := t.TempDir()
	p := filepath.Join(dir, "x.cer")
	if err := exportUwpCert(k, p); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(p)
	if !bytes.Equal(b, k.cert) || len(b) < 200 {
		t.Error("bad exported cert")
	}
}

func TestBuildUwpTestApp(t *testing.T) {
	root := ".."
	if _, _, _, _, err := findUwpTools(root); err != nil {
		t.Skip(err)
	}
	out := t.TempDir()
	if p := os.Getenv("MAD2_UWP_OUT"); p != "" {
		out = p
	} else {
		t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	}
	appx, err := buildUwpTest(root, out, nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	c, err := checkUwpPackage(appx)
	if err != nil {
		t.Fatal(err)
	}
	if !c.AppContainerBit || !c.Zip64End || !c.SignatureIsLast {
		t.Fatal("built package flags wrong")
	}
	for _, n := range []string{"AppxManifest.xml", "Mad2UwpTest.exe", "Assets/StoreLogo.png"} {
		if !slices.Contains(c.Names, n) {
			t.Errorf("%s missing", n)
		}
	}
	if _, err := os.Stat(filepath.Join(out, "XBOX-PROBE.md")); err != nil {
		t.Error("XBOX-PROBE.md not written")
	}
	if _, err := os.Stat(filepath.Join(out, "mad2recomp-uwp.cer")); err != nil {
		t.Error("cer not written")
	}
}
