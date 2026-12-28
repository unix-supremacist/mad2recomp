package main

import (
	"testing"
	"time"
)

// A controller that does not answer never reaches the window; it is tried again later, and one that answers is used.
func TestGamepadAnswer(t *testing.T) {
	var p gamepads
	now := time.Now()
	hold, tests := make(chan bool), 0
	check := func() bool { tests++; return <-hold }
	if p.answer(check, now) || p.answer(check, now) {
		t.Fatal("used before the test is through")
	}
	wait := func(want bool) {
		for i := 0; p.test != nil; i++ {
			if got := p.answer(check, now); got != want && p.test == nil {
				t.Fatalf("answer %v, want %v", got, want)
			}
			if time.Sleep(time.Millisecond); i > 2000 {
				t.Fatal("the test never ends")
			}
		}
	}
	hold <- false
	wait(false)
	if !p.bad || p.answer(check, now.Add(time.Second)) || p.test != nil {
		t.Fatal("tested again at once")
	}
	now = now.Add(31 * time.Second)
	p.answer(check, now)
	hold <- true
	wait(true)
	if p.bad || tests != 2 {
		t.Fatal("not used after it answers", tests)
	}
}
