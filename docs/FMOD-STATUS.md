**Since 2026-12-23** fmod is translated at every build: byte changes `source/patches/fmod.txt` (was `fm2out/fmod_patched.dll`), the channel-list fix `source/patches/fmod.channel-walk.edit` (was `tools/fmod/patch_channel_walk.py`), list `source/maps/ghidra-merged-demo/fmod/`. The commands below are history.

# FMOD bring-up status (updated 2026-12-19)

## Dialogue freeze (2026-12-22): fixed in `bin/mad2-retail`
Symptom: picture stops during dialogue (seen at Phil / the slot machine in Fix The Plane while pressing A), music keeps streaming, log repeats
`dispatch ... ra=1008664b/10063b39/10051fdb`. Probably the old "FMOD mixer spin" from the open items (same log), not proven for every case.
- **Cause:** `System::update` (fmod.dll 0x1004e390) walks the playing-channel list (system+0x150). It saves the next channel, then stops the finished one.
  SoundRTLib's own thread (0x624016e0) can stop that saved channel in between (no game DLL sets a channel "sound ended" callback, as setLore's
  mad2patch checked). The channel is then in the free list (head system+0x308), whose end the walk does not know: endless loop on the main thread.
  Read from two frozen games: playing + free = 32 channels, both lists intact, main thread inside the free list. The retail .exe can hit it too.
  The new gate below keeps the two threads apart; this walk check stays as the last guard for a channel taken out in any other way.
- **Fix:** `tools/fmod/patch_channel_walk.py` on `source/gen/modules/fmod/src/page_1004.c`: check the saved channel is still in the playing list, else end this
  frame's walk. Logs `mad2-fmod: next channel was freed during the update walk`. Regenerating the fmod C loses the patch: run the script again and recompile page_1004 (its cmd.json).
- **Result:** sound on, Phil dialogue: before, 9 freezes in 121 runs (68 with default locks: 7; 53 with real locks: 2). After: 0 in 44, guard fired in 8, and those
  runs end in the card arena like the others. Slot machine after: 0 in 8, guard fired in 1. All 45 non-demo levels booted for 1000 frames at full speed on
  the final binary, sound on, no crash, each picture checked. One hang during loading (1 of 121, before the fix, all threads waiting) is not explained and not fixed.
- `MAD2_REAL_CS=1` does **not** fix it (2 of 53 runs still froze here). igAudio only takes its lock in one unrelated function (10001c5e). Default left as it was.
- Also fixed: two threads opening files at once could be given the same slot in the runtime's file table (`g_fh`), now claimed atomically.
- Not rebuilt: `source/runtime/win32_runtime.c` / the Windows build (the log hook is weak, so it links without it). (backups in bin/ deleted 2026-12-23),
  `source/runtime/linux_runtime.c.pre-reallocks`, `.cache/pre-channelwalk-backup/`.

## Two stops at once (2026-12-23)
The game stops some sounds on a thread of its own (SoundRTLib 0x624016e0), while FMOD's update on the main thread can stop the same channel. FMOD marks a channel as "being stopped" (0x80 at +0x68 of the real channel) and answers a second
stop with 0, but sets the mark only after a call that can take a while: both threads got past the check and the slower one used the emptied slot (crash, fault address 0x5c), or stopped a new sound that had taken the slot.
`source/patches/fmod.double-stop.edit` + `mad2_fmod_stop_enter/leave` (linux_runtime.c) claim the channel before the check; whoever comes second gets FMOD's own answer 0. The log then says "channel ... is already being stopped by another thread".
Proof: with the overlap forced (background stop held for 250 ms, the update stops the same channel meanwhile) 4 of 4 runs crashed the same way without the fix, 0 of 4 with it.
Since 2026-12-29 the claim is inside the FMOD thread gate below (B1).
Not handled: if PipeWire is restarted while the game runs, the game stays silent until it is started again (SDL's pipewire output does not come back by itself).

## Sound-thread gate (2026-12-29, B1 adapted from setLore's mad2patch v1.1, MIT, `licenses/mad2patch.txt`)
Two threads touch FMOD's playing/free channel lists: the main thread in `System::update` (0x10061ca0), its event update (0x100863a0),
`playSound` (0x1005c1c0) and `Channel::stop` (0x1001ea00), and SoundRTLib's own thread (0x624016e0), which stops finished streams and walks the
playing list in `Sound::release` (0x10050420). If one takes out the channel the other kept as "next", the walk runs on into the free list for ever
(`Sound::release`, holding the mixer lock: total freeze when music or speech ends), or the two use a slot just emptied (0x15b78 reading 0x5c,
0x4e337 reading 0x13c).
- The main thread holds a gate (`busy`) around those calls; the other thread waits for it (`alone`). A stop from the other thread is handed to the
  main thread for its next tick (`mad2_fmod_asked`, called from `native_tick60.h`); when the main thread is not ticking (loading) the other thread
  does it alone, and the channel's id (+0x70) is checked first (else FMOD's 0x24). Every wait has a limit (20 ms update/events, 50 ms play/stop/
  release on the main thread, 0.5 s alone); a timeout runs as shipped, so nothing can deadlock. Changes: `source/runtime/linux_runtime.c`,
  `source/patches/fmod.{update,events,play,silence,double-stop}.edit`, `source/runtime/native_tick60.h`. The old walk check in
  `fmod.channel-walk.edit` stays as a guard.
- Test switches: `MAD2_FMOD_GATE=0` runs without the gate and hand-over (as before); `MAD2_FMOD_GATE_LOG=1` prints the counters every 10 s of
  ticks; `MAD2_FMOD_STALL=lo:hi:n` test-only: pauses the main thread that many ms before every nth System::update;
  `MAD2_FMOD_FORCE_ALONE=1` test-only: the sound thread does not hand stops over (as if the main thread were loading);
  `MAD2_FMOD_STOP_DELAY=ms` test-only: sleeps that long in a sound-thread stop while it holds the gate.
- Proof (Proton/Linux headless, installed test copy, sound on, `MAD2_LEVEL_SCRIPT` Waterhole -> IslandFever -> Waterhole): a real level switch
  handed a stop over (`stops main=1 asked=1 done=1`, `rel=6`, no crash, no hang). Forced `MAD2_FMOD_FORCE_ALONE=1 MAD2_FMOD_STOP_DELAY=300` on
  the same switch: the sound thread stopped alone (`alone=1`) while the main thread's gate waited 8 times and timed out 8 times (walking on as
  shipped) instead of entering at the same time, no crash. `MAD2_FMOD_GATE=0` with the same forced switch: alone=1, no waits. The underlying
  0x15b78/0x4e337 race itself was not reproduced in the recomp in these runs.

## Crash / audio-server stall audit (2026-12-19)
Guest threads run truly in parallel (the GIL is opt-in, `MAD2_GUEST_GIL=1`), but several emulated primitives assumed
they did not. Fixed:
1. **Critical sections were no-ops** for FMOD (only `MAD2_REAL_CS=1` made them real, via a 512-slot linear table that
   could silently fill). Now `runtime/linux_runtime.c` backs every critical section that **FMOD (0x10000000-0x101a5000)
   initializes** with a real recursive pthread mutex (8192-slot hash table, tombstoned deletes, lock-free lookup,
   OwningThread/RecursionCount written back to the guest struct). `MAD2_FMOD_CS=0` restores the old no-op behaviour;
   setting `MAD2_REAL_CS` (to **any** value, even 0: it is a presence check) still makes *every* module's critical
   sections real. A blocked Enter releases the guest GIL if it is on. A full table logs `mad2-cs: TABLE FULL` once.
   Since 2026-12-23 igCore's are real as well (`MAD2_CORE_CS=0` = off): an insert into its file request list could meet a slot that a removal had just cleared, a rare crash while loading, reproduced with a pause in the insert; many starts at once: `tools/test/many_starts.sh`; igAudio, igSg, igInsight are still no-ops by default.
   `MAD2_REAL_CS=1 tools/atomics/regress.sh realcs` passed (Waterhole + SM64-Bob 200 s each, 0 crashes, fps 58.8-60,
   no drops, table never full), so widening the default (at least to igAudio's range) is viable but not done yet.
2. **`Interlocked*` imports were plain read/modify/write**: now `__atomic_*` (Increment/Decrement/Exchange/
   CompareExchange), plus a new `InterlockedExchangeAdd` (an unhandled import used to `exit(42)`).
3. **Inline `lock` instructions in translated code were not atomic** (XRC emitted `lock xadd`/`lock cmpxchg`/`lock add`/
   `xchg [m],r` as load-op-store). igCore's igObject ref/unref is `lock xadd`, so parallel threads lost refcount updates
   (premature frees, the most plausible source of the igSg/igCore crash sites). The shipped generated C was patched in
   place with `tools/atomics/patch_atomics.py` (igCore 1025 sites, msvcr80 81, igGfx 4, AlchemyCommonLib 2; backup in
   `.cache/pre-atomics-backup/`) and those pages recompiled. `tools/atomics/survey_all.py ROOT [GENDIR IMGDIR]` lists every
   lock site in translated code and whether it is atomic (all of `source/gen`, `source/gen-retail`; the demo exe's
   `source/demo-exe` checked with `patch_atomics.py input/recomp/Mad2.exe source/demo-exe/src`: no lock sites). The only
   remaining non-atomic one is AWL's `xchg [esp],eax` (a thread-private stack swap). fmod.dll itself has no inline lock
   ops (its sync is all imports, see 1-2). **Retranslating with `xrc.pre-merge` drops these**; the merged XRC
   (XRC-UPDATES.md) emits them itself (`XRC_ATOMIC=0` off): compile-tested, not yet linked into a running build.
   This is the plausible fix for the igSg/igCore crash class, not a verified one (those crashes did not reproduce).
4. **Sink never recovered from a failed device open**: if SDL/pipewire init or the stream open failed once (e.g. the
   Bluetooth sink dropping), audio stayed off for the session. Now only `MAD2_SND_OFF` or a missing library is permanent;
   otherwise the sink thread retries the open every 2 s (`mad2-snd: output device opened on retry`).
5. Latent: `QueryPerformanceCounter` now counts from process start (minus 1 s) instead of the raw monotonic clock,
   so FMOD's `QPC*1000000/QPF` (signed 64-bit) cannot overflow on long-uptime hosts. QPF stays 10 MHz.
6. Dormant (winmm path, not used by FMOD's DirectSound output): `timeSetEvent` and waveOut callbacks were handed the
   **base** of their guest_alloc'd scratch stack as the stack pointer, so the callback's pushes trampled the heap block
   below it; waveOut also leaked 16 KB per buffer. Now they get the stack top; waveOut uses one cached 16 KB stack per
   host thread (a fresh one when callbacks nest).

Audio-server stalls: a frozen or busy-spinning game does **not** stall PipeWire for other clients (tested by stopping the
process with SIGSTOP while another client played on the real Bluetooth sink: no gap). The user's incident lines up with a
Bluetooth transport failure logged by PipeWire/WirePlumber just before it (16:01:24), not with the game. Fix 4 makes
the game recover from that kind of device loss. FMOD's mixer thread showing up "spinning" in a profiler is its normal
output loop, not a hang.

Crash cores from the recent cluster were all in igSg/igCore game code on threads running experimental SM64-Bob override
builds (since deleted), none inside fmod.dll; they cannot be reproduced on the current tree.

Regression (bin/mad2-retail with all of the above, audio on, `tools/atomics/regress.sh`): Waterhole 200 s and SM64-Bob
200 s, 0 crashes, 60 fps, 199/199 sink reports with dropped=0. Runtime sources `*.pre-audiofix` next to each changed file.
Audio now plays: FMOD mixes real PCM and a host sink sends it to SDL3 (pipewire/pulse/alsa).
Verified: normal ./run.sh on Waterhole_Demo and ConvoyChase_Demo, continuous nonzero PCM (SDL disk driver capture, rms 3-5k)
and on the real pipewire sink. FMOD-side peaks per stream: music ~1.0 @vol .45, voice lines ~1.0 @vol .8.

## What was wrong / fixed
1. 35 FMOD functions were untranslated (stubbed to FMOD_ERR_INTERNAL), incl. channel pan code -> every channel's
   connection level matrix stayed 0 -> silent master mix. gen/modules/fmod regenerated from fm2out/fmod_patched.dll with
   fm2out/function_map.csv (backup of old gen: fm2out/fmod_before_fullmap). Regen command:
   xrc --exe fm2out/fmod_patched.dll --override mad2-demo --data <dir with function_map.csv> --all --out gen/modules/fmod/src --table gen/modules/fmod/xrc_table.c
2. 1009db40 is _CIlog (fldln2;fyl2x): added `x87_helper 1009db40 1 1` to overrides/mad2-demo/xrc.cfg, host math table entry,
   and regenerated. (Stubbed before; streaming music/voice depend on it.)
3. Fake IDirectSound8 now answers GetCaps/GetSpeakerConfig (stereo) instead of leaving out-params unwritten.
4. New runtime/native_audio_sink.h: follows the fake DSB's wall-clock play cursor on a host thread and pushes the bytes
   into an SDL3 audio stream (push only, never calls guest code). MAD2_SND_OFF=1 disables, MAD2_SND_LOG=1 logs levels.
5. CreateFileW handled alongside CreateFileA.
Notes: igAudio asks for FMOD_SPEAKERMODE_PROLOGIC (7) when its surround flag is set; that is left as the game wants it.
Capture for tests: SDL_AUDIODRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=out.raw (SDL3 name; raw s16 stereo 44.1k).
Open: occasional load-time hangs (pre-existing load race), initializer 560334ab has no translation (skipped).

## Verification tool
MAD2_FMOD_PEAKS=1 prints every 5 s, per playing FMOD channel, the sound name ('S' prefix = stream, 'm' = memory sample),
FMOD's own post-volume wave peak and max channel volume. Verified on the current build:
- ConvoyChase_Demo: music 'Jeep Chase Loop Fix' peak ~1.0 @vol .45; voice lines JC_Intro2_PRIVATE / JC_Intro3_SKIPPER /
  JC_GasAndSteering_SKIPPER peak 0.8-1.0 @vol .8; 'Madagascar Fail Ditty' stream peak ~.9; SFX loops/impacts nonzero.
- Waterhole_Demo (230 s run): level music/dialog stream 'GLOBAL.ARC' peak .4-1.0 @vol .45 continuously; SFX (fire, elephant
  roar, footsteps, birds) nonzero. 
Game-only capture (Waterhole, real pipewire driver, game routed to a private null sink, 140 s): continuous output, RMS 3-5k, peaks 10-22k;
looping music stream peak .98 @vol .8; SFX nonzero. Tags in MAD2_FMOD_PEAKS: M = looping stream (music), V = non-looping stream (voice), m = memory sample.

## Pitch + hiss fixes (2026-12-12, session 2)
User report: voices slightly deep, constant hiss.
1. **Deep voices**: engine calls `System::setSoftwareFormat(48000,...)` (mix rate 48000) but FMOD sizes its DSound buffer for 44100
   (root cause of the 44.1k label not found). FMOD mixes 48k frames; playing them as 44.1k = 8% slow/deep. Fix: runtime records the
   mixer rate from setSoftwareFormat and creates the fake secondary DSB (pacing + sink) at that rate (`DSB rate 44100 -> FMOD mix rate 48000`).
2. **Hiss**: FMOD's mixer leaves **frame 0 of every 1024-frame output block as exact zero** (measured: 1000/1000 loud blocks). On loud
   material that is a ~47 Hz train of clicks = broadband hiss. Not the decoder (Ogg/ADPCM readData is bit-exact vs ffmpeg), not the
   resampler (cubic/spline/no-resample unchanged), not the x87 control word (MAD2_FCW_INIT), not the sink (MAD2_SND_LAG_MS).
   Workaround in the DSB Unlock handler: a zero block-start frame between nonzero neighbours is replaced by their average
   (`MAD2_DSB_NOFIX=1` disables). Result: block-edge click excess 218 -> -7, energy above 12 kHz -33 dB -> -47 dB.
   Open: true source of the zero frame (somewhere between the DSP read at 0x1005abd3 and the PCM16 interleave copy at 0x1005acb8).
Diagnostic env vars added: MAD2_SND_DUMP=file (raw ring PCM), MAD2_SND_LAG_MS, MAD2_FMOD_PEAKS (now with noisiness, M/V/m tags),
MAD2_FMOD_MUTE=1 (all sounds) or substr[,..], MAD2_FMOD_VOL=1 (log every volume change with its caller, and the master volumes), MAD2_FMOD_MIXRATE, MAD2_FMOD_RESAMPLER, MAD2_FMOD_DECTEST=file@hexoff,hexlen (+MAD2_FMOD_DECMODE),
MAD2_FCW_INIT, MAD2_DSB_ZEROS, MAD2_DSB_LOCKLOG.

## Sink jitter + dispatch speed-up (2026-12-12, session 2)
- **333 ms audio spike**: the sink kept only ~5 ms queued, so a late scheduler tick starved the (Bluetooth) device. Fixed by an
  80 ms silent prebuffer at stream open (`MAD2_SND_PREBUFFER_MS`, default 80); user confirmed audio is clean.
- **Frame rate** (profiled with `perf record -t <hot tid>`; symbols via `nm bin/mad2`): the game thread is CPU-bound and ~55% of it was
  the runtime dispatcher (`xrc_dispatch`/`translation_of`/getenv chain), because the inline cache is off for thread safety.
  Added a lock-free learned fast path (`mad2_fast_*` in linux_runtime.c): a target that once falls through every intercept to the plain
  translated call is cached and later jumps straight there (scheduler tick + trace ring kept). Never caches setSoftwareFormat/
  setDSPBufferSize, the race-guarded igCore targets or host-handled targets; disabled when any diagnostic-hook env var is set
  (list in `mad2_fast_enabled`) or `MAD2_NO_FASTDISPATCH=1`. Also `xrc_dispatch_ic` no longer calls translation_of while its cache is off.
  Result: Waterhole in-level ~41 fps -> ~80 fps (flat, looks capped), boot 80 s+ -> ~27 s.
  Gotcha: `run.sh N` sets MAD2_HANG_ALARM; do not treat it as a diagnostic hook (it silently disabled the fast path in my first tests).

## Input: Steam Controller + keyboard/mouse (2026-12-12, session 2)
- **Steam Controller** (dongle 28de:1142, Puck 28de:1304) is read natively via SDL's HIDAPI Steam driver. run.sh/run-retail.sh no longer
  ignore those devices (`MAD2_STEAM_SAFE=1` restores the old blocking; the old "kernel wedge" never reproduced). `native_xinput.h`: sets
  SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, a physical pad is the player's pad for every XInput slot the engine polls (the SDL virtual pad
  is only a placeholder), keyboard->pad mapping still merges in. Verified: both sticks full range, A, dpad, LB, analog triggers.
  Log lines: `pad attached ...`, `PHYSICAL pad buttons=...` (pre-keyboard-merge, jitter filtered, first 200 changes).
- **Mouse**: real cursor position/buttons (SDL_GetMouseState) for GetCursorPos, ScreenToClient (new), GetAsyncKeyState/GetKeyState
  VK_LBUTTON/RBUTTON/MBUTTON/XBUTTON, and the DirectInput mouse state. WM_MOUSEMOVE/WM_xBUTTONDOWN/UP are posted from the key pump
  (`MAD2_NO_MOUSE_MSGS=1` disables).
- **Native keyboard/mouse controllers now work (user-confirmed mouse).** The engine builds its own igWin32KeyboardMouseController from
  IDirectInput8::EnumDevices callbacks (0x2a007450 probe, 0x2a006ff0 findMouse, 0x2a008e40 createKeyboardControllers) and polls the
  keyboard (GetDeviceState 256) and mouse (Poll, GetDeviceState 16 = DIMOUSESTATE lX/lY/buttons) devices every frame (0x2a00a720).
  The earlier crash was the fake IDirectInputDevice8 vtable (19 slots, engine calls Poll = slot 25). Now: full 32-slot vtable with correct
  argc, device type chosen from the CreateDevice GUID (6F1D2B60 mouse / 6F1D2B61 keyboard), Poll/GetDeviceData/SetProperty/Unacquire
  answered, EnumDevices runs callbacks for devtype 2/3 (gamepads stay on the XInput bridge). `MAD2_DI_NOENUM=1` restores the old skip.
  Mouse state: position/buttons from SDL_GetMouseState, relative deltas = position difference between polls.
  The pad-bridge "mouse as right stick" experiment was removed (no controller emulation).
- Earlier root cause of the mouse crash (kept for history): the runtime skipped all EnumDevices callbacks, so igWin32Window recorded no
  mouse (window+0x43 = 0, window+0x50 / 2a03a4a0 null) and WM_MOUSEMOVE crashed in mouseMotion (null this).
- Still open: relative deltas stop at the window edge (no SDL relative mode / capture); synthetic WM_MOUSE* messages are still posted too
  (`MAD2_NO_MOUSE_MSGS=1` disables) - harmless but possibly redundant now.
- Intermittent: retail Waterhole once stalled at 10% of WATERHOLE.BLD streaming (0% CPU); not reproduced on 2 retries.

## Mouse capture + trackpad (2026-12-12, session 2; user-confirmed working)
- One locked mouse core (`mad2_mouse_poll_locked` in linux_runtime.c) feeds DirectInput deltas, GetCursorPos, mouse VKs and WM_MOUSE*.
- **Capture**: when the game hides the cursor (ShowCursor count < 0, now a process-wide count) SDL relative mouse mode is switched on
  from the serialized SDL service point (`mad2_mouse_apply_capture`), so deltas are unbounded; off again when the cursor is shown.
  `MAD2_MOUSE_CAPTURE=off|auto|always` (`run-retail.sh` now defaults it to `off` so the desktop mouse stays free; set `MAD2_MOUSE_CAPTURE=auto` to restore gameplay relative-mode capture). In normal mode deltas are position differences. Verified 2026-12-19 with `MAD2_MOUSE_CAPTURE=off` during gameplay: no X pointer grab and the pointer stays where moved (no relative-mode recentering).
- **Trackpad**: `mad2_xi_trackpad` (native_xinput.h) reads the physical pad's SDL touchpad (index 1 = right pad when there are two,
  else 0; the Steam Controller reports 2), finger motion x `MAD2_PAD_MOUSE_SCALE` (default 1400 px per full swipe) is added to the same
  deltas and to a virtual pointer offset clamped to the window; touchpad click = left button. Logs: `pad has N touchpad(s)`,
  `trackpad finger DOWN/UP`, `trackpad motion`.
- Not tested: Steam Deck / DualShock touchpads (same SDL API). Left-pad-as-something-else is not mapped.

## "Some voice lines never play" (2026-12-22): only in test runs
Julien's Duty Free intro and Skipper's first Convoy line were silent every time a test script started the game. Cause: `tools/test/run_game.sh` and `run_launcher.sh` set `MAD2_FMOD_MUTE=1`, meant as "mute", but the
value was a list of name parts, so exactly the sounds with a **1** in their name were muted (`DFS_1stTime_JULIEN`, `JC_Intro1_SKIPPER`, ...). `1` now mutes everything, as intended; `MUTE= run_game.sh ...` plays sound. The game started from the
launcher never had this setting.
