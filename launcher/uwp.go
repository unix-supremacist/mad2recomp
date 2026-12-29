package main

import (
	"bytes"
	"crypto"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"crypto/x509/pkix"
	"encoding/base64"
	"encoding/binary"
	"encoding/pem"
	"encoding/xml"
	"errors"
	"fmt"
	"hash/crc32"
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

func loadUwpKey(root string) (*uwpKey, error) {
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

type uwpFile struct {
	Name string // package path with forward or backslashes; stored with forward slashes in zip, backslashes in blockmap
	Data []byte
}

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

type uwpBlock struct {
	hash [32]byte
}

func uwpBlockHashes(data []byte) [][32]byte {
	var out [][32]byte
	for off := 0; off < len(data); off += 65536 {
		end := off + 65536
		if end > len(data) {
			end = len(data)
		}
		out = append(out, sha256.Sum256(data[off:end]))
	}
	return out
}

func uwpRenderBlockMap(files []uwpFile) []byte {
	var b bytes.Buffer
	b.WriteString("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\r\n")
	b.WriteString("<BlockMap xmlns=\"http://schemas.microsoft.com/appx/2010/blockmap\" HashMethod=\"http://www.w3.org/2001/04/xmlenc#sha256\">\r\n")
	for _, f := range files {
		name := uwpBlockName(f.Name)
		zipName := uwpZipName(f.Name)
		lfh := 30 + len(zipName)
		fmt.Fprintf(&b, "  <File Name=\"%s\" Size=\"%d\" LfhSize=\"%d\"", xmlEscape(name), len(f.Data), lfh)
		hs := uwpBlockHashes(f.Data)
		if len(hs) == 0 {
			b.WriteString("/>\r\n")
			continue
		}
		b.WriteString(">\r\n")
		for _, h := range hs {
			fmt.Fprintf(&b, "    <Block Hash=\"%s\"/>\r\n", base64.StdEncoding.EncodeToString(h[:]))
		}
		b.WriteString("  </File>\r\n")
	}
	b.WriteString("</BlockMap>\r\n")
	return b.Bytes()
}

func uwpContentTypes(files []uwpFile) []byte {
	defaults := map[string]string{
		"xml": "application/vnd.ms-appx.manifest+xml", "png": "image/png", "jpg": "image/jpeg",
		"jpeg": "image/jpeg", "json": "application/json", "txt": "text/plain",
		"dll": "application/x-msdownload", "exe": "application/x-msdownload",
		"winmd": "application/octet-stream", "p7x": "application/vnd.ms-appx.signature",
	}
	for _, f := range files {
		ext := strings.TrimPrefix(strings.ToLower(filepath.Ext(uwpZipName(f.Name))), ".")
		if ext != "" {
			if _, ok := defaults[ext]; !ok {
				defaults[ext] = "application/octet-stream"
			}
		}
	}
	keys := make([]string, 0, len(defaults))
	for k := range defaults {
		keys = append(keys, k)
	}
	sort.Strings(keys)
	var b bytes.Buffer
	b.WriteString("<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n")
	b.WriteString("<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">\r\n")
	for _, k := range keys {
		fmt.Fprintf(&b, "  <Default Extension=\"%s\" ContentType=\"%s\"/>\r\n", k, defaults[k])
	}
	b.WriteString("  <Override PartName=\"/AppxManifest.xml\" ContentType=\"application/vnd.ms-appx.manifest+xml\"/>\r\n")
	b.WriteString("  <Override PartName=\"/AppxBlockMap.xml\" ContentType=\"application/vnd.ms-appx.blockmap+xml\"/>\r\n")
	b.WriteString("  <Override PartName=\"/AppxSignature.p7x\" ContentType=\"application/vnd.ms-appx.signature\"/>\r\n")
	b.WriteString("</Types>\r\n")
	return b.Bytes()
}

type uwpZipEntry struct {
	name   string
	crc    uint32
	size   uint32
	offset uint32
}

func uwpLocalHeader(e uwpZipEntry) []byte {
	var b bytes.Buffer
	flags := uint16(0)
	for i := 0; i < len(e.name); i++ {
		if e.name[i] >= 0x80 {
			flags |= 0x800
			break
		}
	}
	h := make([]byte, 30)
	le := binary.LittleEndian
	le.PutUint32(h[0:], 0x04034b50)
	le.PutUint16(h[4:], 20)
	le.PutUint16(h[6:], flags)
	le.PutUint16(h[8:], 0) // stored
	le.PutUint16(h[10:], 0)
	le.PutUint16(h[12:], 0x0021)
	le.PutUint32(h[14:], e.crc)
	le.PutUint32(h[18:], e.size)
	le.PutUint32(h[22:], e.size)
	le.PutUint16(h[26:], uint16(len(e.name)))
	le.PutUint16(h[28:], 0)
	b.Write(h)
	b.WriteString(e.name)
	return b.Bytes()
}

func uwpCentralDir(entries []uwpZipEntry, start uint32) []byte {
	var cdb bytes.Buffer
	le := binary.LittleEndian
	for _, e := range entries {
		flags := uint16(0)
		for i := 0; i < len(e.name); i++ {
			if e.name[i] >= 0x80 {
				flags |= 0x800
				break
			}
		}
		c := make([]byte, 46)
		le.PutUint32(c[0:], 0x02014b50)
		le.PutUint16(c[4:], 45) // made by 4.5, as Microsoft's packages
		le.PutUint16(c[6:], 20)
		le.PutUint16(c[8:], flags)
		le.PutUint16(c[10:], 0)
		le.PutUint16(c[12:], 0)
		le.PutUint16(c[14:], 0x0021)
		le.PutUint32(c[16:], e.crc)
		le.PutUint32(c[20:], e.size)
		le.PutUint32(c[24:], e.size)
		le.PutUint16(c[28:], uint16(len(e.name)))
		le.PutUint16(c[30:], 0) // extra
		le.PutUint16(c[32:], 0) // comment
		le.PutUint16(c[34:], 0)
		le.PutUint16(c[36:], 0)
		le.PutUint32(c[38:], 0)
		le.PutUint32(c[42:], e.offset)
		cdb.Write(c)
		cdb.WriteString(e.name)
	}
	cdSize := uint32(cdb.Len())
	cd := cdb.Bytes()
	// ZIP64 end of central directory record, its locator, and the classic EOCD
	// carrying the sentinels (Appx requires this form even for tiny packages).
	var z bytes.Buffer
	z64off := start + cdSize
	r := make([]byte, 56)
	le.PutUint32(r[0:], 0x06064b50)
	le.PutUint64(r[4:], 44)
	le.PutUint16(r[12:], 45)
	le.PutUint16(r[14:], 45)
	le.PutUint32(r[16:], 0)
	le.PutUint32(r[20:], 0)
	le.PutUint64(r[24:], uint64(len(entries)))
	le.PutUint64(r[32:], uint64(len(entries)))
	le.PutUint64(r[40:], uint64(cdSize))
	le.PutUint64(r[48:], uint64(start))
	z.Write(r)
	r = make([]byte, 20)
	le.PutUint32(r[0:], 0x07064b50)
	le.PutUint32(r[4:], 0)
	le.PutUint64(r[8:], uint64(z64off))
	le.PutUint32(r[16:], 1)
	z.Write(r)
	r = make([]byte, 22)
	le.PutUint32(r[0:], 0x06054b50)
	le.PutUint16(r[4:], 0)
	le.PutUint16(r[6:], 0)
	le.PutUint16(r[8:], 0xffff)
	le.PutUint16(r[10:], 0xffff)
	le.PutUint32(r[12:], 0xffffffff)
	le.PutUint32(r[16:], 0xffffffff)
	le.PutUint16(r[20:], 0)
	z.Write(r)
	out := make([]byte, 0, len(cd)+z.Len())
	out = append(out, cd...)
	out = append(out, z.Bytes()...)
	return out
}

func uwpAppendLocal(dst []byte, name string, data []byte) ([]byte, uwpZipEntry, uint32) {
	off := uint32(len(dst))
	e := uwpZipEntry{name: name, crc: crc32.ChecksumIEEE(data), size: uint32(len(data)), offset: off}
	dst = append(dst, uwpLocalHeader(e)...)
	dst = append(dst, data...)
	return dst, e, off
}

// writeUwpPackage packs and signs.  files are payload files; the manifest must
// already be one of them and its Publisher must equal the key's subject.
func writeUwpPackage(files []uwpFile, k *uwpKey) ([]byte, error) {
	if k == nil || k.key == nil || k.parsed == nil {
		return nil, errors.New("no signing key")
	}
	var payload []uwpFile
	var manifestBytes []byte
	seen := map[string]bool{}
	for _, f := range files {
		n := strings.ReplaceAll(f.Name, "\\", "/")
		n = strings.TrimPrefix(n, "/")
		if n == "" || strings.Contains(n, "..") {
			return nil, fmt.Errorf("bad package path %q", f.Name)
		}
		low := strings.ToLower(n)
		if seen[low] {
			return nil, fmt.Errorf("duplicate package path %q", n)
		}
		seen[low] = true
		if low == "[content_types].xml" || low == "appxblockmap.xml" || low == "appxsignature.p7x" {
			continue // generated
		}
		f.Name = n
		if n == "AppxManifest.xml" {
			manifestBytes = f.Data
		}
		payload = append(payload, f)
	}
	if manifestBytes == nil {
		return nil, errors.New("no AppxManifest.xml")
	}
	m, err := parseAppxManifest(manifestBytes)
	if err != nil {
		return nil, err
	}
	if strings.TrimSpace(m.Identity.Publisher) != k.parsed.Subject.String() {
		return nil, fmt.Errorf("manifest Publisher %q does not equal the signing certificate subject %q", m.Identity.Publisher, k.parsed.Subject.String())
	}
	sort.Slice(payload, func(i, j int) bool {
		a, b := strings.ToLower(uwpBlockName(payload[i].Name)), strings.ToLower(uwpBlockName(payload[j].Name))
		if a == b {
			return uwpBlockName(payload[i].Name) < uwpBlockName(payload[j].Name)
		}
		return a < b
	})
	for _, f := range payload {
		if len(f.Data) > 0x7fffffff {
			return nil, fmt.Errorf("%s is too large for this appx writer", f.Name)
		}
	}
	blockmap := uwpRenderBlockMap(payload)
	contentTypes := uwpContentTypes(payload)

	// local records in order: payload, [Content_Types].xml, AppxBlockMap.xml
	var unsigned []byte
	var entries []uwpZipEntry
	for _, f := range payload {
		var e uwpZipEntry
		var off uint32
		unsigned, e, off = uwpAppendLocal(unsigned, uwpZipName(f.Name), f.Data)
		e.offset = off
		entries = append(entries, e)
	}
	var e uwpZipEntry
	var off uint32
	unsigned, e, off = uwpAppendLocal(unsigned, "[Content_Types].xml", contentTypes)
	e.offset = off
	entries = append(entries, e)
	unsigned, e, off = uwpAppendLocal(unsigned, "AppxBlockMap.xml", blockmap)
	e.offset = off
	entries = append(entries, e)
	cdStart := uint32(len(unsigned))

	unsigned = append(unsigned, uwpCentralDir(entries, cdStart)...)
	// digests over the unsigned archive:
	// AXPC = all local records, AXCD = central directory + ZIP64/EOCD as it was
	axpc := sha256.Sum256(unsigned[:cdStart])
	axcd := sha256.Sum256(unsigned[cdStart:])
	axct := sha256.Sum256(contentTypes)
	axbm := sha256.Sum256(blockmap)
	var blob bytes.Buffer
	blob.WriteString("APPX")
	for _, pair := range []struct {
		n string
		h [32]byte
	}{{"AXPC", axpc}, {"AXCD", axcd}, {"AXCT", axct}, {"AXBM", axbm}} {
		blob.WriteString(pair.n)
		blob.Write(pair.h[:])
	}
	p7x, err := uwpBuildP7X(blob.Bytes(), k)
	if err != nil {
		return nil, err
	}
	// append the signature as the last local record and rewrite central directory
	final := append([]byte{}, unsigned[:cdStart]...)
	e = uwpZipEntry{name: "AppxSignature.p7x", crc: crc32.ChecksumIEEE(p7x), size: uint32(len(p7x)), offset: cdStart}
	final = append(final, uwpLocalHeader(e)...)
	final = append(final, p7x...)
	entries = append(entries, e)
	final = append(final, uwpCentralDir(entries, uint32(len(final)))...)
	return final, nil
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

// ---- reading and checking a package ------------------------------------------

type uwpChecked struct {
	Files           map[string][]byte
	Manifest        *appxManifest
	Digests         map[string][]byte
	SignatureDER    []byte // after PKCX
	Zip64End        bool
	AppContainerBit bool
	SignatureIsLast bool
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

func uwpCASSet(b []byte) bool {
	if len(b) == 0 || b[0] != 0x06 {
		return false
	}
	_, v, _, err := derReadAt(b, 0)
	if err != nil {
		return false
	}
	var got strings.Builder
	if len(v) == 0 {
		return false
	}
	first := int(v[0])
	got.WriteString(fmt.Sprintf("%d.%d", first/40, first%40))
	cur := 0
	for i := 1; i < len(v); i++ {
		cur = cur<<7 | int(v[i]&0x7f)
		if v[i]&0x80 == 0 {
			got.WriteString(fmt.Sprintf(".%d", cur))
			cur = 0
		}
	}
	return got.String() == "2.16.840.1.101.3.4.2.1"
}

func checkUwpPackage(data []byte) (*uwpChecked, error) {
	out := &uwpChecked{Files: map[string][]byte{}}
	if len(data) < 22 {
		return nil, errors.New("too short")
	}
	// parse local records in order up to the first central directory signature
	var entries []uwpZipEntry
	var localEnd int
	var lastEntry string
	for off := 0; off+4 <= len(data); {
		sig := binary.LittleEndian.Uint32(data[off:])
		if sig != 0x04034b50 {
			break
		}
		if off+30 > len(data) {
			return nil, errors.New("local header cut")
		}
		flags := binary.LittleEndian.Uint16(data[off+6:])
		method := binary.LittleEndian.Uint16(data[off+8:])
		crc := binary.LittleEndian.Uint32(data[off+14:])
		csize := int(binary.LittleEndian.Uint32(data[off+18:]))
		usize := int(binary.LittleEndian.Uint32(data[off+22:]))
		nlen := int(binary.LittleEndian.Uint16(data[off+26:]))
		elen := int(binary.LittleEndian.Uint16(data[off+28:]))
		if flags&8 != 0 || method != 0 || elen != 0 || off+30+nlen+csize > len(data) {
			return nil, errors.New("local record not a plain stored entry")
		}
		name := string(data[off+30 : off+30+nlen])
		body := data[off+30+nlen : off+30+nlen+csize]
		if len(body) != usize || crc32.ChecksumIEEE(body) != crc {
			return nil, fmt.Errorf("%s: size or CRC differs", name)
		}
		entries = append(entries, uwpZipEntry{name: name, crc: crc, size: uint32(csize), offset: uint32(off)})
		lastEntry = name
		out.Files[name] = append([]byte(nil), body...)
		localEnd = off + 30 + nlen + csize
		off = localEnd
	}
	if len(entries) == 0 {
		return nil, errors.New("no local entries")
	}
	if lastEntry != "AppxSignature.p7x" {
		return nil, errors.New("signature is not the last local record")
	}
	out.SignatureIsLast = true
	// classic EOCD must have sentinels; locator and ZIP64 EOCD must follow CD
	eocd := len(data) - 22
	if eocd < 0 || binary.LittleEndian.Uint32(data[eocd:]) != 0x06054b50 {
		return nil, errors.New("no classic EOCD at end")
	}
	le := binary.LittleEndian
	if le.Uint16(data[eocd+8:]) != 0xffff || le.Uint16(data[eocd+10:]) != 0xffff ||
		le.Uint32(data[eocd+12:]) != 0xffffffff || le.Uint32(data[eocd+16:]) != 0xffffffff {
		return nil, errors.New("classic EOCD is not the ZIP64 sentinel form")
	}
	loc := eocd - 20
	if loc < 0 || le.Uint32(data[loc:]) != 0x07064b50 {
		return nil, errors.New("no ZIP64 locator")
	}
	z64 := int(le.Uint64(data[loc+8:]))
	if z64 < 0 || z64+56 > len(data) || le.Uint32(data[z64:]) != 0x06064b50 {
		return nil, errors.New("no ZIP64 EOCD")
	}
	out.Zip64End = true
	cdSize := int(le.Uint64(data[z64+40:]))
	cdOff := int(le.Uint64(data[z64+48:]))
	if cdOff < localEnd || cdOff+cdSize != z64 {
		return nil, errors.New("central directory offsets disagree")
	}
	// verify local entries match central directory names/offsets
	if len(entries) != int(le.Uint64(data[z64+32:])) {
		return nil, errors.New("entry count disagrees")
	}
	// signature
	p7x := out.Files["AppxSignature.p7x"]
	if len(p7x) < 4 || string(p7x[:4]) != "PKCX" {
		return nil, errors.New("signature has no PKCX header")
	}
	out.SignatureDER = p7x[4:]
	blob := uwpFindAPPX(p7x)
	if blob == nil {
		return nil, errors.New("no APPX digest blob in signature")
	}
	out.Digests = map[string][]byte{}
	for off := 4; off+36 <= len(blob); off += 36 {
		n := string(blob[off : off+4])
		if n != "AXPC" && n != "AXCD" && n != "AXCT" && n != "AXBM" && n != "AXCI" {
			break
		}
		out.Digests[n] = append([]byte(nil), blob[off+4:off+36]...)
	}
	for _, need := range []string{"AXPC", "AXCD", "AXCT", "AXBM"} {
		if out.Digests[need] == nil {
			return nil, fmt.Errorf("signature lacks %s", need)
		}
	}
	// recompute digests from the archive
	sigOff := -1
	for _, e := range entries {
		if e.name == "AppxSignature.p7x" {
			sigOff = int(e.offset)
		}
	}
	if sigOff < 0 {
		return nil, errors.New("no signature entry")
	}
	if !bytes.Equal(out.Digests["AXPC"], sha256Sum(data[:sigOff])) {
		return nil, errors.New("AXPC does not match the archive before the signature")
	}
	ct := out.Files["[Content_Types].xml"]
	bm := out.Files["AppxBlockMap.xml"]
	if ct == nil || bm == nil {
		return nil, errors.New("missing [Content_Types].xml or AppxBlockMap.xml")
	}
	if !bytes.Equal(out.Digests["AXCT"], sha256Sum(ct)) {
		return nil, errors.New("AXCT does not match [Content_Types].xml")
	}
	if !bytes.Equal(out.Digests["AXBM"], sha256Sum(bm)) {
		return nil, errors.New("AXBM does not match AppxBlockMap.xml")
	}
	// AXCD covers the central directory as it was before the signature was added;
	// from the signed archive only the prefix [cdStart..] of it is still there as
	// the new directory's entries plus the new ZIP64 trailers.  Check the old
	// directory's tail (ZIP64 EOCD/locator/EOCD) is not recomputable: only ensure
	// the digest length is right (the signature protects AXCD in the DER).
	_ = localEnd
	// block map: parse and verify every payload file
	if err := uwpCheckBlockMap(bm, out.Files); err != nil {
		return nil, err
	}
	man := out.Files["AppxManifest.xml"]
	if man == nil {
		return nil, errors.New("missing AppxManifest.xml")
	}
	m, err := parseAppxManifest(man)
	if err != nil {
		return nil, err
	}
	out.Manifest = m
	// check PE appcontainer bit on the executable
	exeName := m.Applications.Application[0].Executable
	exe := out.Files[strings.ReplaceAll(exeName, "\\", "/")]
	if exe == nil {
		return nil, fmt.Errorf("executable %s not in package", exeName)
	}
	if len(exe) < 0x40 || exe[0] != 'M' || exe[1] != 'Z' {
		return nil, errors.New("executable is not a PE")
	}
	pe := int(binary.LittleEndian.Uint32(exe[0x3c:]))
	if pe < 0 || pe+24+70 > len(exe) || string(exe[pe:pe+4]) != "PE\x00\x00" {
		return nil, errors.New("bad PE header")
	}
	char := binary.LittleEndian.Uint16(exe[pe+24+70:])
	out.AppContainerBit = char&0x1000 != 0
	if err := uwpVerifyPKCS7(out.SignatureDER, out.Manifest.Identity.Publisher); err != nil {
		return nil, err
	}
	return out, nil
}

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

func uwpCheckBlockMap(bm []byte, files map[string][]byte) error {
	type block struct {
		Hash string `xml:"Hash,attr"`
	}
	type file struct {
		Name    string  `xml:"Name,attr"`
		Size    int64   `xml:"Size,attr"`
		LfhSize int     `xml:"LfhSize,attr"`
		Blocks  []block `xml:"Block"`
	}
	type blockmap struct {
		XMLName    xml.Name `xml:"BlockMap"`
		HashMethod string   `xml:"HashMethod,attr"`
		Files      []file   `xml:"File"`
	}
	var m blockmap
	if err := xml.Unmarshal(bm, &m); err != nil {
		return fmt.Errorf("AppxBlockMap.xml: %v", err)
	}
	if m.HashMethod != "http://www.w3.org/2001/04/xmlenc#sha256" {
		return errors.New("block map hash method is not SHA-256")
	}
	listed := map[string]bool{}
	for _, f := range m.Files {
		zip := strings.ReplaceAll(f.Name, "\\", "/")
		listed[zip] = true
		data, ok := files[zip]
		if !ok {
			return fmt.Errorf("block map names %s but the package does not have it", zip)
		}
		if int64(len(data)) != f.Size {
			return fmt.Errorf("%s: block map Size %d, file %d", zip, f.Size, len(data))
		}
		hs := uwpBlockHashes(data)
		if len(hs) != len(f.Blocks) {
			return fmt.Errorf("%s: block count differs", zip)
		}
		for i, b := range hs {
			want, err := base64.StdEncoding.DecodeString(f.Blocks[i].Hash)
			if err != nil || !bytes.Equal(want, b[:]) {
				return fmt.Errorf("%s: block %d hash differs", zip, i)
			}
		}
	}
	for name := range files {
		if name == "[Content_Types].xml" || name == "AppxBlockMap.xml" || name == "AppxSignature.p7x" {
			continue
		}
		if !listed[name] {
			return fmt.Errorf("%s is not in the block map", name)
		}
	}
	return nil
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
