package main

// Controller support: a pad works the window like the keyboard does. The launcher holds the pads only while it is the thing being used:
// they are let go before a game starts and opened again after it ends, because two programs driving one Steam Controller can hang it.

import (
	"encoding/binary"
	"os"
	"os/exec"
	"time"
	"unsafe"
)

const (
	evPadAxis    = 0x650
	evPadDown    = 0x651
	evPadUp      = 0x652
	evPadAdded   = 0x653
	evPadRemoved = 0x654

	initGamepad = 0x2000

	padSouth, padEast, padBack, padStart = 0, 1, 4, 6
	padUp, padDown, padLeft, padRight    = 11, 12, 13, 14
	axisLeftX, axisLeftY                 = 0, 1

	stickOn, stickOff = 18000, 12000 // of 32767: a direction starts at the first and ends below the second
	repeatFirst       = 400 * time.Millisecond
	repeatNext        = 120 * time.Millisecond
)

func (e *event) which() uint32    { return binary.LittleEndian.Uint32(e[16:]) }
func (e *event) padButton() uint8 { return e[20] } // also the axis number
func (e *event) axisValue() int16 { return int16(binary.LittleEndian.Uint16(e[24:])) }

type gamepads struct {
	on   bool               // SDL's gamepad part is running
	open map[uint32]uintptr // by joystick id
	dir  uint32             // direction held (an arrow scancode), 0 = none
	by   uint8              // what holds it: 0 = a button, else 1 + the stick axis
	next time.Time          // when it repeats
	mute time.Time          // presses before this are ignored

	test  chan bool // a test of the controllers is running
	again time.Time // when to test once more after one that failed
	bad   bool      // the last test failed
}

const padTestTime = 4 * time.Second

// answer says whether the controllers may be opened. A wireless one that has lost its connection (Steam Controller Puck) keeps whoever opens it waiting for
// 5 seconds and more each time, and SDL opens them in the thread that also draws the window. So another process of the launcher opens them first, and only
// when it is through quickly it is done here. check is that test.
func (p *gamepads) answer(check func() bool, now time.Time) bool {
	if p.on {
		return true
	}
	if p.test == nil {
		if now.Before(p.again) {
			return false
		}
		c := make(chan bool, 1)
		p.test = c
		go func() { c <- check() }()
		return false
	}
	select {
	case ok := <-p.test:
		p.test, p.bad = nil, !ok
		if !ok {
			p.again = now.Add(30 * time.Second)
		}
		return ok
	default:
		return false
	}
}

// testPads runs this program with --test-controllers.
func testPads() bool {
	exe, err := os.Executable()
	if err != nil {
		return true
	}
	cmd := exec.Command(exe, "--test-controllers")
	if cmd.Start() != nil {
		return true
	}
	done := make(chan bool, 1)
	go func() { done <- cmd.Wait() == nil }()
	select {
	case ok := <-done:
		return ok
	case <-time.After(padTestTime):
		cmd.Process.Kill() // it ends when the device lets go of it
		return false
	}
}

// openAllPads is what that process does: everything the window would do with them.
func openAllPads() {
	if loadSDL() != nil {
		return
	}
	var p gamepads
	p.start()
	var ev event
	for end := time.Now().Add(300 * time.Millisecond); p.on && time.Now().Before(end); time.Sleep(10 * time.Millisecond) {
		for sdlPollEvent(&ev) {
			p.handle(&ev)
		}
	}
	p.stop()
}

// start opens the gamepad part of SDL. Pads that are connected arrive as "added" events. Failing only means no controller.
func (p *gamepads) start() {
	if p.on || sdlInitSubSystem == nil {
		return
	}
	if v := os.Getenv("MAD2_STEAM_SAFE"); v == "1" { // same switch as run-retail.sh: leave Valve's controllers alone
		sdlSetHint(cstr("SDL_GAMECONTROLLER_IGNORE_DEVICES"), cstr("0x28de/0x1142,0x28de/0x1304"))
		sdlSetHint(cstr("SDL_JOYSTICK_HIDAPI_STEAM"), cstr("0"))
	} else {
		sdlSetHint(cstr("SDL_JOYSTICK_HIDAPI_STEAM"), cstr("1"))
	}
	if sdlInitSubSystem(initGamepad) {
		p.on, p.open = true, map[uint32]uintptr{}
		p.mute = time.Now().Add(700 * time.Millisecond) // a button still held from quitting the game must not start it again
	}
}

// stop lets go of every pad.
func (p *gamepads) stop() {
	p.dir = 0
	if !p.on {
		return
	}
	for _, h := range p.open {
		sdlCloseGamepad(h)
	}
	p.on, p.open = false, nil
	sdlQuitSubSystem(initGamepad)
}

// name is the first open controller's name, "" without one.
func (p *gamepads) name() string {
	for _, h := range p.open {
		if s := goString(uintptr(unsafe.Pointer(sdlGetGamepadName(h)))); s != "" {
			return s
		}
		return "Controller"
	}
	return ""
}

func (p *gamepads) hold(sc uint32, by uint8) uint32 {
	p.dir, p.by, p.next = sc, by, time.Now().Add(repeatFirst)
	return sc
}

// handle turns a pad event into the key it stands for (0 = nothing to do).
func (p *gamepads) handle(ev *event) uint32 {
	switch ev.typ() {
	case evPadAdded:
		if p.on && p.open[ev.which()] == 0 {
			if h := sdlOpenGamepad(ev.which()); h != 0 {
				p.open[ev.which()] = h
			}
		}
	case evPadRemoved:
		if h := p.open[ev.which()]; h != 0 {
			sdlCloseGamepad(h)
			delete(p.open, ev.which())
		}
		p.dir = 0
	case evPadDown:
		if time.Now().Before(p.mute) {
			return 0
		}
		switch ev.padButton() {
		case padUp:
			return p.hold(scUp, 0)
		case padDown:
			return p.hold(scDown, 0)
		case padLeft:
			return p.hold(scLeft, 0)
		case padRight:
			return p.hold(scRight, 0)
		case padSouth, padStart:
			return scReturn
		case padEast:
			return scHome
		case padBack:
			return scEscape
		}
	case evPadUp:
		if b := ev.padButton(); p.by == 0 && b >= padUp && b <= padRight {
			p.dir = 0
		}
	case evPadAxis:
		a, v := ev.padButton(), int(ev.axisValue())
		if a > axisLeftY {
			return 0
		}
		if p.dir != 0 && p.by == a+1 && v > -stickOff && v < stickOff {
			p.dir = 0
		}
		if p.dir != 0 || (v > -stickOn && v < stickOn) {
			return 0
		}
		neg, pos := uint32(scLeft), uint32(scRight)
		if a == axisLeftY {
			neg, pos = scUp, scDown
		}
		if v < 0 {
			return p.hold(neg, a+1)
		}
		return p.hold(pos, a+1)
	}
	return 0
}

// repeat is the held direction again when it is due, else 0.
func (p *gamepads) repeat(now time.Time) uint32 {
	if p.dir == 0 || now.Before(p.next) {
		return 0
	}
	p.next = now.Add(repeatNext)
	return p.dir
}
