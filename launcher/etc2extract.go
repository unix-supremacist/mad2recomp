package main

import (
	"bytes"

	"mad2launcher/iga"
)

func extractEntryBytes(a *iga.Archive, i int) ([]byte, error) {
	var b bytes.Buffer
	if err := a.ExtractFile(i, &b); err != nil {
		return nil, err
	}
	return b.Bytes(), nil
}
