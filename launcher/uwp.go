package main

import (
	"bytes"
	"crypto"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"crypto/x509/pkix"
	"encoding/binary"
	"encoding/pem"
	"encoding/xml"
	"errors"
	"fmt"
	"math/big"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

// The UWP/Xbox package is written and signed here in Go, without MakeAppx or
// SignTool.  A package is a ZIP64 archive with [Content_Types].xml,
// AppxBlockMap.xml and AppxSignature.p7x.  The signing key and certificate
// stay in the launcher's settings folder (never in git, notes or a package);
// only the public .cer is put beside the package for the console to trust.

const uwpPublisher = "CN=mad2recomp"

type uwpKey struct {
	key      *rsa.PrivateKey
	cert     []byte // DER
	parsed   *x509.Certificate
	fileName string
}

func uwpKeyPath() string { return filepath.Join(stateDir(), "uwp-key.pem") }

func loadUwpKey() (*uwpKey, error) {
	if b, err := os.ReadFile(uwpKeyPath()); err == nil {
		k := &uwpKey{}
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
			return nil, fmt.Errorf("%s is damaged. A new key makes a different publisher: remove the old app on the Xbox first", uwpKeyPath())
		}
		c, err := x509.ParseCertificate(k.cert)
		if err != nil {
			return nil, fmt.Errorf("%s: %v", uwpKeyPath(), err)
		}
		k.parsed = c
		return k, nil
	} else if !os.IsNotExist(err) {
		return nil, err
	}
	k, err := newUwpKey()
	if err != nil {
		return nil, err
	}
	return k, k.save()
}

func newUwpKey() (*uwpKey, error) {
	key, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		return nil, err
	}
	t := &x509.Certificate{
		SerialNumber:          big.NewInt(1),
		Subject:               pkix.Name{CommonName: "mad2recomp"},
		NotBefore:             time.Now().Add(-24 * time.Hour),
		NotAfter:              time.Now().AddDate(5, 0, 0),
		KeyUsage:              x509.KeyUsageDigitalSignature,
		ExtKeyUsage:           []x509.ExtKeyUsage{x509.ExtKeyUsageCodeSigning},
		BasicConstraintsValid: true,
		IsCA:                  false,
	}
	cert, err := x509.CreateCertificate(rand.Reader, t, t, &key.PublicKey, key)
	if err != nil {
		return nil, err
	}
	c, err := x509.ParseCertificate(cert)
	if err != nil {
		return nil, err
	}
	return &uwpKey{key: key, cert: cert, parsed: c, fileName: "mad2recomp-uwp.cer"}, nil
}

func (k *uwpKey) save() error {
	der, err := x509.MarshalPKCS8PrivateKey(k.key)
	if err != nil {
		return err
	}
	b := append(pem.EncodeToMemory(&pem.Block{Type: "PRIVATE KEY", Bytes: der}), pem.EncodeToMemory(&pem.Block{Type: "CERTIFICATE", Bytes: k.cert})...)
	if err := os.MkdirAll(stateDir(), 0o755); err != nil {
		return err
	}
	tmp := uwpKeyPath() + ".new"
	if err := os.WriteFile(tmp, b, 0o600); err != nil {
		return err
	}
	return os.Rename(tmp, uwpKeyPath())
}

func exportUwpCert(k *uwpKey, path string) error {
	return os.WriteFile(path, k.cert, 0o644)
}

// ---- package writer -----------------------------------------------------------

type appxManifest struct {
	XMLName  xml.Name `xml:"Package"`
	Identity struct {
		Name                  string `xml:"Name,attr"`
		Publisher             string `xml:"Publisher,attr"`
		Version               string `xml:"Version,attr"`
		ProcessorArchitecture string `xml:"ProcessorArchitecture,attr"`
	} `xml:"Identity"`
	Properties struct {
		DisplayName          string `xml:"DisplayName"`
		PublisherDisplayName string `xml:"PublisherDisplayName"`
		Logo                 string `xml:"Logo"`
	} `xml:"Properties"`
	Dependencies struct {
		Target []struct {
			Name             string `xml:"Name,attr"`
			MinVersion       string `xml:"MinVersion,attr"`
			MaxVersionTested string `xml:"MaxVersionTested,attr"`
		} `xml:"TargetDeviceFamily"`
	} `xml:"Dependencies"`
	Applications struct {
		Application []struct {
			Id         string `xml:"Id,attr"`
			Executable string `xml:"Executable,attr"`
			EntryPoint string `xml:"EntryPoint,attr"`
		} `xml:"Application"`
	} `xml:"Applications"`
}

func parseAppxManifest(b []byte) (*appxManifest, error) {
	var m appxManifest
	if err := xml.Unmarshal(b, &m); err != nil {
		return nil, err
	}
	if m.Identity.Name == "" || m.Identity.Publisher == "" || m.Identity.Version == "" {
		return nil, errors.New("manifest has no complete Identity")
	}
	if m.Identity.ProcessorArchitecture != "" && m.Identity.ProcessorArchitecture != "x64" {
		return nil, fmt.Errorf("manifest ProcessorArchitecture is %q, not x64", m.Identity.ProcessorArchitecture)
	}
	if len(m.Applications.Application) == 0 || m.Applications.Application[0].Executable == "" {
		return nil, errors.New("manifest has no Application/Executable")
	}
	return &m, nil
}

func xmlEscape(s string) string {
	r := strings.NewReplacer("&", "&amp;", "<", "&lt;", ">", "&gt;", "\"", "&quot;")
	return r.Replace(s)
}

func uwpZipName(pkg string) string {
	return strings.ReplaceAll(strings.ReplaceAll(pkg, "\\", "/"), "/", "/")
}
func uwpBlockName(pkg string) string {
	return strings.ReplaceAll(strings.ReplaceAll(pkg, "/", "\\"), "\\", "\\")
}

// ---- DER and PKCS#7 -----------------------------------------------------------

func derLen(n int) []byte {
	if n < 0x80 {
		return []byte{byte(n)}
	}
	var t []byte
	for v := n; v > 0; v >>= 8 {
		t = append([]byte{byte(v)}, t...)
	}
	return append([]byte{byte(0x80 | len(t))}, t...)
}
func derTLV(tag byte, parts ...[]byte) []byte {
	n := 0
	for _, p := range parts {
		n += len(p)
	}
	out := make([]byte, 0, 1+len(derLen(n))+n)
	out = append(out, tag)
	out = append(out, derLen(n)...)
	for _, p := range parts {
		out = append(out, p...)
	}
	return out
}
func derSeq(parts ...[]byte) []byte { return derTLV(0x30, parts...) }
func derSetOf(parts ...[]byte) []byte {
	cp := append([][]byte{}, parts...)
	sort.Slice(cp, func(i, j int) bool { return bytes.Compare(cp[i], cp[j]) < 0 })
	return derTLV(0x31, cp...)
}
func derImplicitSet(n int, parts ...[]byte) []byte {
	cp := append([][]byte{}, parts...)
	sort.Slice(cp, func(i, j int) bool { return bytes.Compare(cp[i], cp[j]) < 0 })
	return derTLV(0xa0|byte(n), cp...)
}
func derExplicit(n int, parts ...[]byte) []byte { return derTLV(0xa0|byte(n), parts...) }
func derNull() []byte                           { return []byte{0x05, 0x00} }
func derInt(v int64) []byte {
	if v == 0 {
		return derTLV(0x02, []byte{0})
	}
	var t []byte
	for x := v; x > 0; x >>= 8 {
		t = append([]byte{byte(x)}, t...)
	}
	if t[0]&0x80 != 0 {
		t = append([]byte{0}, t...)
	}
	return derTLV(0x02, t)
}
func derBigInt(v *big.Int) []byte {
	b := v.Bytes()
	if len(b) == 0 {
		b = []byte{0}
	} else if b[0]&0x80 != 0 {
		b = append([]byte{0}, b...)
	}
	return derTLV(0x02, b)
}
func derOctet(b []byte) []byte { return derTLV(0x04, b) }
func derOID(s string) []byte {
	parts := strings.Split(s, ".")
	var nums []int
	for _, p := range parts {
		n := 0
		for _, c := range p {
			n = n*10 + int(c-'0')
		}
		nums = append(nums, n)
	}
	body := []byte{byte(nums[0]*40 + nums[1])}
	for _, v := range nums[2:] {
		chunk := []byte{byte(v & 0x7f)}
		for v >>= 7; v > 0; v >>= 7 {
			chunk = append([]byte{byte((v & 0x7f) | 0x80)}, chunk...)
		}
		body = append(body, chunk...)
	}
	return derTLV(0x06, body)
}
func derAlg(oid string) []byte { return derSeq(derOID(oid), derNull()) }

func uwpBuildP7X(blob []byte, k *uwpKey) ([]byte, error) {
	guid := []byte{0x4b, 0xdf, 0xc5, 0x0a, 0x07, 0xce, 0xe2, 0x4d, 0xb7, 0x6e, 0x23, 0xc8, 0x39, 0xa0, 0x9f, 0xd1}
	sip := derSeq(derOID("1.3.6.1.4.1.311.2.1.30"), derSeq(
		derTLV(0x02, []byte{0x01, 0x01, 0x00, 0x00}),
		derOctet(guid),
		derInt(0), derInt(0), derInt(0), derInt(0), derInt(0),
	))
	msgDig := derSeq(derAlg("2.16.840.1.101.3.4.2.1"), derOctet(blob))
	spcContent := append(sip, msgDig...)
	spcFull := derTLV(0x30, spcContent)
	attrs := [][]byte{
		derSeq(derOID("1.3.6.1.4.1.311.2.1.12"), derSetOf(derSeq())),
		derSeq(derOID("1.2.840.113549.1.9.3"), derSetOf(derOID("1.3.6.1.4.1.311.2.1.4"))),
		derSeq(derOID("1.3.6.1.4.1.311.2.1.11"), derSetOf(derSeq(derOID("1.3.6.1.4.1.311.2.1.21")))),
		derSeq(derOID("1.2.840.113549.1.9.4"), derSetOf(derOctet(sha256Sum(spcContent)))),
	}
	toSign := derSetOf(attrs...)
	h := sha256.Sum256(toSign)
	sig, err := rsa.SignPKCS1v15(rand.Reader, k.key, crypto.SHA256, h[:])
	if err != nil {
		return nil, err
	}
	signerInfo := derSeq(
		derInt(1),
		derSeq(k.parsed.RawIssuer, derBigInt(k.parsed.SerialNumber)),
		derAlg("2.16.840.1.101.3.4.2.1"),
		derImplicitSet(0, attrs...),
		derAlg("1.2.840.113549.1.1.1"),
		derOctet(sig),
	)
	signedData := derSeq(
		derInt(1),
		derSetOf(derAlg("2.16.840.1.101.3.4.2.1")),
		derSeq(derOID("1.3.6.1.4.1.311.2.1.4"), derExplicit(0, spcFull)),
		derExplicit(0, k.cert),
		derSetOf(signerInfo),
	)
	contentInfo := derSeq(derOID("1.2.840.113549.1.7.2"), derExplicit(0, signedData))
	return append([]byte("PKCX"), contentInfo...), nil
}

func sha256Sum(b []byte) []byte {
	h := sha256.Sum256(b)
	return h[:]
}

// ---- signature and package helpers ------------------------------------------

func uwpFindAPPX(p7x []byte) []byte {
	needle := []byte("APPX")
	for start := 4; start < len(p7x); {
		i := bytes.Index(p7x[start:], needle)
		if i < 0 {
			return nil
		}
		i += start
		if i+4+36 <= len(p7x) {
			n := string(p7x[i+4 : i+8])
			if n == "AXPC" || n == "AXCD" || n == "AXCT" || n == "AXBM" {
				return p7x[i:]
			}
		}
		start = i + 1
	}
	return nil
}

func derReadAt(b []byte, off int) (tag byte, val []byte, next int, err error) {
	if off+2 > len(b) {
		return 0, nil, 0, errors.New("truncated DER")
	}
	tag = b[off]
	l := int(b[off+1])
	off += 2
	if l&0x80 != 0 {
		n := l & 0x7f
		if n == 0 || n > 4 || off+n > len(b) {
			return 0, nil, 0, errors.New("bad DER length")
		}
		l = 0
		for i := 0; i < n; i++ {
			l = l<<8 | int(b[off+i])
		}
		off += n
	}
	if l < 0 || off+l > len(b) {
		return 0, nil, 0, errors.New("DER value past end")
	}
	return tag, b[off : off+l], off + l, nil
}

func oidContent(s string) []byte {
	d := derOID(s)
	_, v, _, _ := derReadAt(d, 0)
	return v
}
func asn1OIDEqual(content []byte, dotted string) bool {
	return bytes.Equal(content, oidContent(dotted))
}

// uwpVerifyPKCS7 checks the certificate subject, the signed attributes
// (messageDigest over SpcIndirectDataContent) and the RSA signature.
func uwpVerifyPKCS7(p7x []byte, publisher string) error {
	tag, ci, _, err := derReadAt(p7x, 0)
	if err != nil || tag != 0x30 {
		return errors.New("signature ContentInfo is not a SEQUENCE")
	}
	t, oid, oidEnd, err := derReadAt(ci, 0)
	if err != nil || t != 0x06 || !asn1OIDEqual(oid, "1.2.840.113549.1.7.2") {
		return errors.New("signature is not SignedData")
	}
	t, explicit, _, err := derReadAt(ci, oidEnd)
	if err != nil || t != 0xa0 {
		return errors.New("no SignedData content")
	}
	tag, sd, _, err := derReadAt(explicit, 0)
	if err != nil || tag != 0x30 {
		return errors.New("SignedData is not a SEQUENCE")
	}
	var cert *x509.Certificate
	var signerInfo []byte
	var spcContent []byte
	pos := 0
	for pos < len(sd) {
		tag, v, next, err := derReadAt(sd, pos)
		if err != nil {
			return err
		}
		switch tag {
		case 0xa0:
			t2, _, certEnd, err := derReadAt(v, 0)
			if err != nil || t2 != 0x30 {
				return errors.New("bad certificate in signature")
			}
			cert, err = x509.ParseCertificate(v[:certEnd])
			if err != nil {
				return err
			}
			if cert.Subject.String() != publisher {
				return fmt.Errorf("certificate subject %q is not publisher %q", cert.Subject.String(), publisher)
			}
		case 0x31:
			t2, si, _, err := derReadAt(v, 0)
			if err != nil || t2 != 0x30 {
				return errors.New("bad SignerInfo")
			}
			signerInfo = si
		case 0x30:
			_, oid, oidEnd, err := derReadAt(v, 0)
			if err == nil && asn1OIDEqual(oid, "1.3.6.1.4.1.311.2.1.4") {
				t2, e2, _, err := derReadAt(v, oidEnd)
				if err == nil && t2 == 0xa0 {
					t3, full, _, err := derReadAt(e2, 0)
					if err == nil && t3 == 0x30 {
						spcContent = full
					}
				}
			}
		}
		pos = next
	}
	if cert == nil || signerInfo == nil || spcContent == nil {
		return errors.New("incomplete signed data")
	}
	var signedAttrs, sig []byte
	pos = 0
	field := 0
	for pos < len(signerInfo) {
		tag, v, next, err := derReadAt(signerInfo, pos)
		if err != nil {
			return err
		}
		if tag == 0xa0 {
			signedAttrs = signerInfo[pos:next]
		}
		if tag == 0x04 && field >= 4 {
			sig = v
		}
		field++
		pos = next
	}
	if signedAttrs == nil || sig == nil {
		return errors.New("missing signed attributes or signature")
	}
	set := append([]byte{}, signedAttrs...)
	set[0] = 0x31 // the RSA signature covers the attributes as a SET OF
	h := sha256.Sum256(set)
	pub, ok := cert.PublicKey.(*rsa.PublicKey)
	if !ok {
		return errors.New("certificate is not RSA")
	}
	if err := rsa.VerifyPKCS1v15(pub, crypto.SHA256, h[:], sig); err != nil {
		return fmt.Errorf("signature does not verify: %v", err)
	}
	// messageDigest attribute must equal SHA-256 of SpcIndirectDataContent
	_, av, _, err := derReadAt(signedAttrs, 0)
	if err != nil {
		return err
	}
	foundDigest := false
	for p := 0; p < len(av); {
		_, attr, next, err := derReadAt(av, p)
		if err != nil {
			return err
		}
		_, aoid, aoidEnd, _ := derReadAt(attr, 0)
		if asn1OIDEqual(aoid, "1.2.840.113549.1.9.4") {
			t, setv, _, err := derReadAt(attr, aoidEnd)
			if err == nil && t == 0x31 {
				_, oct, _, err := derReadAt(setv, 0)
				if err != nil || !bytes.Equal(oct, sha256Sum(spcContent)) {
					return errors.New("messageDigest does not match SpcIndirectDataContent")
				}
				foundDigest = true
			}
		}
		p = next
	}
	if !foundDigest {
		return errors.New("no messageDigest attribute")
	}
	return nil
}

// patchUwpPE sets the AppContainer characteristic and subsystem 6.02 in place.
func patchUwpPE(b []byte) error {
	if len(b) < 0x40 || b[0] != 'M' || b[1] != 'Z' {
		return errors.New("not a PE")
	}
	pe := int(binary.LittleEndian.Uint32(b[0x3c:]))
	if pe < 0 || pe+24+72 > len(b) || string(b[pe:pe+4]) != "PE\x00\x00" {
		return errors.New("bad PE header")
	}
	opt := pe + 24
	if binary.LittleEndian.Uint16(b[opt:]) != 0x20b {
		return errors.New("not a PE32+ image")
	}
	le := binary.LittleEndian
	le.PutUint16(b[opt+48:], 6)
	le.PutUint16(b[opt+50:], 2)
	ch := le.Uint16(b[opt+70:])
	le.PutUint16(b[opt+70:], ch|0x1000|0x100) // AppContainer, NX (store apps need both)
	return nil
}
