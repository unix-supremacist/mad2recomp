package main

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
)

// handle applies one SDL event to the UI state (separate from the loop so tests can feed events).
func (u *ui) handle(ev *event) {
	switch ev.typ() {
	case evQuit, evWindowClose:
		fmt.Fprintf(os.Stderr, "mad2launcher: closed by the desktop (event %#x)\n", ev.typ())
		u.quit = true
	case evKeyDown:
		if ev.keyDown() && !ev.keyRepeat() || ev.scancode() == scLeft || ev.scancode() == scRight {
			u.onKey(ev.scancode())
		}
	case evMouseMotion:
		if u.showPhone {
			u.hover = u.phoneAt(ev.mouseX()/scale, ev.mouseY()/scale)
		} else if u.showMods {
			u.hover = u.modAt(ev.mouseX()/scale, ev.mouseY()/scale)
		} else {
			u.hover = u.rowAt(ev.mouseX()/scale, ev.mouseY()/scale)
		}
	case evMouseDown:
		if ev.button() == 1 {
			u.onClick(ev.mouseX()/scale, ev.mouseY()/scale)
		}
	default:
		if sc := u.pads.handle(ev); sc != 0 {
			u.onKey(sc)
		}
	}
}

// startError: the reason without the long path in front, which left no room for it. Windows has the file's name as "%1" in some of its texts.
func startError(err error) string {
	var p *os.PathError
	if !errors.As(err, &p) {
		return err.Error()
	}
	name, why := filepath.Base(p.Path), p.Err.Error()
	if strings.Contains(why, "%1") {
		return strings.ReplaceAll(why, "%1", name)
	}
	return name + ": " + why
}

func wrapText(s string, n int) []string {
	var lines []string
	cur := ""
	var words []string
	for _, w := range strings.Fields(s) {
		for len(w) > n { // a long path
			words, w = append(words, w[:n]), w[n:]
		}
		words = append(words, w)
	}
	for _, w := range words {
		if cur != "" && len(cur)+1+len(w) > n {
			lines = append(lines, cur)
			cur = w
		} else if cur == "" {
			cur = w
		} else {
			cur += " " + w
		}
	}
	if cur != "" {
		lines = append(lines, cur)
	}
	return lines
}

func screenshot(r uintptr, path string) error {
	surf := sdlRenderReadPixels(r, nil)
	if surf == 0 {
		return sdlErr()
	}
	defer sdlDestroySurface(surf)
	if !sdlSaveBMP(surf, cstr(path)) {
		return sdlErr()
	}
	return nil
}

// whyEnded finds the reason in what the game wrote last.
func whyEnded(path string) string {
	b, _ := os.ReadFile(path)
	lines := strings.Split(string(b[max(0, len(b)-4000):]), "\n")
	for i := len(lines) - 1; i >= 0; i-- {
		l := strings.TrimSpace(lines[i])
		if low := strings.ToLower(l); strings.HasPrefix(l, "mad2") && (strings.Contains(low, "failed") || strings.Contains(low, "cannot") || strings.Contains(low, "fatal")) {
			return l[:min(len(l), 150)]
		}
	}
	return ""
}
