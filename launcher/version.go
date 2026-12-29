package main

import "runtime"

// version of the recomp: shown in the launcher and by --version, used for the names of the release archives (tools/ship/make_release.py).
const version = "1.0-beta2-rc18"

func versionText() string {
	if runtime.GOOS == "windows" {
		return version + " Windows" // nobody has played it on a real Windows PC yet (README)
	}
	return version + " Linux"
}
