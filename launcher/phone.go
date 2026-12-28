package main

import (
	"context"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"time"

	"mad2launcher/iga"
)

// The page "Android phone": makes the app from the player's own game and copies app and game to a phone. It takes the place of the settings while it is open.
const (
	pMake = iota
	pSend
	pTool
	pBack
	nPhone
)

const platformTools = "https://developer.android.com/tools/releases/platform-tools"

// findAdb is Google's tool that talks to the phone. Its licence does not let us hand it out.
func findAdb(root string, c Config) string {
	n := "adb" + exeSuffix()
	for _, p := range []string{filepath.Join(c.AdbDir, n), filepath.Join(c.AdbDir, "platform-tools", n), filepath.Join(root, "platform-tools", n)} {
		if c.AdbDir == "" && !strings.HasPrefix(p, root) {
			continue
		}
		if exists(p) {
			return p
		}
	}
	if p := firstTool("adb"); p != "" {
		return p
	}
	if p := filepath.Join(androidSDK(), "platform-tools", n); androidSDK() != "" && exists(p) {
		return p
	}
	return ""
}

// job runs something long beside the window, with its progress in the status line; pressed again it stops.
func (r *runner) job(name string, do func(progress func(int, string), cancel func() bool) (string, error)) {
	r.mu.Lock()
	defer r.mu.Unlock()
	if r.installing && r.jobName == name {
		r.instStop = true
		r.status = "Stopping..."
		return
	}
	if why := r.occupied(); why != "" {
		r.status = why
		return
	}
	r.installing, r.instStop, r.jobName, r.instMsg = true, false, name, "0%"
	go func() {
		msg, err := do(func(p int, now string) {
			r.mu.Lock()
			defer r.mu.Unlock()
			r.instMsg = fmt.Sprintf("%d%%", p)
			if !r.instStop {
				r.status = fmt.Sprintf("%s: %d%%, %s", name, p, now)
			}
		}, func() bool { r.mu.Lock(); defer r.mu.Unlock(); return r.instStop })
		r.mu.Lock()
		defer r.mu.Unlock()
		r.installing, r.jobName, r.instMsg = false, "", ""
		switch {
		case errors.Is(err, iga.ErrCancelled) || errors.Is(err, context.Canceled):
			r.status = "Stopped. The next time it goes on where it was."
		case err != nil:
			r.status = name + " failed: " + err.Error()
		default:
			r.status = msg
		}
	}()
}

const jobMake, jobSend = "Making the app", "Copying to the phone"

func (u *ui) phoneValue(row int) string {
	u.run.mu.Lock()
	job, msg := u.run.jobName, u.run.instMsg
	u.run.mu.Unlock()
	apk := apkPath(u.root, "arm64-v8a")
	switch row {
	case pMake:
		if job == jobMake {
			return "[Stop] " + msg
		}
		if st, err := os.Stat(apk); err == nil {
			return "[Make again]  made " + st.ModTime().Format("2 Jan 15:04")
		}
		return "[Make]"
	case pSend:
		if job == jobSend {
			return "[Stop] " + msg
		}
		return "[Send]"
	case pTool:
		if time.Since(u.adbAt) > 2*time.Second {
			u.adb, u.adbAt = findAdb(u.root, u.cfg), time.Now()
		}
		if u.adb == "" {
			return "not found [Browse]"
		}
		return shorten(u.adb, 24) + " [Browse]"
	}
	return ""
}

func (u *ui) phoneActivate(row int) {
	root, c := u.root, u.cfg
	switch row {
	case pMake:
		u.run.job(jobMake, func(progress func(int, string), cancel func() bool) (string, error) {
			err := buildRecomp(root, installSource(root, c), "", "arm64-v8a", 0, progress, cancel)
			return "The app is ready. Connect the phone and press Send.", err
		})
	case pSend:
		u.run.job(jobSend, func(progress func(int, string), cancel func() bool) (string, error) {
			err := toPhone(root, "arm64-v8a", c, progress, cancel)
			return "Ready: start Mad2 Recomp on the phone.", err
		})
	case pTool:
		pickFolder(u.win, c.AdbDir, rPhone, u.folder)
	case pBack:
		u.showPhone = false
	}
}

func (u *ui) phoneAt(x, y float32) int {
	if r := int((y - rowY0) / rowH); x >= 12 && x <= 388 && y >= rowY0 && r < nPhone {
		return r
	}
	return -1
}

func (u *ui) phoneKey(sc uint32) {
	switch sc {
	case scUp:
		u.phoneSel = (u.phoneSel + nPhone - 1) % nPhone
	case scDown, scTab:
		u.phoneSel = (u.phoneSel + 1) % nPhone
	case scReturn, scKpEnter, scSpace:
		u.phoneActivate(u.phoneSel)
	case scEscape, scHome:
		u.showPhone = false
	}
}

func (u *ui) drawPhone(status string) {
	g := u.g
	for i, label := range []string{"Make the app", "Send app and game", "Google's adb tool", "Back"} {
		y := float32(rowY0 + i*rowH)
		if i == u.phoneSel || i == u.hover {
			g.color(44, 52, 70)
			g.fill(12, y, 376, rowH-1)
		}
		if i == u.phoneSel {
			g.color(240, 200, 90)
			g.outline(12, y, 376, rowH-1)
		}
		g.color(225, 228, 238)
		g.text(20, y+3, label)
		v := u.phoneValue(i)
		g.text(valX1-float32(len(v)*8), y+3, v)
	}
	y := float32(rowY0 + nPhone*rowH + 10)
	para := func(s string) {
		for _, l := range wrapText(s, 47) {
			g.text(12, y, l)
			y += 10
		}
		y += 6
	}
	g.color(150, 155, 170)
	para("The game as an app, made from your own copy on this computer. The phone needs Android 10 or newer, a 64-bit ARM processor, Vulkan 1.3 and about 5 GB of space.")
	para("1. Install the game here first, then press Make.")
	para("2. On the phone: Settings > About phone, tap the build number seven times, then switch on USB debugging in the developer options.")
	para("3. Connect it by USB, allow this computer on its screen, and press Send. Later only what changed is copied. Saved games on the phone stay; removing the app deletes them.")
	if u.adb == "" {
		g.color(235, 150, 110)
		para("Google's adb tool is missing. Download \"SDK Platform-Tools\", unpack it and choose its folder above: " + platformTools)
	}
	if status != "" {
		g.color(235, 220, 150)
		para(status)
	}
	sdlRenderPresent(g.r)
}
