package main

import (
	"bytes"
	"crypto/sha256"
	"fmt"
	"os"
	"strings"
	"testing"

	"mad2launcher/iga"
)

// With MAD1_GAME and MAD2_GOLF_DONOR: prints a checksum for every hole, to see whether a change of the shared code changed the golf course.
func TestGolfHashes(t *testing.T) {
	dir, donor := os.Getenv("MAD1_GAME"), os.Getenv("MAD2_GOLF_DONOR")
	if dir == "" || donor == "" {
		t.Skip("no games given")
	}
	src, err := readGolfSource(mad1File(mad1Levels(dir), "golf.stream"))
	if err != nil {
		t.Fatal(err)
	}
	a, err := iga.Open(donor)
	if err != nil {
		t.Fatal(err)
	}
	defer a.Close()
	var b bytes.Buffer
	for i, e := range a.Entries {
		if strings.HasSuffix(strings.ToLower(e.Name), "level.bld") {
			if err := a.ExtractFile(i, &b); err != nil {
				t.Fatal(err)
			}
		}
	}
	for h := range golfHoles {
		out, lines, err := convertGolf(src, b.Bytes(), h)
		if err != nil {
			t.Fatal(err)
		}
		fmt.Printf("HASH %d %x\n", h, sha256.Sum256(append(out, strings.Join(lines, "\n")...)))
	}
}
