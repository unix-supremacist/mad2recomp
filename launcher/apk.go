package main

import (
	"archive/zip"
	"bytes"
	"compress/flate"
	"crypto"
	"crypto/aes"
	"crypto/cipher"
	"crypto/pbkdf2"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"crypto/x509/pkix"
	"encoding/asn1"
	"encoding/binary"
	"encoding/pem"
	"errors"
	"fmt"
	"io"
	"math/big"
	"os"
	"path/filepath"
	"time"
)

// Android takes an app only when it is signed, and an update only when it is signed with the same key (otherwise the app has to be
// removed first, and its saved games with it). So the key is with the launcher's settings, not in the program's folder, which is new with every release.
type apkKey struct {
	key  *rsa.PrivateKey
	cert []byte // DER
}

func apkKeyPath() string { return filepath.Join(stateDir(), "android-key.pem") }

func loadApkKey(root string) (*apkKey, error) {
	if b, err := os.ReadFile(apkKeyPath()); err == nil {
		k := &apkKey{}
		for p, rest := pem.Decode(b); p != nil; p, rest = pem.Decode(rest) {
			switch p.Type {
			case "PRIVATE KEY":
				if v, err := x509.ParsePKCS8PrivateKey(p.Bytes); err == nil {
					k.key, _ = v.(*rsa.PrivateKey)
				}
			case "CERTIFICATE":
				k.cert = p.Bytes
			}
		}
		if k.key == nil || k.cert == nil {
			return nil, fmt.Errorf("%s is damaged. Without it a new app cannot replace the one on the phone: bring it back from a copy, or delete it (then remove the app from the phone first; its saved games go too)", apkKeyPath())
		}
		return k, nil
	} else if !os.IsNotExist(err) {
		return nil, err // there but not readable: never make another one over it
	}
	var k *apkKey
	var err error
	old := filepath.Join(root, "build", "android.keystore") // up to rc14, made by Java's keytool
	if b, e := os.ReadFile(old); e == nil {
		if k, err = readPKCS12(b, "android"); err != nil {
			return nil, fmt.Errorf("%s: %v", old, err)
		}
	} else if k, err = newApkKey(); err != nil {
		return nil, err
	}
	return k, k.save()
}

func newApkKey() (*apkKey, error) {
	key, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		return nil, err
	}
	t := &x509.Certificate{SerialNumber: big.NewInt(1), Subject: pkix.Name{CommonName: "recomp"}, NotBefore: time.Now().Add(-24 * time.Hour), NotAfter: time.Now().AddDate(30, 0, 0)}
	cert, err := x509.CreateCertificate(rand.Reader, t, t, &key.PublicKey, key)
	return &apkKey{key, cert}, err
}

func (k *apkKey) save() error {
	der, err := x509.MarshalPKCS8PrivateKey(k.key)
	if err != nil {
		return err
	}
	b := append(pem.EncodeToMemory(&pem.Block{Type: "PRIVATE KEY", Bytes: der}), pem.EncodeToMemory(&pem.Block{Type: "CERTIFICATE", Bytes: k.cert})...)
	if err := os.MkdirAll(stateDir(), 0o755); err != nil {
		return err
	}
	tmp := apkKeyPath() + ".new"
	if err := os.WriteFile(tmp, b, 0o600); err != nil {
		return err
	}
	return os.Rename(tmp, apkKeyPath())
}

// readPKCS12 reads the one key and certificate of a file keytool made (PBES2 with AES-256, as every Java since 2020 writes it).
func readPKCS12(b []byte, password string) (*apkKey, error) {
	type info struct {
		Type    asn1.ObjectIdentifier
		Content asn1.RawValue `asn1:"tag:0,explicit,optional"`
	}
	var pfx struct {
		Version int
		Auth    info
		Mac     asn1.RawValue `asn1:"optional"`
	}
	if _, err := asn1.Unmarshal(b, &pfx); err != nil {
		return nil, err
	}
	var safe []byte
	if _, err := asn1.Unmarshal(pfx.Auth.Content.Bytes, &safe); err != nil {
		return nil, err
	}
	var parts []info
	if _, err := asn1.Unmarshal(safe, &parts); err != nil {
		return nil, err
	}
	k := &apkKey{}
	for _, p := range parts {
		var plain []byte
		if p.Type.Equal(asn1.ObjectIdentifier{1, 2, 840, 113549, 1, 7, 6}) { // encrypted
			var e struct {
				Version int
				Info    struct {
					Type asn1.ObjectIdentifier
					Alg  pkix.AlgorithmIdentifier
					Data asn1.RawValue `asn1:"tag:0,optional"`
				}
			}
			if _, err := asn1.Unmarshal(p.Content.Bytes, &e); err != nil {
				return nil, err
			}
			var err error
			if plain, err = decryptPBES2(e.Info.Alg, e.Info.Data.Bytes, password); err != nil {
				return nil, err
			}
		} else if _, err := asn1.Unmarshal(p.Content.Bytes, &plain); err != nil {
			return nil, err
		}
		var bags []struct {
			ID    asn1.ObjectIdentifier
			Value asn1.RawValue `asn1:"tag:0,explicit"`
			Attr  asn1.RawValue `asn1:"set,optional"`
		}
		if _, err := asn1.Unmarshal(plain, &bags); err != nil {
			return nil, err
		}
		for _, bag := range bags {
			switch bag.ID[len(bag.ID)-1] {
			case 2: // key
				var e struct {
					Alg  pkix.AlgorithmIdentifier
					Data []byte
				}
				if _, err := asn1.Unmarshal(bag.Value.Bytes, &e); err != nil {
					return nil, err
				}
				der, err := decryptPBES2(e.Alg, e.Data, password)
				if err != nil {
					return nil, err
				}
				v, err := x509.ParsePKCS8PrivateKey(der)
				if err != nil {
					return nil, err
				}
				k.key, _ = v.(*rsa.PrivateKey)
			case 3: // certificate
				var c struct {
					ID   asn1.ObjectIdentifier
					Data []byte `asn1:"tag:0,explicit"`
				}
				if _, err := asn1.Unmarshal(bag.Value.Bytes, &c); err != nil {
					return nil, err
				}
				k.cert = c.Data
			}
		}
	}
	if k.key == nil || k.cert == nil {
		return nil, errors.New("no RSA key with a certificate in it")
	}
	return k, nil
}

func decryptPBES2(alg pkix.AlgorithmIdentifier, data []byte, password string) ([]byte, error) {
	var p struct{ KDF, Cipher pkix.AlgorithmIdentifier }
	var kdf struct {
		Salt []byte
		N    int
		Len  int                      `asn1:"optional"`
		PRF  pkix.AlgorithmIdentifier `asn1:"optional"`
	}
	var iv []byte
	if !alg.Algorithm.Equal(asn1.ObjectIdentifier{1, 2, 840, 113549, 1, 5, 13}) {
		return nil, errors.New("encrypted in an old way that is not supported")
	}
	if _, err := asn1.Unmarshal(alg.Parameters.FullBytes, &p); err != nil {
		return nil, err
	}
	if _, err := asn1.Unmarshal(p.KDF.Parameters.FullBytes, &kdf); err != nil {
		return nil, err
	}
	if _, err := asn1.Unmarshal(p.Cipher.Parameters.FullBytes, &iv); err != nil {
		return nil, err
	}
	if !p.Cipher.Algorithm.Equal(asn1.ObjectIdentifier{2, 16, 840, 1, 101, 3, 4, 1, 42}) || !kdf.PRF.Algorithm.Equal(asn1.ObjectIdentifier{1, 2, 840, 113549, 2, 9}) || len(iv) != aes.BlockSize || len(data) == 0 || len(data)%aes.BlockSize != 0 {
		return nil, errors.New("encrypted in a way that is not supported")
	}
	key, err := pbkdf2.Key(sha256.New, password, kdf.Salt, kdf.N, 32)
	if err != nil {
		return nil, err
	}
	c, err := aes.NewCipher(key)
	if err != nil {
		return nil, err
	}
	out := make([]byte, len(data))
	cipher.NewCBCDecrypter(c, iv).CryptBlocks(out, data)
	n := int(out[len(out)-1])
	if n < 1 || n > aes.BlockSize {
		return nil, errors.New("wrong password")
	}
	return out[:len(out)-n], nil
}

// writeAPK packs the files (name in the app, file on the disk; resources.arsc has to come first: Android wants it uncompressed and at a multiple of 4) and signs them.
func writeAPK(to string, files [][2]string, k *apkKey) error {
	var zipped bytes.Buffer
	w := zip.NewWriter(&zipped)
	w.RegisterCompressor(zip.Deflate, func(o io.Writer) (io.WriteCloser, error) { return flate.NewWriter(o, 6) })
	for i, e := range files {
		b, err := os.ReadFile(e[1])
		if err != nil {
			return err
		}
		h := &zip.FileHeader{Name: e[0], Method: zip.Deflate}
		if e[0] == "resources.arsc" {
			if h.Method = zip.Store; i != 0 {
				return errors.New("resources.arsc has to be the first file")
			}
		}
		o, err := w.CreateHeader(h)
		if err != nil {
			return err
		}
		if _, err := o.Write(b); err != nil {
			return err
		}
	}
	if err := w.Close(); err != nil {
		return err
	}
	out, err := signAPK(zipped.Bytes(), k)
	if err != nil {
		return err
	}
	return os.WriteFile(to, out, 0o644)
}

// withLen puts the length (4 bytes) before the joined parts, as the signature's format has it everywhere.
func withLen(parts ...[]byte) []byte {
	b := bytes.Join(parts, nil)
	return append(binary.LittleEndian.AppendUint32(nil, uint32(len(b))), b...)
}

// signAPK adds the APK Signature Scheme v2 (enough from Android 7 on; the app needs 10) to a zip without a comment:
// https://source.android.com/docs/security/features/apksigning/v2
func signAPK(z []byte, k *apkKey) ([]byte, error) {
	const rsaSHA256 = 0x0103
	end := len(z) - 22
	if end < 0 || binary.LittleEndian.Uint32(z[end:]) != 0x06054b50 {
		return nil, errors.New("not a plain zip")
	}
	dir := int(binary.LittleEndian.Uint32(z[end+16:]))
	if dir > end {
		return nil, errors.New("not a plain zip")
	}
	var sums []byte
	n := uint32(0)
	for _, part := range [][]byte{z[:dir], z[dir:end], z[end:]} { // (the end record as if there were no signature: its offset is where the signature will start)
		for len(part) > 0 {
			c := part[:min(len(part), 1<<20)]
			h := sha256.New()
			h.Write(binary.LittleEndian.AppendUint32([]byte{0xa5}, uint32(len(c))))
			h.Write(c)
			sums, part, n = h.Sum(sums), part[len(c):], n+1
		}
	}
	top := sha256.Sum256(append(binary.LittleEndian.AppendUint32([]byte{0x5a}, n), sums...))
	alg := binary.LittleEndian.AppendUint32(nil, rsaSHA256)
	signed := bytes.Join([][]byte{withLen(withLen(alg, withLen(top[:]))), withLen(withLen(k.cert)), withLen()}, nil)
	hash := sha256.Sum256(signed)
	sig, err := rsa.SignPKCS1v15(rand.Reader, k.key, crypto.SHA256, hash[:])
	if err != nil {
		return nil, err
	}
	pub, err := x509.MarshalPKIXPublicKey(&k.key.PublicKey)
	if err != nil {
		return nil, err
	}
	value := withLen(withLen(withLen(signed), withLen(withLen(alg, withLen(sig))), withLen(pub)))
	pair := append(binary.LittleEndian.AppendUint32(binary.LittleEndian.AppendUint64(nil, uint64(len(value)+4)), 0x7109871a), value...)
	size := binary.LittleEndian.AppendUint64(nil, uint64(len(pair)+8+16))
	block := bytes.Join([][]byte{size, pair, size, []byte("APK Sig Block 42")}, nil)
	last := append([]byte{}, z[end:]...)
	binary.LittleEndian.PutUint32(last[16:], uint32(dir+len(block)))
	return bytes.Join([][]byte{z[:dir], block, z[dir:end], last}, nil), nil
}
