package main

import (
	"fmt"
	"regexp"
	"strings"
)

// XRC gives a function a second, short entry when it can prove that it leaves the stack balanced: xd_ADDRESS gets the stack pointer and ecx in
// registers and returns eax, instead of everything through XCtx in both directions. Its proof ends at the module's borders and at calls through
// tables, so two functions of three have the long entry only, and most of all calls went there.
//
// keepRegisters knows more: what functions of other modules take off the stack, and that a return finds its address on it. shorten gives a
// function it has understood the same kind of entry, xs_ADDRESS, if something calls it directly. Its code was translated for the long way and
// takes XCtx for current wherever it did not change a register itself, which the macros see to (XCALLSDK, XRC_RETURN_S and XRC_SWRAP in xrc.h).
// The long entry stays for calls through tables and for the runtime.
//
// For the build: MAD2_SHORT=0: off. Off with MAD2_KEEP=0, too.

const shortVersion = "short 1"

// a direct call by the long entry
var reLong = regexp.MustCompile(`XCALL(X?)(M?)DK\(0x([0-9a-f]{8})u, (\d, \d, )?xf_([0-9a-f]{8}), (\d+)\)`)

// shorten does it for one module, behind keepModule.change. want: also called from other modules.
func (m *keepModule) shorten(want map[uint32]bool) int {
	can := map[uint32]*keepFunc{}
	for _, f := range m.fs {
		if f.bad == "" && f.takes >= 0 && len(f.items) > 1 && strings.HasPrefix(m.texts[f.file][f.head], "void XRC_CC xf_") {
			can[f.addr] = f
		}
	}
	used := make([]map[uint32]bool, len(m.texts)) // by file
	called := map[uint32]bool{}
	for n, ls := range m.texts {
		used[n] = map[uint32]bool{}
		for i, l := range ls {
			if !strings.Contains(l, "DK(0x") {
				continue
			}
			ls[i] = reLong.ReplaceAllStringFunc(l, func(s string) string {
				c := reLong.FindStringSubmatch(s)
				t := hex32(c[3])
				f := can[t]
				if f == nil || c[3] != c[5] {
					return s
				}
				used[n][t], called[t] = true, true
				return fmt.Sprintf("XCALL%s%sSDK(0x%08xu, %sxs_%08x, 0x%x, %s)", c[1], c[2], t, c[4], t, f.takes, c[6])
			})
		}
	}
	done := 0
	for a, f := range can {
		if !called[a] && !want[a] {
			continue
		}
		done++
		ls := m.texts[f.file]
		_, rest, _ := strings.Cut(ls[f.head], "{")
		ls[f.head] = fmt.Sprintf("u32 XRC_CC xs_%08x(XCtx *c, XEA_T e, u32 x_c);\nvoid XRC_CC xf_%08x(XCtx *c) XRC_SWRAP(%08x, 0x%xu)\nu32 XRC_CC xs_%08x(XCtx *c, XEA_T e, u32 x_c) {%s", a, a, a, f.takes, a, rest)
		n := 0
		for i := f.head + 1; i < f.end; i++ {
			switch l := ls[i]; {
			case strings.HasPrefix(l, "    u32 r_eax = c->eax, r_ecx = c->ecx,"):
				ls[i] = strings.Replace(l, "r_ecx = c->ecx,", "r_ecx = x_c,", 1)
				n++
			case strings.HasPrefix(l, "    XEA_T r_esp = c->esp,"):
				ls[i] = strings.Replace(l, "r_esp = c->esp,", "r_esp = e,", 1)
				n++
			case l == "    XRC_PROLOGUE":
				ls[i] = "    XRC_PROLOGUE_D"
				n++
			case strings.Contains(l, "XRC_RETURN"):
				ls[i] = strings.NewReplacer("XRC_RETURN(", "XRC_RETURN_S(", "XRC_RETURNX(", "XRC_RETURNXS(").Replace(l)
			}
		}
		if n != 3 {
			panic(fmt.Sprintf("short: %08x: the beginning of the function is not as expected", a))
		}
	}
	for n, ls := range m.texts {
		var ts []uint32
		for t := range used[n] {
			ts = append(ts, t)
		}
		declare(ls, "functions with a short entry (launcher/short.go)", ts, func(t uint32) string {
			return fmt.Sprintf("u32 XRC_CC xs_%08x(XCtx *c, XEA_T e, u32 x_c);\n", t)
		})
	}
	return done
}
