package main

import (
	"strings"
)

// ---- Waterhole ----

// reach lists the objects an op of a script refers to (things with a name are included, not entered).
func (l *gLevel) reach(a int) map[int]bool {
	seen := map[int]bool{}
	shared := func(x int) bool {
		c := l.class(x)
		return strings.HasPrefix(c, "ig") || strings.HasPrefix(c, "Op") || strings.HasSuffix(c, "Info") || c == "ScriptSet" || l.fix4[x+8] && l.word(x+8) < len(l.str) && l.str[l.word(x+8)] != ""
	}
	var walk func(x, deep int)
	walk = func(x, deep int) {
		if x == 0 || l.class(x) == "" || seen[x] {
			return
		}
		seen[x] = true
		if deep >= 6 || deep > 0 && shared(x) {
			return
		}
		for o := 4; o < l.osize(x); o += 4 {
			walk(l.ptr(x+o), deep+1)
		}
		if arr := l.ptr(x + 0x14); arr != 0 && l.class(arr) == "" && l.osize(x) >= 0x18 && l.word(x+8) < 4096 {
			for i := range l.word(x + 8) {
				walk(l.ptr(arr+4*i), deep+1)
			}
		}
	}
	walk(a, 0)
	delete(seen, a)
	return seen
}

// storyNoSave keeps the player's save out of a minigame that borrows Waterhole. (1) The block of the start script that takes away what the story is done
// with: once the crocodile boss is beaten, the actors of the set "Croc Bombing" go, and six of the shuffleboard's figures are such actors: no pucks.
// Its first two ops become its last two, which only go on. (2) SaveInfoManager.ai, which removes what the lists of the level played before name and
// writes to them: its three lines "add to the set of things to go through" (mode +0x28 = 0) become "take out of it" (1), and the set stays empty.
func storyNoSave(l *gLevel, d []byte) {
	blocks, adds := 0, 0
	for _, s := range l.find("ScriptInfo") {
		list := l.ptr(s + 0x20)
		if list == 0 {
			continue
		}
		arr := l.ptr(list + 0x14)
		op := func(pc int) int { return l.resolve(l.word(arr + 4*pc)) }
		if strings.HasSuffix(l.name(s), "/Starting Cutscene.ai") {
			first := -1
			for pc := range l.word(list + 8) {
				o := op(pc)
				if l.class(o) == "OpUserBehavior" {
					first = pc
				}
				if l.class(o) != "OpForEach" || first < 0 || !l.reachName(o, "ScriptSet", "Croc Bombing") {
					continue
				}
				if l.class(op(pc+3)) == "OpSetBehavior" && l.class(op(pc+4)) == "OpFlowBehavior" {
					pu32(d, arr+4*(first+1), l.word(arr+4*(pc+3)))
					pu32(d, arr+4*(first+2), l.word(arr+4*(pc+4)))
					blocks++
				}
			}
		}
		if strings.HasSuffix(l.name(s), "/SaveInfoManager.ai") {
			for pc := 2; pc < 5; pc++ {
				if o := op(pc); l.class(o) == "OpChangeMembership" && l.word(o+0x28) == 0 {
					pu32(d, o+0x28, 1)
					adds++
				}
			}
		}
	}
	if blocks != 1 || adds != 3 {
		golfFail("Waterhole's story scripts are not as expected")
	}
}

// reachName: does this op refer to the thing of that class and name?
func (l *gLevel) reachName(o int, class, name string) bool {
	for x := range l.reach(o) {
		if l.class(x) == class && l.name(x) == name {
			return true
		}
	}
	return false
}

// storyStart makes the level's start script always put this character at the reset point. Nothing behind its first question runs any more, so
// three pointers of its list of ops are enough.
func storyStart(l *gLevel, d []byte, who, point int) {
	var ops []int
	arr := 0
	for _, s := range l.find("ScriptInfo") {
		if list := l.ptr(s + 0x20); strings.HasSuffix(l.name(s), "/Starting Cutscene.ai") && list != 0 {
			arr = l.ptr(list + 0x14)
			for i := range l.word(list + 8) {
				ops = append(ops, l.resolve(l.word(arr+4*i)))
			}
		}
	}
	isVar := func(x int) bool {
		if l.class(x) == "OpCreateVariable" {
			for o := 0xc; o < l.osize(x); o += 4 {
				if l.fix4[x+o] && l.word(x+o) < len(l.str) && l.str[l.word(x+o)] == "PLAYER TO SPAWN" {
					return true
				}
			}
		}
		return false
	}
	has := func(pc int, f func(x int) bool) bool {
		if pc < len(ops) {
			for x := range l.reach(ops[pc]) {
				if f(x) {
					return true
				}
			}
		}
		return false
	}
	actor := func(x int) bool { return l.class(x) == "ActorInfo" }
	var user []int
	block, sets, pick, at := -1, -1, -1, -1
	for pc, o := range ops {
		if l.class(o) == "OpUserBehavior" {
			user = append(user, pc)
			spawn, player := false, false
			for q := pc; q < min(pc+9, len(ops)); q++ {
				spawn = spawn || q < pc+4 && l.class(ops[q]) == "OpSpawn" && has(q, func(x int) bool { return x == point })
				player = player || has(q, isVar)
			}
			if block < 0 && spawn && player {
				block = pc
			}
		}
		if pick < 0 && l.class(o) == "OpSetReference" && has(pc, isVar) && has(pc, actor) {
			pick = pc
		}
	}
	for pc, o := range ops {
		if sets < 0 && block >= 0 && l.class(o) == "OpSetBehavior" && l.reach(o)[ops[block]] {
			sets = pc
		}
		if at < 0 && len(user) > 1 && pc >= user[0] && pc < user[1] && l.class(o) == "OpCheckValue" {
			at = pc
		}
	}
	if block < 0 || sets < 0 || pick < 0 || at < 0 || sets+1 >= len(ops) || l.class(ops[sets+1]) != "OpFlowBehavior" || at+3 > len(ops) {
		golfFail("Waterhole's start script is not as expected")
	}
	for k, pc := range []int{pick, sets, sets + 1} {
		pu32(d, arr+4*(at+k), l.word(arr+4*pc))
	}
	pu32(d, ops[sets+1]+0x24, 0xffffffff) // done for this frame
	// The list with the character in it is shared with the totem's menu (writing into it made "Alex" there give the start's character): another
	// step's list with the wanted one is used.
	holds := func(o int) (list, actor int) {
		if p := l.ptr(o + 0x28); p != 0 && l.class(p) == "ScriptGroupStack" {
			if a := l.ptr(p + 0x1c); a != 0 && l.class(a) == "ActorInfo" {
				return p, a
			}
		}
		return
	}
	if list, _ := holds(ops[pick]); list != 0 {
		for _, o := range l.find("OpSetReference") {
			if _, a := holds(o); a == who {
				pu32(d, ops[pick]+0x28, l.word(o+0x28))
				return
			}
		}
	}
	golfFail("Waterhole's start script: no list with the character")
}
