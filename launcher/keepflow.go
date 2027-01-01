package main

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
