package main

// Minimal SDL3 bindings through purego (no cgo): just what the launcher draws and reads.

import (
	"encoding/binary"
	"errors"
	"fmt"
	"runtime"
	"unsafe"

	"github.com/ebitengine/purego"
)

type fRect struct{ X, Y, W, H float32 }
type iRect struct{ X, Y, W, H int32 }

// SDL_Event is a 128-byte union; only a few fields are read, at the SDL3 offsets.
type event [128]byte

func (e *event) typ() uint32      { return binary.LittleEndian.Uint32(e[0:]) }
func (e *event) scancode() uint32 { return binary.LittleEndian.Uint32(e[24:]) } // keyboard events
func (e *event) keyDown() bool    { return e[36] != 0 }
func (e *event) keyRepeat() bool  { return e[37] != 0 }
func (e *event) button() uint8    { return e[24] } // mouse button events
func (e *event) mouseX() float32  { return f32(e[28:]) }
func (e *event) mouseY() float32  { return f32(e[32:]) }
func f32(b []byte) float32        { return *(*float32)(unsafe.Pointer(&b[0])) }

const (
	evQuit        = 0x100
	evWindowClose = 0x210
	evKeyDown     = 0x300
	evMouseMotion = 0x400
	evMouseDown   = 0x401

	initVideo = 0x20

	scUp, scDown, scLeft, scRight = 82, 81, 80, 79
	scReturn, scKpEnter, scSpace  = 40, 88, 44
	scEscape, scTab, scHome       = 41, 43, 74
)

var (
	sdlInit                  func(flags uint32) bool
	sdlQuit                  func()
	sdlInitSubSystem         func(flags uint32) bool
	sdlQuitSubSystem         func(flags uint32)
	sdlSetHint               func(name, value *byte) bool
	sdlOpenGamepad           func(id uint32) uintptr
	sdlCloseGamepad          func(pad uintptr)
	sdlGetGamepadName        func(pad uintptr) *byte
	sdlGetError              func() *byte
	sdlGetDisplayForWindow   func(win uintptr) uint32
	sdlGetCurrentDisplayMode func(id uint32) *byte
	sdlGetDisplays           func(count *int32) *uint32
	sdlGetDisplayName        func(id uint32) uintptr
	sdlGetDisplayBounds      func(id uint32, rc *iRect) bool
	sdlFree                  func(p unsafe.Pointer)
	sdlCreateWindow          func(title *byte, w, h int32, flags uint64) uintptr
	sdlDestroyWindow         func(w uintptr)
	sdlCreateRenderer        func(w uintptr, name *byte) uintptr
	sdlDestroyRenderer       func(r uintptr)
	sdlSetRenderDrawColor    func(r uintptr, red, g, b, a uint8) bool
	sdlRenderClear           func(r uintptr) bool
	sdlRenderFillRect        func(r uintptr, rc *fRect) bool
	sdlRenderRect            func(r uintptr, rc *fRect) bool
	sdlRenderDebugText       func(r uintptr, x, y float32, s *byte) bool
	sdlRenderPresent         func(r uintptr) bool
	sdlSetRenderScale        func(r uintptr, sx, sy float32) bool
	sdlPollEvent             func(ev *event) bool
	sdlWaitEventTimeout      func(ev *event, ms int32) bool
	sdlShowOpenFolderDialog  func(cb uintptr, userdata uintptr, window uintptr, def *byte, many bool)
	sdlRenderReadPixels      func(r uintptr, rc *iRect) uintptr
	sdlSaveBMP               func(surface uintptr, file *byte) bool
	sdlDestroySurface        func(s uintptr)
)

func loadSDL() error {
	lib, err := openSDL()
	if err != nil {
		return fmt.Errorf("cannot load SDL3 (install it, or set SDL3_LIB): %w", err)
	}
	reg := func(fn any, name string) { purego.RegisterLibFunc(fn, lib, name) }
	reg(&sdlInit, "SDL_Init")
	reg(&sdlQuit, "SDL_Quit")
	reg(&sdlInitSubSystem, "SDL_InitSubSystem")
	reg(&sdlQuitSubSystem, "SDL_QuitSubSystem")
	reg(&sdlSetHint, "SDL_SetHint")
	reg(&sdlOpenGamepad, "SDL_OpenGamepad")
	reg(&sdlCloseGamepad, "SDL_CloseGamepad")
	reg(&sdlGetGamepadName, "SDL_GetGamepadName")
	reg(&sdlGetError, "SDL_GetError")
	reg(&sdlGetDisplayForWindow, "SDL_GetDisplayForWindow")
	reg(&sdlGetCurrentDisplayMode, "SDL_GetCurrentDisplayMode")
	reg(&sdlGetDisplays, "SDL_GetDisplays")
	reg(&sdlGetDisplayName, "SDL_GetDisplayName")
	reg(&sdlGetDisplayBounds, "SDL_GetDisplayBounds")
	reg(&sdlFree, "SDL_free")
	reg(&sdlCreateWindow, "SDL_CreateWindow")
	reg(&sdlDestroyWindow, "SDL_DestroyWindow")
	reg(&sdlCreateRenderer, "SDL_CreateRenderer")
	reg(&sdlDestroyRenderer, "SDL_DestroyRenderer")
	reg(&sdlSetRenderDrawColor, "SDL_SetRenderDrawColor")
	reg(&sdlRenderClear, "SDL_RenderClear")
	reg(&sdlRenderFillRect, "SDL_RenderFillRect")
	reg(&sdlRenderRect, "SDL_RenderRect")
	reg(&sdlRenderDebugText, "SDL_RenderDebugText")
	reg(&sdlRenderPresent, "SDL_RenderPresent")
	reg(&sdlSetRenderScale, "SDL_SetRenderScale")
	reg(&sdlPollEvent, "SDL_PollEvent")
	reg(&sdlWaitEventTimeout, "SDL_WaitEventTimeout")
	reg(&sdlShowOpenFolderDialog, "SDL_ShowOpenFolderDialog")
	reg(&sdlRenderReadPixels, "SDL_RenderReadPixels")
	reg(&sdlSaveBMP, "SDL_SaveBMP")
	reg(&sdlDestroySurface, "SDL_DestroySurface")
	return nil
}

func sdlErr() error {
	p := sdlGetError()
	if p == nil {
		return errors.New("unknown SDL error")
	}
	return errors.New(goString(uintptr(unsafe.Pointer(p))))
}

// goString reads a NUL-terminated C string.
func goString(p uintptr) string {
	if p == 0 {
		return ""
	}
	n := 0
	for *(*byte)(unsafe.Add(unsafe.Pointer(nil), p+uintptr(n))) != 0 {
		n++
	}
	return string(unsafe.Slice((*byte)(unsafe.Add(unsafe.Pointer(nil), p)), n))
}

func cstr(s string) *byte {
	b := append([]byte(s), 0)
	return &b[0]
}

// ---- drawing helpers -------------------------------------------------------

type gfx struct{ r uintptr }

func (g gfx) color(r, gr, b uint8) { sdlSetRenderDrawColor(g.r, r, gr, b, 255) }
func (g gfx) fill(x, y, w, h float32) {
	rc := fRect{x, y, w, h}
	sdlRenderFillRect(g.r, &rc)
}
func (g gfx) outline(x, y, w, h float32) {
	rc := fRect{x, y, w, h}
	sdlRenderRect(g.r, &rc)
}
func (g gfx) text(x, y float32, s string) {
	p := cstr(s)
	sdlRenderDebugText(g.r, x, y, p)
	runtime.KeepAlive(p)
}

// pickFolder opens the system folder dialog; the chosen path (or "") arrives on ch.
func pickFolder(window uintptr, start string, row int, ch chan<- folderPick) {
	cb := purego.NewCallback(func(userdata, filelist uintptr, filter int32) uintptr {
		sel := ""
		if filelist != 0 {
			if first := *(*uintptr)(unsafe.Add(unsafe.Pointer(nil), filelist)); first != 0 {
				sel = goString(first)
			}
		}
		select {
		case ch <- folderPick{row, sel}:
		default:
		}
		return 0
	})
	var def *byte
	if start != "" {
		def = cstr(start)
	}
	sdlShowOpenFolderDialog(cb, 0, window, def, false)
}

// displayRefresh is the refresh rate (Hz, rounded) of the display the window is on, or 0 when unknown.
// SDL_DisplayMode: displayID u32, format u32, w int, h int, pixel_density float, refresh_rate float (offset 20).
func displayRefresh(win uintptr) int {
	m := sdlGetCurrentDisplayMode(sdlGetDisplayForWindow(win))
	if m == nil {
		return 0
	}
	hz := *(*float32)(unsafe.Add(unsafe.Pointer(m), 20))
	if hz < 20 || hz > 1000 {
		return 0
	}
	return int(hz + 0.5)
}

// monitorInfo is one connected display as SDL reports it.
type monitorInfo struct {
	Name       string
	X, Y, W, H int
}

// listMonitors returns SDL's display list in SDL order (nil when SDL cannot enumerate).
func listMonitors() []monitorInfo {
	if sdlGetDisplays == nil {
		return nil
	}
	var n int32
	ids := sdlGetDisplays(&n)
	if ids == nil {
		return nil
	}
	defer sdlFree(unsafe.Pointer(ids))
	var out []monitorInfo
	for i := 0; i < int(n); i++ {
		id := *(*uint32)(unsafe.Add(unsafe.Pointer(ids), 4*i))
		mi := monitorInfo{Name: fmt.Sprintf("Display %d", i+1)}
		if p := sdlGetDisplayName(id); p != 0 {
			if nm := goString(p); nm != "" {
				mi.Name = nm
			}
		}
		var rc iRect
		if sdlGetDisplayBounds(id, &rc) {
			mi.X, mi.Y, mi.W, mi.H = int(rc.X), int(rc.Y), int(rc.W), int(rc.H)
		}
		out = append(out, mi)
	}
	return out
}
