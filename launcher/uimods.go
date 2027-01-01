package main

import (
	"fmt"
	"os"
	"time"
)

// ---- the Mods page: takes the place of the settings while it is open ----

func (u *ui) modsValue() string {
	if u.showMods || time.Since(u.modsAt) > time.Second {
		n, on := 0, 0
		for _, m := range listMods(u.root) {
			n++
			if m.on {
				on++
			}
		}
		u.modsText, u.modsAt = fmt.Sprintf("%d of %d on [Choose]", on, n), time.Now()
	}
	return u.modsText
}

func (u *ui) toggleMod(i int) {
	if i == len(u.mods) {
		u.showMods, u.modsAt = false, time.Time{}
		return
	}
	if i < 0 || i > len(u.mods) {
		return
	}
	m := &u.mods[i]
	if err := switchMod(u.root, m.id, !m.on); err != nil {
		u.run.setStatus("Could not save the mod list: " + err.Error())
		return
	}
	m.on = !m.on
	if running, _, _ := u.run.snapshot(); running {
		u.run.setStatus("Takes effect at the next start (or use the Mods page of the game's debug menu).")
	}
}

func (u *ui) modAt(x, y float32) int {
	if r := int((y - rowY0) / rowH); x >= 12 && x <= 388 && y >= rowY0 && r <= len(u.mods) {
		return r
	}
	return -1
}

func (u *ui) modsKey(sc uint32) {
	n := len(u.mods) + 1
	switch sc {
	case scUp:
		u.modSel = (u.modSel + n - 1) % n
	case scDown, scTab:
		u.modSel = (u.modSel + 1) % n
	case scLeft, scRight:
		if u.modSel < len(u.mods) {
			u.toggleMod(u.modSel)
		}
	case scReturn, scKpEnter, scSpace:
		u.toggleMod(u.modSel)
	case scEscape, scHome:
		u.toggleMod(len(u.mods))
	}
}

func (u *ui) drawMods() {
	g := u.g
	for i := 0; i <= len(u.mods); i++ {
		y := float32(rowY0 + i*rowH)
		if i == u.modSel || i == u.hover {
			g.color(44, 52, 70)
			g.fill(12, y, 376, rowH-1)
		}
		if i == u.modSel {
			g.color(240, 200, 90)
			g.outline(12, y, 376, rowH-1)
		}
		g.color(225, 228, 238)
		if i == len(u.mods) {
			g.text(20, y+3, "Back")
			continue
		}
		m := u.mods[i]
		if len(m.name) > 32 {
			m.name = m.name[:32]
		}
		g.text(20, y+3, m.name)
		if m.on {
			g.color(120, 210, 150)
		}
		g.text(valX1-40, y+3, onoff(m.on))
	}
	g.color(150, 155, 170)
	for i, line := range wrapText("Mods change or show things while the game runs. All are off at first. In the game, the key left of 1 opens the menu with each mod's own settings.", 47) {
		g.text(12, float32(rowY0+(len(u.mods)+1)*rowH+12+i*10), line)
	}
}

func (u *ui) onKey(sc uint32) {
	if u.showPhone {
		u.phoneKey(sc)
		return
	}
	if u.showMods {
		u.modsKey(sc)
		return
	}
	running, _, _ := u.run.snapshot()
	switch sc {
	case scUp:
		u.sel = (u.sel + nRows - 1) % nRows
	case scDown, scTab:
		u.sel = (u.sel + 1) % nRows
	case scLeft, scRight:
		if u.sel == rPlay || u.sel == rDemo {
			u.sel = rPlay + rDemo - u.sel
		} else if !running {
			d := 1
			if sc == scLeft {
				d = -1
			}
			u.adjust(u.sel, d)
		}
	case scReturn, scKpEnter, scSpace:
		if isButton(u.sel) {
			u.activate(u.sel)
		} else if s := u.missingUpscaler(u.sel); s != nil && !running {
			u.getUpscaler(s)
		} else if !running {
			u.adjust(u.sel, 1)
		}
	case scHome:
		u.sel = rPlay
	case scEscape:
		u.run.mu.Lock()
		busy := u.run.busy
		u.run.mu.Unlock()
		if busy { // Esc, or View on a controller, while a game is being made ready: the window's own button still closes it
			u.run.setStatus("Not closed: the game is still being made ready")
			return
		}
		fmt.Fprintln(os.Stderr, "mad2launcher: closed with Esc or a controller's View button")
		u.quit = true
	}
}

func isButton(row int) bool { return row == rMods || row >= rDir && row != rStory }

func (u *ui) onClick(x, y float32) {
	if u.showPhone {
		if i := u.phoneAt(x, y); i >= 0 {
			u.phoneSel = i
			u.phoneActivate(i)
		}
		return
	}
	if u.showMods {
		if i := u.modAt(x, y); i >= 0 {
			u.modSel = i
			u.toggleMod(i)
		}
		return
	}
	row := u.rowAt(x, y)
	if row < 0 {
		return
	}
	u.sel = row
	running, _, _ := u.run.snapshot()
	switch {
	case isButton(row):
		u.activate(row)
	case x < valX0 && !running && u.missingUpscaler(row) != nil:
		u.getUpscaler(u.missingUpscaler(row))
	default:
		if !running && x >= valX0 {
			if x < (valX0+valX1)/2 {
				u.adjust(row, -1)
			} else {
				u.adjust(row, 1)
			}
		}
	}
}

func (u *ui) draw() {
	g := u.g
	running, el, status := u.run.snapshot()
	g.color(22, 25, 32)
	sdlRenderClear(g.r)

	// title (drawn at 3x)
	sdlSetRenderScale(g.r, 3, 3)
	g.color(240, 200, 90)
	g.text(12.0/1.5, 10.0/1.5, "MADAGASCAR 2 RECOMP")
	sdlSetRenderScale(g.r, scale, scale)
	g.color(150, 155, 170)
	g.text(12, 25, versionText())

	if u.showPhone {
		u.drawPhone(status)
		return
	}
	if u.showMods {
		u.drawMods()
		sdlRenderPresent(g.r)
		return
	}
	button := func(row int, x, w float32, label string, r, gr, b uint8) {
		g.color(r, gr, b)
		g.fill(x, playY, w, playH)
		g.color(255, 255, 255)
		g.text(x+w/2-float32(len(label)*4), playY+8, label)
		if row == u.sel || row == u.hover {
			g.outline(x, playY, w, playH)
		}
	}
	u.run.mu.Lock()
	busy, blocked := u.run.busy, u.run.installing
	u.run.mu.Unlock()
	switch {
	case running:
		button(rPlay, 12, 376, fmt.Sprintf("STOP  (running %02d:%02d)", int(el.Minutes()), int(el.Seconds())%60), 170, 70, 60)
	case busy:
		button(rPlay, 12, 376, "PREPARING...", 60, 140, 90)
	case blocked:
		button(rPlay, 12, btnW, "LAUNCH", 60, 66, 80)
		button(rDemo, demoX, btnW, "LAUNCH DEMO", 60, 66, 80)
	default:
		button(rPlay, 12, btnW, "LAUNCH", 60, 140, 90)
		button(rDemo, demoX, btnW, "LAUNCH DEMO", 60, 110, 160)
	}

	for i := 0; i < rPlay; i++ {
		y := float32(rowY0 + i*rowH)
		active := i == u.sel || i == u.hover
		if active {
			g.color(44, 52, 70)
			g.fill(12, y, 376, rowH-1)
		}
		if i == u.sel {
			g.color(240, 200, 90)
			g.outline(12, y, 376, rowH-1)
		}
		dim := running
		if dim {
			g.color(110, 114, 126)
		} else {
			g.color(225, 228, 238)
		}
		g.text(20, y+3, rowLabels[i])
		v := u.value(i)
		if i == rDir || i == rDest || i == rFirst || i == rExtra {
			g.text(valX0, y+3, v)
			g.color(150, 155, 170)
			g.text(valX1-float32(len("[Browse]")*8), y+3, "[Browse]")
		} else {
			s := "< " + v + " >"
			if isButton(i) {
				s = v
			}
			g.text((valX0+valX1)/2-float32(len(s)*4), y+3, s)
		}
	}

	if status != "" {
		g.color(235, 220, 150)
		for i, line := range wrapText(status, 47) {
			if i >= 3 {
				break
			}
			g.text(12, float32(playY+30+i*10), line)
		}
	}
	g.color(110, 114, 126)
	hint := "Up/Down, Left/Right, Enter, Esc"
	if n := u.pads.name(); n != "" {
		hint = "D-pad, A: select, View: quit  (" + shorten(n, 16) + ")"
	}
	if u.pads.bad && !u.pads.on {
		hint = "A controller does not answer: switch it off and on again"
	}
	g.text(12, playY+60, hint)
	sdlRenderPresent(g.r)
}
