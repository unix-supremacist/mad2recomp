package main

import (
	"strconv"
	"strings"
)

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
