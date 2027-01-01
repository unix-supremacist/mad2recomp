package main

import (
	"os"
	"strconv"
	"strings"
)

// The registers ebx, ebp, esi and edi belong to the caller of a function. Who uses one saves it with a push and gets it back with a pop. The
// translation does all of that in memory: from XCtx into a C variable, onto the game's stack, the function's own value to XCtx before every
// call, and everything back at the end. That was half of all instructions the program ran.
//
// keepRegisters finds the functions that do nothing else with the caller's value, by following the stack and the four registers through the
// translated C of a module. Such a function never writes the register to XCtx: the save only moves the stack pointer, the pop takes the value
// from XCtx, where it still is, and the function's own value stays in its C variable across calls. XCtx's copy is then the same after the
// function as before, and all other code (the runtime, functions left as they were) works as it did. What is not understood stays as it was.
//
// A callee may also want a register as a hidden argument (the original was built with whole-program optimization) or change one for good.
// Both are worked out for all functions of a module together. Calls through tables and between DLLs follow the normal rules.
//
// For the build: MAD2_KEEP=0: off. MAD2_KEEP=check: a program that checks all of it while it runs (MAD2_KEEP_CHECK in
// source/XRC/include/xrc.h). MAD2_KEEP=NAME[,NAME]: only in these modules.

const keepVersion = "keep 1"

func keepMode() string { return os.Getenv("MAD2_KEEP") }

func keepWanted(module string) bool {
	switch m := keepMode(); m {
	case "0":
		return false
	case "", "1", "check":
		return true
	default:
		return strings.Contains(","+m+",", ","+module+",")
	}
}

// the registers' bits, as in the masks the translator writes (x_sm_, x_fm_)
const (
	keepEBX = 0x08
	keepEBP = 0x10
	keepESI = 0x20
	keepEDI = 0x40
	keepAll = 0x78
)

func keepBit(name string) uint8 {
	switch name {
	case "r_ebx":
		return keepEBX
	case "r_ebp":
		return keepEBP
	case "r_esi":
		return keepESI
	case "r_edi":
		return keepEDI
	}
	return 0
}

func keepPart(name string) uint8 { // half a register: the rest of it stays, and nobody asks for that
	switch name {
	case "bl", "bh", "bx":
		return keepEBX
	case "bp":
		return keepEBP
	case "si":
		return keepESI
	case "di":
		return keepEDI
	}
	return 0
}

func keepName(bit uint8) string {
	return map[uint8]string{keepEBX: "ebx", keepEBP: "ebp", keepESI: "esi", keepEDI: "edi"}[bit]
}

func keepIndex(bit uint8) uint { // its place in a state
	switch bit {
	case keepEBX:
		return 0
	case keepEBP:
		return 1
	case keepESI:
		return 2
	}
	return 3
}

var keepBits = [4]uint8{keepEBX, keepEBP, keepESI, keepEDI}

// a place on the stack: base 0 is the stack pointer at the function's entry (the return address is there), k+1 what item k made of it by
// rounding it down, and n+k+1 (n items) what it is behind call k, which takes off nobody knows how much. The last kind is a variable: where
// two ways meet the stack is the same on both, which ties it to another base (keepFunc.tie).
type keepPos struct{ base, off int32 }

func (p keepPos) add(d int32) keepPos { return keepPos{p.base, p.off + d} }

const (
	keepAdd   = iota // the stack pointer moves by d
	keepCall         // .. by what the called function takes off
	keepFrame        // it becomes ebp + d
	keepRound        // it is rounded down
)

type keepAcc struct { // a stack address in the code
	ebp       bool // from ebp, otherwise from the stack pointer
	off, size int32
}

type keepItem struct { // one instruction of the original, or a label
	mn    string
	jumps []int32
	falls bool
	kind  uint8
	d     int32
	exit  bool // a return or a jump to another function: the stack is as at the entry
	ret   bool
	leave bool
	push  uint8 // the register a push saves, a pop writes
	pop   uint8
	pushO bool // push or pop of something else
	popO  bool
	line  int // the line of the push, the pop, or behind the call
	cl    int // the line of the call itself
	rd    uint8
	wr    uint8
	call  bool   // calls or jumps to ..
	to    uint32 // .. this function (0: only known at run time)
	slot  uint32 // .. what this place of the import table names
	chg   uint8  // what the translator says it changes
	frame bool   // ebp = the stack pointer + frameD
	fd    int32
	accs  []keepAcc
}

type keepGroup struct { // a place where a register is saved
	at    keepPos
	reg   uint8 // 0: something else is put there
	store bool  // somebody else reads it there: the value must be written
}

type keepFunc struct {
	addr      uint32
	file      int
	head, end int // its lines: "... {" and "}"
	items     []keepItem
	entry     int32
	pops      int32    // the bytes of arguments its returns take off (-1: none found, -2: different ones)
	bad       string   // why it is left alone
	ras       []uint32 // the return addresses of its calls
	dead      bool     // never returns
	takes     int32    // what its callers find taken off the stack, also when it ends with a jump to another function (-1: not known)
	in, out   []keepPos
	tied      map[int32]keepPos // the bases that turned out to be another one
	reach     []bool
	groups    []keepGroup
	st        []keepState
	needs     uint8 // incoming registers it uses
	changes   uint8 // registers that are not as before when it returns
	must      uint8 // registers a callee needs from it
	keep      uint8 // the result: never written to XCtx here
	callers   []*keepFunc
	queued    bool
	frameAt   keepPos
}

// two bits each for the registers and the groups: 1 may be the caller's value, 2 may be something else. raw: groups whose place perhaps
// nothing was pushed to yet
type keepState struct {
	regs uint8
	grps uint64
	raw  uint32
}

func (s *keepState) reg(bit uint8) uint8 { return s.regs >> (2 * keepIndex(bit)) & 3 }
func (s *keepState) setReg(bit uint8, v uint8) {
	n := 2 * keepIndex(bit)
	s.regs = s.regs&^(3<<n) | v<<n
}
func (s *keepState) grp(i int) uint8 { return uint8(s.grps >> (2 * uint(i)) & 3) }
func (s *keepState) setGrp(i int, v uint8) {
	n := 2 * uint(i)
	s.grps = s.grps&^(3<<n) | uint64(v)<<n
}

func identByte(c byte) bool {
	return c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' || c == '_'
}

// keepScan: which of the four registers a line of C reads and writes
func keepScan(t string) (rd, wr uint8) {
	for i := 0; ; {
		j := strings.Index(t[i:], "r_e")
		if j < 0 {
			return
		}
		k := i + j
		i = k + 3
		if k+5 > len(t) || k > 0 && identByte(t[k-1]) || k+5 < len(t) && identByte(t[k+5]) {
			continue
		}
		b := keepBit(t[k : k+5])
		if b == 0 {
			continue
		}
		r, w := true, false
		e := k + 5
		for e < len(t) && t[e] == ' ' {
			e++
		}
		rest := t[e:]
		switch {
		case strings.HasPrefix(rest, "=") && !strings.HasPrefix(rest, "=="):
			r, w = false, true
		case len(rest) > 1 && rest[1] == '=' && strings.IndexByte("+-*/%&|^", rest[0]) >= 0,
			strings.HasPrefix(rest, "<<="), strings.HasPrefix(rest, ">>="), strings.HasPrefix(rest, "++"), strings.HasPrefix(rest, "--"):
			w = true
		}
		p := strings.TrimRight(t[:k], " ")
		switch {
		case strings.HasSuffix(p, "&") && !strings.HasSuffix(p, "&&"), strings.HasSuffix(p, "++"), strings.HasSuffix(p, "--"):
			w = true
		case strings.HasSuffix(p, "SET8L("), strings.HasSuffix(p, "SET8H("), strings.HasSuffix(p, "SET16("):
			r, w = false, true // (its other bits stay; nobody asks for them)
		}
		if w && strings.Contains(t[:k], "if (") {
			r = true // may keep the old value
		}
		if r {
			rd |= b
		}
		if w {
			wr |= b
		}
	}
}

// keepNumber reads "0x12u" or "12" at the start of t.
func keepNumber(t string) (int32, bool) {
	n := 0
	for n < len(t) && (t[n] >= '0' && t[n] <= '9' || t[n] >= 'a' && t[n] <= 'f' || t[n] == 'x') {
		n++
	}
	v, err := strconv.ParseUint(t[:n], 0, 32)
	return int32(uint32(v)), err == nil && n > 0
}

// keepAddress reads a stack address: "(XEA_T)(r_esp) + 0x4u;", "(XEA_T)((u32)(r_ebp + r_eax * 4)) - 0x8u;"
func keepAddress(e string) (acc keepAcc, plain, ok bool) {
	i := strings.Index(e, "r_esp")
	if i < 0 {
		acc.ebp = true
		if i = strings.Index(e, "r_ebp"); i < 0 || strings.HasPrefix(e[i+5:], " * ") {
			return acc, false, false
		}
	}
	plain = !strings.Contains(e[i+5:], "r_e") && !strings.Contains(e[:i], "r_e")
	acc.size = 1
	for s := e; ; {
		j := strings.Index(s, " 0x")
		if j < 1 {
			break
		}
		v, _ := keepNumber(s[j+1:])
		if s[j-1] == '-' {
			v = -v
		} else if s[j-1] != '+' {
			return acc, false, false
		}
		acc.off += v
		s = s[j+3:]
	}
	return acc, plain, true
}

func keepArgs(t string) []string { // the arguments of "NAME(a, b, c); ..", with nested parentheses
	var out []string
	d, from := 0, 0
	for i := 0; i < len(t); i++ {
		switch t[i] {
		case '(':
			if d++; d == 1 {
				from = i + 1
			}
		case ')':
			if d--; d == 0 {
				return append(out, strings.TrimSpace(t[from:i]))
			}
		case ',':
			if d == 1 {
				out = append(out, strings.TrimSpace(t[from:i]))
				from = i + 1
			}
		}
	}
	return nil
}
