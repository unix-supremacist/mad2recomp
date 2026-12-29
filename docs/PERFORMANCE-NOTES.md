# Performance notes (2026-12-27)

How to measure: `tools/perf/bench.py` (`MAD2_BENCH`, native_bench.h). The game loads a level, plays it to an exact step, then shows that one picture for a few seconds (drawing alone) and plays on
(everything). It prints cycles, instructions and cache misses for each picture; the best of three rounds repeats to about 1 %, a run takes 8 seconds. Frame rates of ordinary play
(`tools/perf/ab.py ROUNDS BUILD,BUILD LEVEL,LEVEL`) jump by 10-15 % between two runs of the same program. Hitches: `MAD2_FRAMELOG` + `tools/test/framelog.py`. Nothing else may run meanwhile.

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

## Third round (2026-12-26 and 27): drawing
Measured against the PC game (without dxwrapper, which had held it on one core): our game logic was cheaper, but everything done once a picture cost half more than the original.
Now both are cheaper. The Watering Hole at 1920x1080, High, no limit, the graphics card the same; "60 steps" = setlore's fix / our port of it on both sides:

| | PC game | rc5 | now |
|---|---|---|---|
| normal, fps (slowest 1 %) | 191 (121) | 204 (145) | 331 (217) |
| 60 steps | 353 (133) | 257 (159) | 430 (221) |
| Fix the Plane, 60 steps | 438 (149) | | 503 (256) |

(rc5 was measured a day earlier; the PC game made 190 and 355 then.)

Million cycles a picture in The Watering Hole, the picture held / playing on, each step on top of the ones before:

| | held | playing |
|---|---|---|
| rc5 | 11.8 | 15.6 |
| 1.-3. | 9.3 | 13.4 |
| 4. short calls | 9.1 | 13.0 |
| 5. hot file, more direct calls | 8.8 | 12.3 |
| 6. profile | 8.0 | 11.2 |
| 7. by hand | 7.1 | 10.7 |

1. **Registers** (`launcher/keep.go`). A machine function saves ebx, esi, edi and ebp and gives them back; the translation did that in memory, at every call. Now the caller knows which of them the
   function really leaves changed (nearly always none) and keeps its own in the processor. `MAD2_KEEP=check` when building makes a program that compares all of them at every return
   and logs `mad2-keep:` (22 levels, minigames and first-game scenes: never); `MAD2_KEEP=0` leaves it out.
2. **No rounding for the FPU's sake**: the game never asks for 24 bits, so the translated code no longer looks at the control word.
3. **Device calls** (`native_quiet.h`): the hooks that look at every Direct3D call are asked first whether they want anything now. `MAD2_NO_QUIET=1` asks them always.
4. **Short calls** (`launcher/short.go`): a function whose arguments are only used by itself gets a second entry with the stack pointer in a register; nothing of the call goes through the
   context. `MAD2_SHORT=0`.
5. **The hot functions** (`launcher/hot.go`, `source/profile/hot.txt`: 2 471 of 66 535) are cut out of their files into one, `build/gen/hot/hot.c`, compiled with `-O2`: the compiler sees them together.
   **Usual targets** (`source/profile/calls.txt`, `bind.go`): for 513 calls through a register or a table that nearly always go to the same place, the place is asked first and called directly.
   `MAD2_CHECK_BIND` knows these too. It found one that went past a hook (the out-of-bounds warp's ground callback, which the runtime only learns while running: such an address has to stand in the
   runtime's source, see native_oobwarp.h).
6. **Compiler profile** (`source/profile/mad2.profdata`): how often every branch was taken while playing, for the hot file and the runtime. Both lists and the profile are made by
   `tools/perf/profile.py` (5 minutes, see its top), to be repeated when much has changed; without a fitting one the compiler ignores what it does not know. `MAD2_PROFILE=0` leaves all of it out.
   Rites of Passage, which is not among the levels it was made with, gains the same (-27 %).
7. **Four functions written by hand** (`native_hot.h`): box against view, matrix inverse and transpose, distance from the camera. The same results bit for bit: `MAD2_HOT_NATIVE=check` compares every call with
   the original (45 million in 8 levels: no difference), `MAD2_HOT_NATIVE=0` turns them off.

After that no function takes more than 1.5 %; DXVK is a fifth of a picture. The program is as large as before; hot.c alone takes half a minute and 1 GB of memory to compile.

Checked old against new: pictures of 16 levels, 9 with the launcher's default settings, first-game story, Mirror Mode, Wii caves; movement in three levels (no further apart than two runs of the same
program); 28 299 direct calls, none past a hook; the Windows build in Wine; the 64-bit build.

## Fourth round (2026-12-28): the Direct3D 11 backend
`tools/perf/bench.py`, 1920x1080, High, no AA/LOOK options, Linux DXVK 3.1.1 on a Radeon RX 6600; held = the same picture drawn again, run = one 1/60 s step per picture;
median of 2 rounds each in turns. Cycles and instructions are the game thread's per picture. Full notes: [RENDERER-NOTES.md](RENDERER-NOTES.md).

| level, part | | cycles | instructions | fps |
|---|---|---:|---:|---:|
| Waterhole, held | Direct3D 9 | 7.9-8.1 M | 10.60 M | 391-408 |
| | Direct3D 11, before | 10.3-12.0 M | 11.97 M | 307-325 |
| | Direct3D 11, after | 9.28-9.40 M | 10.96 M | 335-354 |
| Waterhole, run | Direct3D 9 | 14.47-14.79 M | 14.10 M | 219-223 |
| | Direct3D 11, before | 15.49-17.67 M | 15.45-15.51 M | 182-207 |
| | Direct3D 11, after | 14.71-14.78 M | 14.47 M | 220-222 |
| Morts_Adventure, held | Direct3D 9 | 6.7-7.6 M | 10.41 M | 393-493 |
| | Direct3D 11, after | 9.06-9.25 M | 10.85 M | 339-362 |

The extra time was mostly in `source/d3d9on11/` (10.2 % of the held picture's cycles; DXVK's D3D11 frontend was slightly smaller than its D3D9 one). Changes:

1. **Lock**: a lockless fast path (`RecursiveLock`, an atomic owner + depth) and `SetTexture`/`SetStreamSource`/`SetIndices` no longer take it; the glibc mutexes were 2.3 % of cycles.
2. **Shader variants**: `programs()` scanned all 20 texture slots on every key change (5 180 slot checks a picture); the shadow/fill key bits and `AnyTexture*` are cached per slot, and `D_KEY` is only set when they change.
3. **Samplers**: separate SRV/sampler dirty masks and a per-slot cache of the sampler inputs; sampler states built/bound went from 1 198 to ~42 a picture (the game calls `SetSamplerState` 146 times).
4. **SRVs and streams**: `set_targets` clears only bound contiguous SRV runs, SRV binds are batched by contiguous changed slots, `IASetPrimitiveTopology` is cached, and `IASetVertexBuffers` binds only up to the highest used stream (the game uses two of 15).
5. Remaining costs (documented in RENDERER-NOTES.md): the extra Present blit, 566 `Map(WRITE_DISCARD)` constant-buffer updates a picture (~510 KB), and per-call wrapper/refcount cache misses on ~3 100 resource binds a picture.

Morts_Adventure's playing test was still 20-45 % above Direct3D 9 in cycles in the same runs (its Direct3D 9 baseline is cheaper, the backend's fixed per-call overhead is the same). Checked: `reset11.cpp` with 12 Resets/sizes/MSAA (0 bad, 0 references), Waterhole and WaterCaves with MSAA 4x and TAA+look, no crash and no `not done` lines; all four builds compile. Not re-tested: real Windows, upscalers.

## Fifth round (2026-12-29): Direct3D 11 round 2, and DXVK-Sarek
Same `bench.py` setup (1920x1080, High, no AA/LOOK, Linux DXVK 3.1.1, Radeon RX 6600; best of 2 rounds in turns; `-b 2700:4:3`; three candidates: D3D9 on DXVK 3.1.1, our D3D11 backend, and DXVK-Sarek v1.15.0). Full notes: [RENDERER-NOTES.md](RENDERER-NOTES.md).

| level, part | | cycles | instructions | icache / dcache misses | fps |
|---|---|---:|---:|---:|---:|
| Waterhole, held | Direct3D 9 | 7.96 M | 10.60 M | 46.8 / 153.9 k | 398 |
| | Direct3D 11 | 8.89 M (+11.6 %) | 10.88 M (+2.6 %) | 60.5 / 175.8 k | 368 |
| | DXVK-Sarek | 8.52 M (+7.1 %) | 10.35 M (-2.4 %) | 47.1 / 161.1 k | 382 |
| Waterhole, run | Direct3D 9 | 12.39 M | 14.17 M | 74.5 / 207.5 k | 261 |
| | Direct3D 11 | 13.60 M (+9.7 %) | 14.47 M (+2.1 %) | 89.5 / 233.3 k | 240 |
| | DXVK-Sarek | 12.63 M (+1.9 %) | 13.91 M (-1.8 %) | 73.0 / 210.8 k | 257 |
| Morts_Adventure, held | Direct3D 9 | 6.92 M | 10.53 M | 40.8 / 135.0 k | 478 |
| | Direct3D 11 | 8.37 M (+20.9 %) | 10.79 M (+2.5 %) | 55.1 / 161.8 k | 393 |
| | DXVK-Sarek | 7.37 M (+6.6 %) | 10.13 M (-3.8 %) | 45.0 / 141.7 k | 444 |
| Morts_Adventure, run | Direct3D 9 | 10.61 M | 13.66 M | 67.8 / 179.8 k | 308 |
| | Direct3D 11 | 12.95 M (+22.0 %) | 14.04 M (+2.8 %) | 82.8 / 208.0 k | 252 |
| | DXVK-Sarek | 11.55 M (+8.8 %) | 13.35 M (-2.2 %) | 71.8 / 183.3 k | 277 |
| Watercaves, held | Direct3D 9 | 3.18 M | 4.01 M | 23.9 / 44.8 k | 1028 |
| | Direct3D 11 | 4.45 M (+39.8 %) | 4.15 M (+3.5 %) | 31.4 / 62.4 k | 738 |
| | DXVK-Sarek | 3.18 M (-0.2 %) | 4.08 M (+1.6 %) | 28.9 / 48.1 k | 1018 |
| Watercaves, run | Direct3D 9 | 6.67 M | 7.84 M | 47.2 / 94.9 k | 486 |
| | Direct3D 11 | 8.32 M (+24.7 %) | 7.98 M (+1.8 %) | 56.2 / 112.3 k | 389 |
| | DXVK-Sarek | 6.69 M (+0.3 %) | 7.91 M (+0.9 %) | 53.7 / 98.8 k | 483 |

Direct3D 11's instruction count is within 2-4 % of Direct3D 9, but its extra cache misses (from our backend's code/objects plus DXVK's Direct3D 11 frontend and wrapper touches) are 10-40 % more, which is most of the cycle gap; the gap is largest on the cheapest picture (Watercaves). Fixed in round 2: the state-block vertex-stream regression (streams are bound again after `Apply`/`forget`, `DrawPrimitiveUP` keeps D3D9's clearing), cached texture format/SRV/lod and stream buffer fields, packed texture and sampler slot caches, no virtual `GetType()` for textures (a static layout assertion covers all three texture classes), selective sampler rebuilds on texture changes, and a sampler-bias refresh when render targets/depth change while an upscaler is active. Tried and rejected: a 256-byte aligned constant-buffer ring with `Map(WRITE_NO_OVERWRITE)` (no gain; DXVK's Map overhead remains), `UpdateSubresource` (slower, +13-16 %), and a `used_srv` shader-slot mask (mixed/no repeatable gain; not worth the risk). D3D11 upscaler checks with the final Windows DLL in Proton: copy check 700 pictures 0 wrong pixels; FSR 3.1.5 and XeSS 2.0.2 started at 640x360 -> 1280x720; DLSS without NGX fell back to TAA with its log line; with OptiScaler in the package's `bin64` our calls were accepted (`upscaler: DLSS, 640x360 -> 1280x720`), which only shows the calls were accepted, not that DLSS works (no NVIDIA card here). Sarek is explained in RENDERER-NOTES.md and docs/ANDROID-NOTES.md: its Linux speed is within 0.3-8.8 % of DXVK 3.1.1 (slightly slower hold, close run), and Android arm64/x86_64 libraries plus a patched APK build. On the Redmi Note 8 (Adreno 610, Vulkan 1.1.87) the app runs with DXVK-Sarek and BC decoding: title and Waterhole render at 12-13 fps at 1560x720 and 21-22 fps at 1040x480, Present taking 28-58 ms per picture (GPU/resolution bound).

## Tried and left out
- `-march=native`: within 2 %.
- `-O2` for all of the translated code: nothing on top of the hot file. `-Os`: nothing.
- ThinLTO: 5-11 %, but the linker in the launcher's toolchain cannot do it, and the profile brings more. lld, symbol order: within the noise.
- 64 bits on the PC: 13 % slower.
- The processor's return stack for translated calls (`XRC_STACK_SPEC`), more forwarding (`XRC_FWD_ALL`): nothing.

## Not looked into yet
- `drawClippedScene`: 18 % in Mort's level. Is that pass needed there?
- `igDxVisualContext::setBlendingMatrices` looks up a name in a locked table each time (about 2 %).
- Direct3D calls on a thread of their own (DXVK's part of the game thread is about 10 %): much work and risky.

## Hitches
Without pictures being taken only a few frames of 15-30 ms remain, at changes of scene (Convoy Chase, Fix the Plane).
