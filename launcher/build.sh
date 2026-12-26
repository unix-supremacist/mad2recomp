#!/bin/sh
# Build the launcher (pure Go, no cgo). Uses the module cache; set GOPROXY to fetch purego if it is missing.
cd "$(dirname "$0")" && CGO_ENABLED=0 go build -trimpath -ldflags='-s -w' -o mad2launcher .
