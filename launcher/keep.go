package main

import (
	"fmt"
	"os"
	"path/filepath"
	"sort"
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

// parseKeep reads the function whose first line is ls[head]. Only the forms the translator writes are known; anything else sets bad.
func parseKeep(ls []string, head int) *keepFunc {
	f := &keepFunc{head: head, entry: -1, frameAt: keepPos{base: -1}, pops: -1, takes: -1}
	labels := map[string]int32{}
	type fix struct {
		item int
		to   string
	}
	var fixes []fix
	var it *keepItem
	cur, first := -1, "" // the item, the label the function starts at
	alu, aluV := byte(0), int32(0)
	var ea keepAcc
	var eaStack, eaPlain, inTail, inCall, cookie bool
	var start, tailN int32
	var eaConst uint32
	bad := func(why string) {
		if f.bad == "" {
			f.bad = why
		}
	}
	open := func(mn string) {
		f.items = append(f.items, keepItem{mn: mn, falls: mn != "jmp" && mn != "ret" && mn != "int3", line: -1})
		cur = len(f.items) - 1
		it = &f.items[cur]
		alu, eaStack, inTail, inCall, eaConst = 0, false, false, false, 0
	}
	i := head + 1
	for ; i < len(ls) && ls[i] != "}"; i++ {
		l := ls[i]
		if len(l) > 17 && l[4] == '/' && l[5] == '*' && l[15] == ' ' && strings.HasPrefix(l, "    /* ") {
			mn := l[16:]
			if j := strings.IndexByte(mn, ' '); j > 0 {
				mn = mn[:j]
			}
			open(mn)
			// forms that name a register without using its value, or do nothing
			if a := strings.Fields(strings.TrimSuffix(l[16:], "*/")); len(a) == 4 {
				reg, comma := strings.CutSuffix(a[2], ",")
				b, same, part := keepBit("r_"+reg), reg == a[3], keepPart(reg)
				switch {
				case !comma || b|part == 0:
				case same && (mn == "xor" || mn == "sub"), mn == "or" && a[3] == "-1", mn == "and" && a[3] == "0":
					it.chg = b | part // taken out of the reads below
				case b == 0:
				case same && mn == "mov", mn == "lea" && a[3] == "["+reg+"]":
					it.d = -1 // (a filler instruction)
				}
				if mn == "mov" && a[1] == "mov.w" && a[3] == "ss" { // only the reporter of an overwritten stack looks at that
					f.dead = true
				}
			}
			filler, noRead := it.d == -1, it.chg
			it.d, it.chg = 0, 0
			if filler {
				for i+1 < len(ls) && ls[i+1] != "}" && !strings.HasPrefix(ls[i+1], "    /* ") && !strings.HasPrefix(ls[i+1], "L_") {
					i++
				}
				continue
			}
			if noRead != 0 { // the two or three lines of it
				for i+1 < len(ls) && ls[i+1] != "}" && !strings.HasPrefix(ls[i+1], "    /* ") && !strings.HasPrefix(ls[i+1], "L_") {
					i++
				}
				it.wr |= noRead
				continue
			}
			continue
		}
		t := strings.TrimLeft(l, " ")
		if t == "" || t == "}" || strings.HasPrefix(t, "/*") {
			continue
		}
		if t[0] == 'L' && (strings.HasPrefix(t, "L_") || strings.HasPrefix(t, "LX_")) {
			if j := strings.IndexByte(t, ':'); j > 0 {
				open("")
				labels[t[:j]] = int32(cur)
				continue
			}
		}
		if it == nil { // the declarations
			if strings.HasPrefix(t, "goto ") {
				first = strings.TrimSuffix(t[5:], ";")
			}
			continue
		}
		for s := t; ; {
			j := strings.Index(s, "goto ")
			if j < 0 {
				break
			}
			s = s[j+5:]
			e := strings.IndexByte(s, ';')
			if e < 0 {
				bad("goto")
				break
			}
			fixes = append(fixes, fix{cur, s[:e]})
		}
		// the stack pointer
		switch {
		case strings.HasPrefix(t, "r_esp -= 4; MX32(r_esp) = ("):
			e, ok := strings.CutSuffix(t[len("r_esp -= 4; MX32(r_esp) = ("):], ");")
			if !ok || it.push != 0 || it.pushO || it.pop != 0 || it.popO || strings.Contains(e, "r_esp") {
				bad("push")
				break
			}
			it.d -= 4
			if b := keepBit(e); b != 0 {
				it.push, it.line = b, i
			} else {
				it.pushO = true
				rd, wr := keepScan(e)
				it.rd |= rd
				it.wr |= wr
			}
			continue
		case strings.HasPrefix(t, "{{ r_esp -= 4; MX32(r_esp) = 0x"), // an inlined call
			strings.HasPrefix(t, "r_esp -= 4; MX32(r_esp) = xrc_eflags_pack("):
			it.d -= 4
			it.pushO = true
			continue
		case t == "r_esp -= 4; MX32(r_esp) = x_ip_; }":
			inTail = false
			continue
		case strings.HasPrefix(t, "{ u32 _v = MX32(r_esp); r_esp += 4; "):
			e := t[len("{ u32 _v = MX32(r_esp); r_esp += 4; "):]
			if it.push != 0 || it.pushO || it.pop != 0 || it.popO {
				bad("pop")
				break
			}
			it.d += 4
			if len(e) > 5 && e[5:] == " = (_v); }" && keepBit(e[:5]) != 0 {
				it.pop, it.line = keepBit(e[:5]), i
				continue
			}
			it.popO = true
			if strings.Contains(e, "r_esp") {
				bad("pop esp")
			}
			rd, wr := keepScan(e)
			it.rd |= rd
			it.wr |= wr
			continue
		case strings.HasPrefix(t, "r_esp += 0x"), strings.HasPrefix(t, "r_esp -= 0x"):
			v, ok := keepNumber(t[9:])
			if !ok || !strings.HasSuffix(t, "u;") {
				bad("add esp")
			}
			if t[6] == '-' {
				v = -v
			}
			it.d += v
			continue
		case strings.HasPrefix(t, "{ u32 _a = (r_esp), _b = (0x"):
			v, _ := keepNumber(t[len("{ u32 _a = (r_esp), _b = ("):])
			alu, aluV = 0, v
			for _, op := range []byte{'+', '-', '&'} {
				if strings.HasSuffix(t, "_r = (_a "+string(op)+" _b);") {
					alu = op
				}
			}
			continue
		case t == "r_esp = (_r);":
			switch {
			case alu == '+':
				it.d += aluV
			case alu == '-':
				it.d -= aluV
			case alu == '&' && it.d == 0:
				it.kind = keepRound
			default:
				bad("esp = value")
			}
			continue
		case t == "r_esp = (r_ebp);":
			it.kind, it.d = keepFrame, 0
			continue
		case t == "r_esp = r_ebp; r_ebp = MX32(r_esp); r_esp += 4;":
			it.kind, it.d, it.leave, it.line = keepFrame, 4, true, i
			continue
		case t == "r_esp = (_ea);":
			if !eaStack || !eaPlain {
				bad("lea esp")
			} else if ea.ebp {
				it.kind, it.d = keepFrame, ea.off
			} else {
				it.d += ea.off
			}
			if n := len(it.accs); n > 0 {
				it.accs = it.accs[:n-1] // no address of something in the frame
			}
			continue
		case strings.HasPrefix(t, "{ u32 x_ip_ = MX32(r_esp); r_esp += 4;"):
			inTail, tailN = true, -1
			continue
		case strings.HasPrefix(t, "x_ra_ = "):
			if v, ok := keepNumber(t[len("x_ra_ = "):]); ok {
				f.ras = append(f.ras, uint32(v))
			}
			continue
		case strings.HasSuffix(t, "{ XEA_T x_s_ = r_esp;"):
			inCall, start = true, it.d
			cookie = strings.HasPrefix(t, "if (_a != _b) ")
			continue
		case strings.HasPrefix(t, "r_esp = x_s_ + 0x"):
			if v, _ := keepNumber(t[len("r_esp = x_s_ + "):]); inTail {
				tailN = v
			} else {
				it.d, inCall = start+v, false
			}
			continue
		case strings.HasPrefix(t, "if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x"):
			it.kind, it.d, it.line, inCall = keepCall, 0, i, false
			if start != 0 {
				bad("call after push")
			}
			continue
		case strings.HasPrefix(t, "XRC_INL_RET("):
			a := keepArgs(t)
			if len(a) != 4 {
				bad("inlined return")
				break
			}
			v, _ := keepNumber(a[0])
			it.d += 4 + v
			it.falls = false
			if it.exit { // a jump out of an inlined function comes back here: a call
				if it.exit = false; tailN < 0 {
					it.kind = keepCall // (d and what the called function takes off)
				} else {
					it.d += tailN
				}
			}
			fixes = append(fixes, fix{cur, a[3]})
			continue
		}
		if j := strings.Index(t, "XCALL"); j >= 0 || strings.Contains(t, "XCDK_(") || strings.Contains(t, "XCRDK_(") || strings.Contains(t, "XC_(") || strings.Contains(t, "XCD_(") {
			if j < 0 {
				j = strings.Index(t, "XC")
			}
			a, name := keepArgs(t[j:]), t[j:]
			name = name[:strings.IndexByte(name, '(')]
			if len(a) == 0 || it.call || !inTail && !inCall {
				bad("call")
				continue
			}
			it.call, it.cl = true, i
			if strings.HasPrefix(a[0], "0x") {
				v, _ := keepNumber(a[0])
				it.to, it.chg = uint32(v), keepAll
				if n := strings.TrimSuffix(name, "_"); strings.HasSuffix(n, "DK") {
					if m, err := strconv.Atoi(a[len(a)-1]); err == nil {
						it.chg = uint8(m&1<<3 | m&2<<4 | m&4<<4 | m&8<<1)
					}
				}
			} else {
				rd, _ := keepScan(a[0])
				it.rd |= rd
				if a[0] == "M32(_ea)" {
					it.slot = eaConst
				}
			}
			if k := strings.Index(t, "r_esp = x_s_ + 0x"); k >= 0 { // (a file that went through bind.go)
				v, _ := keepNumber(t[k+len("r_esp = x_s_ + "):])
				it.d, it.kind, inCall = start+v, keepAdd, false
			}
			if cookie { // the overwritten stack is reported, there is no way back
				it.call, it.to, cookie = false, 0, false
			}
			if inTail {
				it.exit = true
			}
			continue
		}
		if strings.Contains(t, "XRC_RETURN") {
			if it.mn == "ret" {
				it.exit, it.ret = true, true
				if a := keepArgs(t[strings.Index(t, "XRC_RETURN"):]); len(a) == 1 {
					v, ok := keepNumber(a[0])
					if !ok || f.pops >= 0 && f.pops != v {
						v = -2 // different ones
					}
					if f.pops != -2 {
						f.pops = v
					}
				}
			}
			continue
		}
		if strings.HasPrefix(t, "switch (") {
			it.ret = true // (marks it: the way out behind it is never taken)
		}
		if j := strings.Index(t, "_ea = "); j >= 0 && strings.HasPrefix(t, "{ ") {
			var ok bool
			eaConst = 0
			if c, found := strings.CutPrefix(t, "{ u32 _ea = (0x"); found && strings.HasSuffix(c, "u);") {
				eaConst = hex32(strings.TrimSuffix(c, "u);"))
			}
			ea, eaPlain, ok = keepAddress(t[j:])
			if eaStack = ok; ok {
				if !ea.ebp {
					ea.off += it.d
				}
				it.accs = append(it.accs, ea)
			}
			rd, _ := keepScan(t[j:])
			it.rd |= rd
			continue
		}
		if j := strings.Index(t, "(_ea"); j >= 0 && eaStack && len(it.accs) > 0 {
			n := int32(16)
			switch p := t[:j]; {
			case p == "" || !identByte(p[len(p)-1]):
				n = 1
			case strings.HasSuffix(p, "8"), strings.HasSuffix(p, "16"), strings.HasSuffix(p, "32"):
				n = 4
			case strings.HasSuffix(p, "64"):
				n = 8
			}
			a := &it.accs[len(it.accs)-1]
			a.size = max(a.size, n)
		}
		if t == "r_ebp = (r_esp);" {
			it.frame, it.fd = true, it.d
			it.wr |= keepEBP
			continue
		}
		if t == "r_ebp = (_ea);" && eaStack && eaPlain && !ea.ebp {
			it.frame, it.fd = true, ea.off
			it.wr |= keepEBP
			continue
		}
		if j := strings.Index(t, "r_esp"); j >= 0 {
			for s := t; ; {
				j := strings.Index(s, "r_esp")
				if j < 0 {
					break
				}
				rest := strings.TrimLeft(s[j+5:], " ")
				if strings.HasPrefix(rest, "=") && !strings.HasPrefix(rest, "==") || len(rest) > 1 && rest[1] == '=' && strings.IndexByte("+-*/&|^", rest[0]) >= 0 ||
					strings.HasPrefix(rest, "++") || strings.HasPrefix(rest, "--") || strings.HasSuffix(strings.TrimRight(s[:j], " "), "&") {
					bad("esp written")
				}
				s = s[j+5:]
			}
			it.accs = append(it.accs, keepAcc{off: it.d, size: 1})
		}
		rd, wr := keepScan(t)
		it.rd |= rd
		it.wr |= wr
		if strings.Contains(t, "xrc_int(") || strings.Contains(t, "XRC_SEG_FS") {
			bad("exception frame")
		}
	}
	f.end = i
	for k := range f.items {
		it := &f.items[k]
		if strings.HasPrefix(it.mn, "j") && it.ret && it.mn != "ret" { // a switch
			it.exit, it.ret, it.call, it.to = false, false, false, 0
		}
		if it.exit && !it.ret && it.mn != "jmp" && it.mn != "ret" && !strings.HasPrefix(it.mn, "j") {
			bad("jump out")
		}
		if it.mn == "ret" && !it.exit && len(it.jumps) == 0 && it.falls {
			bad("ret")
		}
	}
	for _, x := range fixes {
		k, ok := labels[x.to]
		if !ok {
			bad("label " + x.to)
			continue
		}
		f.items[x.item].jumps = append(f.items[x.item].jumps, k)
	}
	if f.dead {
		bad("does not return")
	}
	if len(f.items) == 0 {
		bad("no code")
	} else if first != "" {
		if k, ok := labels[first]; ok {
			f.entry = k
		} else {
			bad("entry")
		}
	} else {
		f.entry = 0
	}
	return f
}

func (f *keepFunc) next(k int, do func(s int)) {
	it := &f.items[k]
	if it.falls && k+1 < len(f.items) {
		do(k + 1)
	}
	for _, j := range it.jumps {
		do(int(j))
	}
}

// where resolves a place.
func (f *keepFunc) where(p keepPos) keepPos {
	for {
		q, ok := f.tied[p.base]
		if !ok {
			return p
		}
		p = keepPos{q.base, q.off + p.off}
	}
}

func (f *keepFunc) floating(p keepPos) bool { return int(p.base) > len(f.items) }

// tie: two places are the same
func (f *keepFunc) tie(p, q keepPos) {
	p, q = f.where(p), f.where(q)
	switch {
	case p == q || f.bad != "":
	case p.base == q.base, !f.floating(p) && !f.floating(q):
		f.bad = "two stack depths"
	case f.floating(p):
		f.tied[p.base] = keepPos{q.base, q.off - p.off}
	default:
		f.tied[q.base] = keepPos{p.base, p.off - q.off}
	}
}

// stack works out the stack pointer at every item. pops: what a called function takes off (-1: not known), odd: whether a function that is
// jumped to is no normal one.
func (f *keepFunc) stack(pops func(it *keepItem) int32, odd func(uint32) bool) {
	n := len(f.items)
	f.in, f.out, f.reach, f.tied, f.frameAt = make([]keepPos, n), make([]keepPos, n), make([]bool, n), map[int32]keepPos{}, keepPos{base: -1}
	f.reach[f.entry] = true
	todo, order := []int{int(f.entry)}, []int{}
	for len(todo) > 0 {
		k := todo[len(todo)-1]
		todo = todo[:len(todo)-1]
		order = append(order, k)
		it, in := &f.items[k], f.in[k]
		switch it.kind {
		case keepAdd:
			f.out[k] = in.add(it.d)
		case keepCall:
			f.out[k] = keepPos{int32(n + k + 1), 0}
			if v := pops(it); v >= 0 {
				f.out[k] = in.add(it.d + v)
			}
		case keepRound:
			f.out[k] = keepPos{int32(k) + 1, 0}
		case keepFrame:
			f.out[k] = keepPos{-1, it.d} // later
		}
		f.next(k, func(s int) {
			if !f.reach[s] {
				f.reach[s] = true
				f.in[s] = f.out[k]
				if it.kind == keepFrame {
					f.in[s] = keepPos{int32(n + s + 1), 0} // later
				}
				todo = append(todo, s)
			}
		})
	}
	// ebp as the frame's pointer: set from the stack pointer, otherwise only saved and restored
	frames, general := false, false
	for _, k := range order {
		if it := &f.items[k]; it.frame {
			if at := f.in[k].add(it.fd); !frames {
				frames, f.frameAt = true, at
			} else {
				f.tie(f.frameAt, at)
			}
		} else if it.wr&keepEBP != 0 {
			general = true
		}
	}
	for _, k := range order {
		if it := &f.items[k]; it.kind == keepFrame {
			if !frames || general {
				f.bad = "ebp is no frame"
				return
			}
			f.out[k] = f.frameAt.add(it.d)
		}
	}
	for _, k := range order {
		f.next(k, func(s int) { f.tie(f.in[s], f.out[k]) })
		if it := &f.items[k]; it.exit {
			if !it.ret && it.to != 0 && odd(it.to) {
				if f.where(f.in[k]) != (keepPos{0, 0}) && f.bad == "" {
					f.bad = "jumps into a part of another function"
				}
			}
			f.tie(f.in[k], keepPos{0, 0})
		}
	}
	f.epilogues(order)
	if f.bad != "" {
		return
	}
	if general {
		f.frameAt.base = -1
	} else {
		f.frameAt = f.where(f.frameAt)
	}
	for _, k := range order {
		f.in[k], f.out[k] = f.where(f.in[k]), f.where(f.out[k])
		it, in, out := &f.items[k], f.in[k], f.out[k]
		switch {
		case (it.pop != 0 || it.popO) && in.base == 0 && in.off >= 0:
			f.bad = "takes its return address off"
		case it.kind == keepCall && out.base == in.base && (out.off < in.off || out.off-in.off > 0x400 || (out.off-in.off)&3 != 0):
			f.bad = "odd call"
		}
		if f.bad != "" {
			return
		}
	}
}

// epilogues: "pop edi; pop esi; pop ebx; mov esp, ebp" takes back what the first pushes of the function saved, which tells the stack depth
// there when it got lost on the way.
func (f *keepFunc) epilogues(order []int) {
	var slot [4]keepPos
	for i := range slot {
		slot[i].base = -1
	}
	var written uint8
	for k := int(f.entry); k < len(f.items) && !f.floating(f.where(f.in[k])); k++ {
		it := &f.items[k]
		if it.push != 0 && it.push&written == 0 {
			slot[keepIndex(it.push)] = f.in[k].add(-4)
		}
		if written |= it.push | it.wr | it.pop; !it.falls {
			break
		}
	}
	for _, k := range order {
		if f.items[k].kind != keepFrame || !f.floating(f.where(f.in[k])) {
			continue
		}
		var pops []int // backwards
		for j := k - 1; j >= 0 && k-j < 40; j-- {
			it := &f.items[j]
			if !it.falls || it.kind != keepAdd || len(it.jumps) > 0 || it.push != 0 || it.pushO || it.popO || it.exit || it.pop == 0 && it.d != 0 {
				break
			}
			if it.pop != 0 {
				pops = append(pops, j)
			}
		}
		if len(pops) == 0 {
			continue
		}
		last := pops[len(pops)-1]
		at, ok := slot[keepIndex(f.items[last].pop)], true
		for i, j := range pops {
			s := slot[keepIndex(f.items[j].pop)]
			ok = ok && s.base >= 0 && s == at.add(4*int32(len(pops)-1-i))
		}
		if ok && f.reach[last] {
			f.tie(f.in[last], at)
		}
	}
}

// saves lists the places where the registers are saved.
func (f *keepFunc) saves() {
	f.groups = nil
	popped := map[keepPos]bool{} // .. where nobody knows how deep the stack is
	for k := range f.items {
		if it := &f.items[k]; f.reach[k] && (it.pop != 0 || it.popO) && f.floating(f.in[k]) {
			popped[f.in[k]] = true
		}
	}
	for k := range f.items {
		if it := &f.items[k]; f.reach[k] && (it.push != 0 || it.pushO) {
			at := f.in[k].add(-4)
			if (it.push != 0 || popped[at]) && f.group(at, it.push) < 0 {
				f.groups = append(f.groups, keepGroup{at: at, reg: it.push})
			}
		}
	}
	if len(f.groups) > 32 {
		f.bad = "many saves"
	}
}

func (f *keepFunc) group(at keepPos, reg uint8) int {
	for i := range f.groups {
		if f.groups[i].at == at && f.groups[i].reg == reg {
			return i
		}
	}
	return -1
}

// keepTrace (tests): called with what an item added to a function's needs, changes and must
var keepTrace func(f *keepFunc, item int, needs, changes, must uint8)

// flow follows the caller's values through the function. look gives a called function (nil: not a normal one).
func (f *keepFunc) flow(look func(uint32) *keepFunc) {
	f.st = make([]keepState, len(f.items))
	for i := range f.groups {
		f.groups[i].store = false
	}
	seen := make([]bool, len(f.items))
	f.st[f.entry] = keepState{regs: 0x55, raw: ^uint32(0)}
	for i := range f.groups {
		f.st[f.entry].setGrp(i, 2)
	}
	seen[f.entry] = true
	todo, on := []int{int(f.entry)}, make([]bool, len(f.items))
	for len(todo) > 0 {
		k := todo[len(todo)-1]
		todo = todo[:len(todo)-1]
		on[k] = false
		s := f.st[k]
		if n, c, m := f.needs, f.changes, f.must; keepTrace != nil {
			f.step(k, &s, look)
			keepTrace(f, k, f.needs&^n, f.changes&^c, f.must&^m)
		} else {
			f.step(k, &s, look)
		}
		f.next(k, func(j int) {
			o := f.st[j]
			o.regs |= s.regs
			o.grps |= s.grps
			o.raw |= s.raw
			if (o != f.st[j] || !seen[j]) && !on[j] {
				on[j] = true
				todo = append(todo, j)
			}
			seen[j] = true
			f.st[j] = o
		})
	}
}

func (f *keepFunc) step(k int, s *keepState, look func(uint32) *keepFunc) {
	it, in, out := &f.items[k], f.in[k], f.out[k]
	for _, r := range keepBits {
		if it.rd&r != 0 && s.reg(r)&1 != 0 {
			f.needs |= r
		}
	}
	for _, a := range it.accs {
		at := in.add(a.off)
		if a.ebp {
			at = f.frameAt.add(a.off)
		}
		if at.base < 0 {
			continue
		}
		for i := range f.groups {
			if g := &f.groups[i]; g.at.base == at.base && g.at.off < at.off+a.size && at.off < g.at.off+4 && s.grp(i)&1 != 0 {
				g.store = true
				f.needs |= g.reg
				s.setGrp(i, 3)
			}
		}
	}
	if it.push != 0 || it.pushO {
		at := in.add(-4)
		for i := range f.groups {
			if g := &f.groups[i]; g.at == at {
				v := uint8(2)
				s.raw &^= 1 << uint(i)
				if g.reg == it.push && it.push != 0 {
					if v = s.reg(it.push); v == 3 {
						g.store = true
					}
				}
				s.setGrp(i, v)
			}
		}
	}
	take := func(at keepPos, reg uint8) { // a pop
		v, maybe, own := uint8(2), false, false
		for i := range f.groups {
			own = own || f.groups[i].at == at && s.raw>>uint(i)&1 == 0 // what was pushed there: a push goes below everything still in use
		}
		for i := range f.groups {
			g := &f.groups[i]
			if g.at != at {
				if !own && g.at.base != at.base && (f.floating(g.at) || f.floating(at)) && s.grp(i)&1 != 0 { // perhaps the same place
					g.store = true
					f.needs |= g.reg
					maybe = true
				}
				continue
			}
			if g.reg == reg {
				if v = s.grp(i); v == 3 {
					g.store = true
				}
			} else if s.grp(i)&1 != 0 {
				g.store = true
				f.needs |= g.reg
			}
			s.setGrp(i, 2)
			s.raw |= 1 << uint(i)
		}
		if v != 1 && maybe {
			v = 3
		}
		if reg != 0 {
			s.setReg(reg, v)
		}
	}
	if it.pop != 0 || it.popO {
		take(in, it.pop)
	}
	if it.leave {
		take(f.frameAt, keepEBP)
	}
	on := *s // the way on, for a jump out under a condition
	if it.call {
		var needs, changes uint8
		if it.to != 0 {
			if g := look(it.to); g == nil {
				needs, changes = keepAll, it.chg
			} else if !g.dead {
				needs, changes = g.needs, g.changes
			}
		}
		for _, r := range keepBits {
			if needs&r != 0 {
				if s.reg(r)&1 != 0 {
					f.needs |= r
				}
				if s.reg(r)&2 != 0 {
					f.must |= r
				}
			}
			if changes&r != 0 { // the result comes back in XCtx
				f.must |= r
				s.setReg(r, 2)
			}
		}
	}
	for _, r := range keepBits {
		if it.wr&r != 0 {
			s.setReg(r, 2)
		}
	}
	if it.exit {
		for _, r := range keepBits {
			if s.reg(r)&2 != 0 {
				f.changes |= r
			}
		}
		if !it.falls {
			return
		}
		*s = on
	}
	// what lies below the stack pointer now is gone: a save that nobody took back was an argument
	for i := range f.groups {
		if g := &f.groups[i]; s.grp(i)&1 != 0 && (g.at.base == out.base && g.at.off < out.off || g.at.base != out.base && out.base == 0) {
			g.store = true
			f.needs |= g.reg
			s.setGrp(i, 2)
		}
	}
}

// keepStats: what became of a module's functions
type keepStats struct {
	funcs, bad  int
	why         map[string]int
	kept        [4]int
	saves, gone int
	calls, open int // calls after which the stack pointer is known, and not
	short       int // functions that got a short entry (short.go)
}

// solveKeep decides for all functions of a module together. pops: what a call through a place of the import table takes off the stack (-1: not
// known)
func solveKeep(fs []*keepFunc, pops func(slot uint32) int32) {
	by := map[uint32]*keepFunc{}
	for _, f := range fs {
		by[f.addr] = f
	}
	good := func(a uint32) *keepFunc {
		if f := by[a]; f != nil && f.bad == "" {
			return f
		}
		return nil
	}
	// what a function of the module takes off, also when it ends with a jump to another one
	var own func(a uint32, deep int) int32
	own = func(a uint32, deep int) int32 {
		f := good(a)
		if f == nil || f.pops == -2 || deep > 8 {
			return -1
		}
		n := f.pops
		for k := range f.items {
			if it := &f.items[k]; it.exit && !it.ret {
				v := int32(-1)
				if it.to != 0 {
					v = own(it.to, deep+1)
				} else if it.slot != 0 {
					v = pops(it.slot)
				}
				if n < 0 {
					n = v
				}
				if v < 0 || v != n {
					return n // (a jump to something unknown says nothing, and the returns are right)
				}
			}
		}
		return n
	}
	for again := true; again; { // a function that turned out to be odd says nothing about the stack of others
		again = false
		for _, f := range fs {
			if f.bad == "" {
				f.stack(func(it *keepItem) int32 {
					switch {
					case it.to != 0:
						return own(it.to, 0)
					case it.slot != 0:
						return pops(it.slot)
					}
					return -1
				}, func(a uint32) bool { return good(a) == nil })
				again = again || f.bad != ""
			}
		}
	}
	for _, f := range fs {
		if f.bad == "" {
			f.saves()
		}
	}
	for _, f := range fs {
		if f.bad != "" {
			continue
		}
		seen := map[uint32]bool{}
		for k := range f.items {
			if it := &f.items[k]; it.call && it.to != 0 && !seen[it.to] {
				seen[it.to] = true
				if g := good(it.to); g != nil {
					g.callers = append(g.callers, f)
				}
			}
		}
	}
	var todo []*keepFunc
	for _, f := range fs {
		if f.bad == "" {
			f.queued = true
			todo = append(todo, f)
		}
	}
	for len(todo) > 0 {
		f := todo[0]
		todo = todo[1:]
		f.queued = false
		n, c := f.needs, f.changes
		f.flow(good) // (both only grow)
		if f.needs != n || f.changes != c {
			for _, g := range f.callers {
				if !g.queued {
					g.queued = true
					todo = append(todo, g)
				}
			}
		}
	}
	for _, f := range fs {
		if f.bad == "" {
			f.keep = keepAll &^ f.changes &^ f.must
			f.takes = own(f.addr, 0)
			for k := range f.items { // (two ways out that differ: something is not as it looks)
				if it := &f.items[k]; f.reach[k] && it.exit && !it.ret {
					v := int32(-1)
					if it.to != 0 {
						v = own(it.to, 0)
					} else if it.slot != 0 {
						v = pops(it.slot)
					}
					if v >= 0 && v != f.takes {
						f.takes = -1
						break
					}
				}
			}
		}
	}
}

// rewrite changes the lines of a function.
func (f *keepFunc) rewrite(ls []string, look func(uint32) *keepFunc, st *keepStats) {
	for k := range f.items {
		it := &f.items[k]
		if !f.reach[k] {
			continue
		}
		s := &f.st[k]
		switch {
		case it.push != 0:
			if s.reg(it.push) != 1 {
				break
			}
			st.saves++
			if g := f.group(f.in[k].add(-4), it.push); f.keep&it.push != 0 && !f.groups[g].store {
				ls[it.line] = "    XRC_KSAVE(" + keepName(it.push) + ")"
				st.gone++
			}
		case it.pop != 0:
			if g := f.group(f.in[k], it.pop); g >= 0 && f.keep&it.pop != 0 && s.grp(g) == 1 {
				ls[it.line] = "    XRC_KREST(" + keepName(it.pop) + ")"
			}
		case it.leave:
			if g := f.group(f.frameAt, keepEBP); g >= 0 && f.keep&keepEBP != 0 && s.grp(g) == 1 {
				ls[it.line] = "    r_esp = r_ebp; XRC_KREST(ebp)"
			}
		case it.line < 0:
		case it.kind == keepCall && f.out[k].base == f.in[k].base:
			ls[it.line] = fmt.Sprintf("    XRC_KESP(0x%xu) }", f.out[k].off-f.in[k].off)
			st.calls++
		case it.kind == keepCall:
			st.open++
		}
		if it.call && it.to != 0 && f.keep != 0 { // (for the checking program: a register the callee wants is not to be spoiled)
			n := uint8(keepAll)
			if g := look(it.to); g != nil {
				if n = g.needs; g.dead {
					n = 0
				}
			}
			if n&f.keep != 0 {
				if l := ls[it.cl]; !strings.Contains(l, "x_kv_") {
					j := strings.Index(l, "XC")
					ls[it.cl] = l[:j] + fmt.Sprintf("{ enum { x_kv_ = 0x%x }; ", f.keep&^n) + l[j:] + " }"
				}
			}
		}
	}
	if f.keep == 0 {
		return
	}
	m := uint64(0x7f &^ f.keep)
	for i := f.head + 1; i < f.end; i++ {
		l := ls[i]
		for _, w := range []string{"x_sm_ = 0x", "x_fm_ = 0x"} {
			if j := strings.Index(l, w); j >= 0 {
				j += len(w)
				e := j
				for e < len(l) && (l[e] >= '0' && l[e] <= '9' || l[e] >= 'a' && l[e] <= 'f') {
					e++
				}
				v, _ := strconv.ParseUint(l[j:e], 16, 32)
				l = l[:j] + strconv.FormatUint(v&m, 16) + l[e:]
			}
		}
		ls[i] = l
	}
	ls[f.head] += fmt.Sprintf("\n    enum { x_sm_ = 0x%x, x_fm_ = 0x%x, x_kv_ = 0x%x };", m, m, f.keep)
}

// keepHead: the address of the function whose body starts at this line
func keepHead(l string) (uint32, bool) {
	switch {
	case strings.HasPrefix(l, "u32 XRC_CC xd_") && strings.HasSuffix(l, "(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {"):
		return hex32(l[14:22]), true
	case strings.HasPrefix(l, "u32 XRC_CC xs_") && strings.HasSuffix(l, "(XCtx *c, XEA_T e, u32 x_c) {"):
		return hex32(l[14:22]), true
	case strings.HasPrefix(l, "void XRC_CC xf_") && strings.HasSuffix(l, "(XCtx *c) {"):
		return hex32(l[15:23]), true
	}
	return 0, false
}

// keepModule: the translated files of one module
type keepModule struct {
	files []string
	texts [][]string
	fs    []*keepFunc
}

func readKeep(dir string, not map[uint32]bool) (*keepModule, error) {
	m := &keepModule{}
	m.files, _ = filepath.Glob(filepath.Join(dir, "*.c"))
	sort.Strings(m.files)
	m.texts = make([][]string, len(m.files))
	for n, p := range m.files {
		b, err := os.ReadFile(p)
		if err != nil {
			return nil, err
		}
		ls := strings.Split(string(b), "\n")
		m.texts[n] = ls
		for i := 0; i < len(ls); i++ {
			if a, ok := keepHead(ls[i]); ok {
				f := parseKeep(ls, i)
				f.addr, f.file = a, n
				for _, r := range f.ras {
					if not[r] && f.bad == "" { // code of the runtime that knows this call may look at the saved registers
						f.bad = "the runtime knows a call"
					}
				}
				if not[f.addr] && f.bad == "" { // a target the runtime hooks must stay on the dispatcher (launcher/bind.go)
					f.bad = "the runtime hooks this function"
				}
				i = f.end
				m.fs = append(m.fs, f)
			}
		}
	}
	return m, nil
}

// change does the work for one module. pops: what a call through a place of the import table takes off the stack (-1: not known)
func (m *keepModule) change(pops func(slot uint32) int32, want map[uint32]bool) (*keepStats, error) {
	fs, texts := m.fs, m.texts
	solveKeep(fs, pops)
	st := &keepStats{why: map[string]int{}}
	by := map[uint32]*keepFunc{}
	for _, f := range fs {
		by[f.addr] = f
	}
	for _, f := range fs {
		st.funcs++
		if f.bad != "" {
			st.bad++
			st.why[f.bad]++
			continue
		}
		for i, r := range keepBits {
			if f.keep&r != 0 {
				st.kept[i]++
			}
		}
		f.rewrite(texts[f.file], func(a uint32) *keepFunc {
			if g := by[a]; g != nil && g.bad == "" {
				return g
			}
			return nil
		}, st)
	}
	if os.Getenv("MAD2_SHORT") != "0" {
		st.short = m.shorten(want)
	}
	for n, p := range m.files {
		if err := os.WriteFile(p, []byte(strings.Join(texts[n], "\n")), 0o644); err != nil {
			return nil, err
		}
	}
	return st, nil
}

// keepResult: what the pass made of a module (for the tests)
type keepResult struct {
	st *keepStats
	fs []*keepFunc
}

// keepRegisters does it for all translated modules (name -> image file) in gen/NAME/src; done says which had it already. The C library, FMOD
// and the start-up code (bindNot) stay as they are, but tell how much their functions take off the stack. not: the numbers in the runtime's
// source (runtimeNumbers).
func keepRegisters(gen string, images map[string]string, not map[uint32]bool, done func(name string) bool, jobs int) (map[string]keepResult, error) {
	var names []string
	for n := range images {
		names = append(names, n)
	}
	sort.Strings(names)
	ms, pes := make([]*keepModule, len(names)), make([]*peImage, len(names))
	if err := parallel(min(jobs, 8), len(names), func(i int) error {
		b, err := os.ReadFile(images[names[i]])
		if err != nil {
			return err
		}
		if pes[i], err = parsePE(b); err != nil {
			return fmt.Errorf("%s: %v", names[i], err)
		}
		ms[i], err = readKeep(filepath.Join(gen, names[i], "src"), not)
		return err
	}); err != nil {
		return nil, err
	}
	pops, exps, want := map[uint32]int32{}, map[string]map[string]uint32{}, map[uint32]bool{}
	for i, n := range names {
		for _, f := range ms[i].fs {
			pops[f.addr] = f.pops
		}
		exps[strings.ToLower(filepath.Base(images[n]))] = pes[i].exports()
	}
	for i := range names { // the functions other modules call
		pes[i].imports(func(slot uint32, dll, name string) {
			if t, ok := exps[dll][name]; ok {
				want[t] = true
			}
		})
	}
	out := make([]keepResult, len(names))
	if err := parallel(min(jobs, 8), len(names), func(i int) error {
		if bindNot[names[i]] || done(names[i]) || !keepWanted(names[i]) {
			return nil
		}
		slots := map[uint32]int32{}
		pes[i].imports(func(slot uint32, dll, name string) {
			if t, ok := exps[dll][name]; ok {
				if n, ok := pops[t]; ok && n >= 0 {
					slots[slot] = n
				}
			}
		})
		st, err := ms[i].change(func(slot uint32) int32 {
			if n, ok := slots[slot]; ok {
				return n
			}
			return -1
		}, want)
		out[i] = keepResult{st, ms[i].fs}
		return err
	}); err != nil {
		return nil, err
	}
	res := map[string]keepResult{}
	for i, n := range names {
		if out[i].st != nil {
			res[n] = out[i]
		}
	}
	return res, nil
}
