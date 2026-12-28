package main

import (
	"archive/zip"
	"bytes"
	"crypto"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"encoding/binary"
	"os"
	"path/filepath"
	"testing"
)

// The app must be a readable zip, resources.arsc uncompressed at a multiple of 4, and signed by the key that is kept between releases.
func TestWriteAPK(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	dir := t.TempDir()
	big := bytes.Repeat([]byte("0123456789abcdef"), 200000)
	put(t, filepath.Join(dir, "a"), []byte("table"))
	put(t, filepath.Join(dir, "b"), big)
	k, err := loadApkKey(dir)
	if err != nil {
		t.Fatal(err)
	}
	again, err := loadApkKey(t.TempDir()) // a new release's folder
	if err != nil || !again.key.Equal(k.key) || !bytes.Equal(again.cert, k.cert) {
		t.Fatal("the key changed:", err)
	}
	apk := filepath.Join(dir, "x.apk")
	if err := writeAPK(apk, [][2]string{{"resources.arsc", filepath.Join(dir, "a")}, {"lib/b.so", filepath.Join(dir, "b")}}, k); err != nil {
		t.Fatal(err)
	}
	r, err := zip.OpenReader(apk)
	if err != nil {
		t.Fatal(err)
	}
	defer r.Close()
	if off, _ := r.File[0].DataOffset(); off%4 != 0 || r.File[0].Method != zip.Store {
		t.Errorf("resources.arsc at %d, method %d", off, r.File[0].Method)
	}
	b, _ := os.ReadFile(apk)
	i := bytes.Index(b, []byte("APK Sig Block 42"))
	le := binary.LittleEndian
	start := i + 16 - int(le.Uint64(b[i-8:])) - 8
	if dir := int(le.Uint32(b[len(b)-22+16:])); dir != i+16 || le.Uint64(b[start:]) != le.Uint64(b[i-8:]) {
		t.Fatalf("the signature is not right before the zip's list (%d, %d)", dir, i+16)
	}
	v := b[start+8+12+4+4:] // size, pair's length and id, signers, signer
	n := int(le.Uint32(v))
	signed, rest := v[4:4+n], v[4+n:]
	sig := rest[4+4+4+4 : 4+4+4+4+256]
	cert, err := x509.ParseCertificate(k.cert)
	if err != nil {
		t.Fatal(err)
	}
	sum := sha256.Sum256(signed)
	if err := rsa.VerifyPKCS1v15(cert.PublicKey.(*rsa.PublicKey), crypto.SHA256, sum[:], sig); err != nil {
		t.Error(err)
	}
}

// A damaged key must be reported, never silently replaced: the app on the phone could not be updated any more.
func TestDamagedAPKKey(t *testing.T) {
	t.Setenv("XDG_CONFIG_HOME", t.TempDir())
	put(t, apkKeyPath(), []byte("nonsense"))
	if _, err := loadApkKey(t.TempDir()); err == nil {
		t.Error("no complaint")
	}
	if b, _ := os.ReadFile(apkKeyPath()); string(b) != "nonsense" {
		t.Error("overwritten")
	}
}
