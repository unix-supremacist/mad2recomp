package main

import (
	"archive/zip"
	"fmt"
	"io"
	"os"
	"path"
	"path/filepath"
)

// The source repository has no game material. The release archives have the patch packs in them; for a launcher built from the
// repository they are a download of their own, mad2recomp-patches.zip, to put into the main folder as it is: the launcher unpacks it.
const bundlePattern = "mad2recomp-*.zip"

const bundleHint = "The patch packs are missing: download mad2recomp-patches.zip and put it, still zipped, into %s"

// unpackBundles writes the patches/ part of every bundle in root. A file that is already there with the bundle's size and date is left alone.
func unpackBundles(root string) error {
	zips, _ := filepath.Glob(filepath.Join(root, bundlePattern))
	for _, z := range zips {
		if err := unpackBundle(root, z); err != nil {
			return fmt.Errorf("%s: %w", filepath.Base(z), err)
		}
	}
	return nil
}

// langBundle has the .lang files a player made (tools/ship/make_languages.py), as patches/languages/NAME.lang. It is found in the main folder
// like the other one, next to the AppImage, and in a folder chosen at Extra languages.
const langBundle = "mad2recomp-languages.zip"

func unpackBundle(root, file string) error { return unpackMatching(root, file, "patches/*/*") }

// unpackMatching unpacks a zip that has nothing but files with such names.
func unpackMatching(root, file, pattern string) error {
	r, err := zip.OpenReader(file)
	if err != nil {
		return err
	}
	defer r.Close()
	for _, e := range r.File {
		if e.FileInfo().IsDir() {
			continue
		}
		if ok, _ := path.Match(pattern, e.Name); !ok || !filepath.IsLocal(e.Name) || !e.Mode().IsRegular() {
			return fmt.Errorf("unexpected file %q", e.Name)
		}
		dst := filepath.Join(root, filepath.FromSlash(e.Name))
		if st, err := os.Stat(dst); err == nil && st.Size() == int64(e.UncompressedSize64) && st.ModTime().Unix() == e.Modified.Unix() {
			continue
		}
		if err := unpackEntry(e, dst); err != nil {
			return err
		}
	}
	return nil
}

func unpackEntry(e *zip.File, dst string) error {
	in, err := e.Open()
	if err != nil {
		return err
	}
	defer in.Close()
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return err
	}
	tmp := dst + ".part"
	out, err := os.Create(tmp)
	if err != nil {
		return err
	}
	_, err = io.Copy(out, in) // checks the CRC at the end
	if e2 := out.Close(); err == nil {
		err = e2
	}
	if err == nil {
		err = os.Chtimes(tmp, e.Modified, e.Modified)
	}
	if err == nil {
		err = os.Rename(tmp, dst)
	}
	if err != nil {
		os.Remove(tmp)
	}
	return err
}

func havePacks(root string) bool { return len(installPacks(root)) > 0 }

// prepareInstall is the first half of an install: the patch packs (checked first, so a missing download is not found out after a long
// build), then the game program.
func prepareInstall(root, game string, progress func(int, string), cancel func() bool) (string, error) {
	if err := unpackBundles(root); err != nil {
		return "", err
	}
	if d := besideAppImage(); d != "" && len(missingLanguages(root)) > 0 && exists(filepath.Join(d, langBundle)) {
		if _, err := addLanguages(root, d); err != nil {
			return "", err
		}
	}
	if !havePacks(root) {
		return "", fmt.Errorf(bundleHint, root)
	}
	if err := needLanguages(root); err != nil {
		return "", err
	}
	return ensureRecomp(root, game, progress, cancel)
}
