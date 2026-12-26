# Performance notes (2026-12-25)

How to measure: `tools/perf/ab.py ROUNDS BUILD,BUILD LEVEL,LEVEL` (what it needs stands at its top). Fps alone jump by 10-15 % between two runs of the same program;
instructions per frame repeat to about 1 %, cycles to 2-5 %. Hitches: `MAD2_FRAMELOG` + `tools/test/framelog.py`. Nothing else may run meanwhile.

Where the time goes: `tools/perf/stacks.py run fin Waterhole`, then `top` and `calls` (call stacks with the engine's own function names; perf cannot follow 32-bit stacks).

## What limits the game
The game thread, also at 2560x1080 with render scale 2. About 70 % is the translated game (engine: scene walk, animation, Havok), spread over thousands of functions,
none above 3.5 %. It misses the instruction cache a lot (150 000 to 340 000 times a frame): shorter code at the call sites helps more than cleverer code.

## First round (2026-12-24)
1. **Call sites** (`source/XRC/include/xrc.h`, see XRC-UPDATES.md): a check for a thread lock that does not exist here is gone. Program text 50.2 -> 43.7 MB.
2. **Changing targets** (`xrc_dispatch_ic`): one search instead of two when an object is of another class than the last one.
3. **Direct3D** (`native_d3d9.h`, `mad2_dq_*`): the 16 calls that make up nearly all of a frame are remembered by the call site with a handler of their own. It answers a state that is
   set already at once, then calls the same hooks in the same order as the fast lane. Off with any `MAD2_D3D_*`/`MAD2_DBG*` variable, except the pictures of finished frames
   (`MAD2_D3D_DUMP_BB*`): before, a test with pictures did not go the way the player's game goes, and measured 10-20 % too slow.

Median ms a frame, 1920x1080, render scale 2, High, no limit, median of 2 runs each in turns:

| level | before | after | |
|---|---|---|---|
| Waterhole | 3.29 | 2.87 | -13 % |
| Convoy Chase | 6.06 | 5.34 | -12 % |
| Mort's Adventure | 7.73 | 6.24 | -19 % |
| Golf, `golf_cake` | 5.66 | 4.99 | -12 % |
| Fix the Plane | 7.30 | 6.18 | -15 % |

Checked: 20 levels, title, mirror mode and Wii caves old against new in pictures, some of them also at 2560x1080, scale 2, with shaders; pause menu and debug menu; movement and jump of Alex the same; Restart; first game's modes; Windows build in Wine (one picture).

## Second round (2026-12-25)
1. **Stack addresses are 32 bits wide** (`XEA_T`, xrc.h). They were 64 in this 32-bit program. Text 43.7 -> 40.1 MB.
2. **Arguments in registers** (`XRC_CC`, xrc.h): every translated function gets the context and its arguments without going through memory.
3. **Direct calls between the engine's libraries** (`launcher/bind.go`): 27 862 calls no longer look up their target, and very small functions are copied into the caller. Calls that the runtime
   hooks stay as they were; `MAD2_CHECK_BIND=build/gen` proves it in the running game. Run it after adding a hook: the first version went past 3 of them (out-of-bounds warp, widescreen view), which no picture showed.
   `MAD2_TRACE_CALL` and the like do not see these calls.
4. **Locks, clock and thread number** (`mad2_fast_*`, linux_runtime.c): 60 to 120 calls a frame compared their name with about 300 others first.
5. **Changing targets, again** (`xrc_dispatch_ic`): 4500 to 6900 calls a frame take one table look-up.
6. **Direct3D**: six state calls that none of our hooks looks at go straight to DXVK.
7. Found on the way: `g_cdecl` was shared by all threads; another thread's import in between could leave the stack wrong. Now one per thread.

Median ms a frame, same settings as above, 2 runs each in turns (the machine was a little faster than in the first round: compare only within a table):

| level | before | after | | cycles a frame |
|---|---|---|---|---|
| Waterhole | 2.91 | 2.34 | -20 % | -20 % |
| Convoy Chase | 5.56 | 4.35 | -22 % | -21 % |
| Mort's Adventure | 6.25 | 5.03 | -20 % | -19 % |
| Golf, `golf_cake` | 5.16 | 3.65 | -29 % | -30 % |
| Fix the Plane | 6.26 | 4.78 | -24 % | -24 % |

Instruction-cache misses: 32-52 % fewer. Checked old against new: pictures of 20 levels and the title, Mirror Mode, Wii caves with TAA, three levels at 2560x1080 with scale 2 and msaa8, pause and debug menu, Restart, Alex's path over 5 s
(at most 3 cm apart), Shuffleboard, first-game golf, Lemur Rave (same score at the same time); the Windows build in Wine (one level).

## Tried and left out
- `-march=native`: within 2 %.
- A faster matrix inverse for the bones (`igMatrix44f::invert`): 2.5-3.5 % in two levels, of which about half could be won; nothing in Waterhole.
- `-O2` for the translated code: 3-6 % alone, but only about 1 % on top of the above, and it could change physics. `-Os`: nothing.
- Hot functions side by side in the program (lld, symbol order): within the noise.

## Not looked into yet
- `drawClippedScene`: 18 % in Mort's level. Is that pass needed there?
- `igDxVisualContext::setBlendingMatrices` looks up a name in a locked table each time (about 2 %).
- Direct3D calls on a thread of their own (DXVK's part of the game thread is about 10 %): much work and risky.

## Hitches
Without pictures being taken only a few frames of 15-30 ms remain, at changes of scene (Convoy Chase, Fix the Plane).
