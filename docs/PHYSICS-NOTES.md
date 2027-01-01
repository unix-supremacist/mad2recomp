# Frame rate and physics

The game was made for 60 fps on PC (30 US / 25 PAL on PlayStation 2). What went wrong at other rates, and what the recomp does.

## 1. The time step (`source/runtime/native_timestep.h`, `MAD2_TIMESTEP=0` = as shipped)
`AlchemyCommonLib` `getTimeStepAndScale` limits a frame to 1/120..1/20 s: above 120 fps everything runs too fast, below 20 fps in slow motion. Three callers: viewer,
physics link (`havokLinkCommonLib`, cuts long steps into 1/120 s itself), scripts (`PlacementRTLib` -> `System.Frame Rate Scale` = time * 60). All get 1..100 ms now.
The limits are folded into the translated code, so the function is hooked by address in `xrc_dispatch`; patching the constants in memory does nothing. Works in retail and demo.

Alex, Waterhole, speed original/fixed: 10 fps 4.57/9.17, 15 fps 6.92/9.16, 60 fps 9.15/9.15, unlimited (125) 9.89/9.16. Left over: his jump is lower at 10 fps (2.0 instead of 2.6).

## 2. Script lines that only fit 60 fps (`tools/content/build_framerate.py`, part of the new-cheats packs)
- **Golf ball stop** (12 levels): speed / (1.05 * scale) per frame while held. At 90 fps that is / 0.70, so the ball shot off the course. Now / (1 + Golf_Stop * scale), Golf_Stop = 0.05.
  Cheat **Ball Stopper (72 fps)**: at 72 fps the original divides by 1.05 * 60/72 = 0.875, the ball gets 14 % faster every frame. `native_timestep.h` writes `Golf_Stop` in every step so that
  the product over a second is the same at any frame rate: k = (0.875^(1.2 s) - 1) / s with s = frame time * 60.
- **Mort rolling** (`Mort_Player.ai`): the stick's push is scaled, the brake above the top speed (0.1 / 0.2 per frame) was not. The cause of PAL PS2 being faster than US.
- **Pushes that happen once but were scaled**: Mort's launchers, bumpers and boosters, the kicked moles (`MoleCarryingCrate.ai`), Gloria's pepper charge, the roller of FixThePlane.
  The operator of the product is set to NO_OP, so the plain (60 fps) number is used. **Moles: twice that** (`CONSOLE`, 2026-12-25): their script is the same on PS2, which runs at 30 fps.
- **Pace of the running moles** (2026-12-25, `WALK` in build_framerate.py). Engine, ActorInfoLib +0x3890: each frame braking * time comes off the speed, push * time is added up to the top speed, then the physics step costs a part of it.
  ActorParameters (ActorInfo +0x148): +0xc top speed, +0x10 push, +0x14 braking, in feet. The mole had 12 / 60 / 50: with so little left over it hardly gets to 12, and the more frames the slower. Now 10 / 200 / 50.
  Median pace, original: 3.0 m/s at 30 fps (starts at 2, builds up to 3.3), 1.5 at 60; now 2.8 / 2.9 / 3.0 at 30 / 60 / 120. High kicks reach about 60 at 30 and 120 fps. (`MAD2_POSACTOR` used to search the memory every 90 frames and held the game up for 0.3 s each time, which cut runs and flights short in the traces; now every 10 s.) The first 0.7 s of a high kick is close to the original's 30 fps at all three rates.
  Others with a small margin (Gloria 23 / 55 / 36, some birds) were left alone.
- **Moles on barrels** (2026-12-26): `MoleRidingBarrel` had 0 / 5.5 / 16. Median pace, original: 3.44 m/s at 30 fps, 1.97 at 60, 0.90 at 120. With 11.5 / 200 / 50: 3.45 to 3.5 at 30, 60 and 200 fps.
- **Beams (tightropes)** (`build_voices.py`, `beams()`): Alex's tilt grew by a fixed step per frame. The step is now multiplied by the script's own `framerate ratio` (elapsed time / 0.017), in the four levels with beams.
- **Soccer** (`build_checkpoints.py`, `island()`): the slowing down of a tackle and the goalie's acceleration were fixed amounts per frame; now times the frame time. At high frame rates straight kicks curved. The shoot-out ball's pull towards the goal is switched off: the original does not show one.
  Beams and soccer were found by reading the scripts; the paces of the moles are measured.

Mort over the boosters (z after 2 s, start 93), original/fixed: 25 fps 126/107, 30 fps 121/107, 60 fps 107/107, 90 fps 107/109, unlimited 106/109. His walk was never affected (2.9/s).
Golf stop at 10 fps: the ball stands 0.3 s after the button in both versions; on the way there the original is in slow motion (5.5/s instead of 22/s).
(Before the change of 2026-12-25:) Moles, spin with Melman held in their path: original 6..11 high at 30 fps and about 1 at 60; fixed about 1..2 at 60, 90 and unlimited (30 fps not clear: few hits). The headbash flight (64 high) is a scripted path,
the same at every rate. 60 fps behaves as before in every measurement. FixThePlane's roller and the pepper charge use the same method but were only checked for starting without a crash.

- **More lines that ran once per frame** (2026-12-26, `tools/content/frametime.py`; 60 fps stays as it was):
  - Melman's clinic, moving the bed (`build_voices.py` `steer`): 9.9 m in 1.76 s at 30 fps, 15.6 m in 1.25 s at 60, in 0.31 s at 240. Now about 15.5 m in 1.25 s at all three.
  - Mort aiming the slingshot in Up to the Plane (`build_checkpoints.py` `slingshot`): half a degree per frame. Now 30 degrees a second.
  - Mort's copter in Fix the Plane (`build_framerate.py` `copter`): turning, the way it is turned round at the edge of the map, the sideways push, the fading of tilt, roll and speed, the build-up at the start. Lift, tilt and roll were made for any frame rate already.
  - Diving (`build_voices.py` `dive`; Wooing Gloria, Island Fever, the four `DivingLocation_*`): `StickRotationReader.ai` compares the last six frames. At high rates a pad reports less often than the game
    draws, so frames without a change counted as "the stick rests" and flips broke off. Now the looks are at least 14.5 ms apart. A stick turned slower than about once a second is lost at 60 fps in the original too.

## 3. Cheat "Fast Mort (PAL PS2)" (`Cheat_PalMort`, code Hippo Monkey x4 = 2 5 2 5 2 5 2 5, Duty Free and pause > Extras, 2026-12-23)
Mort's Adventure as on a European PlayStation 2, at any frame rate. The scripts of the US disc (`LEVEL_08/MORTS_1.BLD`, unpacks with `mad2repack`) were compared line by line with the PC's; Mort's
physical data are identical, only these lines differ or depend on the frame time (`System.Frame Rate Scale` = 60 / fps: 2 at 30 fps, **2.4 at 25 fps**):

| | PC (60 fps) | PAL PS2 (25 fps) |
|---|---|---|
| brake above the top speed | 0.1 / 0.2 per frame = 6 / 12 per s | 0.1 / 0.2 per frame = 2.5 / 5 per s |
| see-saws (Pinball_Launcher) | 55, 45, 70, 60 | 27, 24, 33, 30 x 2.4 = 65, 58, 79, 72 |
| bumpers | own number | 22 x 2.4 = 53 |
| boosters | own number | own number x 2.4 |
| Mort's own hops | 35 / 30 | 35 / 30 x 2.4 = 84 / 72 |

The level reads four globals (`Mort_Push`, `Mort_Brake`, `Mort_Brake2`, `Mort_Platform`; `build_framerate.py`), `native_cheatvars.h` block 3b1 sets them. Measured over the boosters (top speed): normal 16/s, cheat 23/s at 60 fps
and 24/s at 25 fps, original PC script at 25 fps 24..25/s. Without the hop change the cheat at 25 fps follows the original's path at 25 fps to 0.1. No PAL disc was looked at: 25 fps is put into the US disc's script.

## 3b. Cutscenes: 30 steps a second at any frame rate (2026-12-27)
Two causes, both gone in the ordinary way of running (nothing to do with a fixed logic rate):

- **No blending.** Scene figures and scene cameras use a streamed format of their own: whole poses (`hkQsTransform`, 48 bytes a bone), 30 a second, loaded in chunks. `TfbHavokLibrary` 0x5a22af50 rounds the time down to a pose and copies it.
  All other formats of Havok are blended. `source/runtime/native_sceneblend.h` (hook: `source/patches/TfbHavokLibrary.scene.edit`) blends towards the next pose. Not over a jump (a bone goes much further than in the step before and after: a
  cut). At the last pose of a chunk the next one is not loaded yet, there the movement goes on as it was. Object: +0x0c length in s, +0x10 bones, +0x30 bytes in all, +0x3c loaded chunk, +0x40 where it begins, +0x44 its size, +0x4c users.
- **An uneven clock.** A scene follows the position of its sound (`igAudio` 0x32003270), which FMOD moves on once per mixed block (21 or 43 ms). `source/runtime/native_soundclock.h` lets it run on evenly, up to 45 ms behind, never ahead.

Opening scene of Waterhole at 120 fps, time between two poses: 33 ms on average, 95 % within 50 ms; now 8.3 and 9.1 ms, the camera likewise. Switches: `MAD2_SCENE_BLEND=0`, `MAD2_SOUND_CLOCK=0`.

## 3c. Fixed per-frame script arithmetic in the eight levels (2026-12-31)
`tools/content/frametime.py` (`Scaler`) and `tools/content/build_framerate.py` (`Rates`) now multiply the fixed per-frame amounts in ConvoyChase, FixThePlane, MartyRace, BraveNewWild, RitesOfPassage, Waterhole, Prepare2Launch and Prepare2Launch_Plane by `System.Frame Rate Scale` (1 at 60 fps). Multiplicative decay `x = x * k` becomes `tmp = x * (1-k); tmp = tmp * scale; x = x - tmp` (or `+` for `k > 1`); additive `x = x +/- c` and `IncValue` / `DecValue` scale the delta; a `Displace` strength that is an expression is evaluated into a scratch value and scaled before use. The scratch variable must have the script-number type (`OpCreateVariable` +0x24/+0x28 external keys `0x310cf053`/`0xf0185e33`): putting arithmetic into an object-typed variable such as `SoundRef` crashes the typed setter. Free number-typed variables are reused, otherwise a number-typed declaration is cloned; `check_scopes.py` verifies no script takes another script's variables.

- **ConvoyChase (25 lines):** BoxScript drag (`0.996`); WaterParticleController water drag (`0.95`); Patrol_Temp speed limits (`0.95`, `1.1`), collision heading kick (`4`) and collision `Displace` push; CollisionBox and Racer_Script `Displace` pushes and `+/-5` heading; Player_Temp throttle/drag (`2.5`, `0.5`, `0.75`, `0.4`) and three `DecValue` throttle-decay lines; Jeep_Guard1 thrown tumble facing (`5`).
- **FixThePlane (27 lines here, after the existing `copter` fix):** Mort_Lander_Easy rotor spin-up/down (`1.02`, `0.99`, `1.1`, 6 lines), neutral TiltBuffer drift (`0.1`), reticle particle pulse (`1.05`, `0.975`, 3 visual lines; the `0.975` horizontal-length line stays with `copter`); Copter_Crash bounce speed loss (`0.8`); Bouncy_Wheel loose-wheel rolling (`7`, 3 lines) and variable SpinValue/TiltValue additions; Lander_Bullseye facing (`0.5`, `10`, 8 lines); Rico_Jeep_Axle rolling (`13`, 3 lines).
- **MartyRace (6 lines):** RhinoRacer speed loss (`0.9`) and facing (`7`, `30`); EnemyRacer facing (`7`, `30`); RACEWaterTrap water drag (`0.95`).
- **BraveNewWild (11 lines):** BoulderChunk/Boulder_MiniChunk breaking drag (`0.95`, 3 lines); BoulderNew shaking facing (`1`, 2 lines); BeeFlower drag (`0.8`) and plain `Displace` strength (`0.1`); CS_Melman facing (`17`, 2 lines); Chunk_Any_Color variable facing addition and relative-tilt increment.
- **RitesOfPassage (30 lines):** RoP_DodgeballMango speed change (`0.125`) and variable relative-tilt additions; RoP_CanyonPondFish roll (`5`); Rings_Alex_Master roll (`6`) and orientation increments (10 lines); Rings_Alex_collectable orientation increments (3 lines); RoP_Chairs_Player (`2.5`, 10 lines); RoP_Chunk_Any_Color variable facing addition and tilt increment.
- **Waterhole (20 lines):** Croc_Boss_Fruit_Thrower speed (`0.7`); Geyser horizontal speed (`0.85`) and vertical-difference (`15`); Item_Pickup variable facing additions and facing `0.2` (2 lines); MonkeyMover facing (`10`); Fish_ambient air max speed (`0.2`, `1`); Water_Patrolling_Crocs vertical offsets (`0.05`, `0.01`, 3 lines) and alpha (`1`); Wirecutter_pickup/Tools_to_pickup vertical offset (`0.2`); Chunk_Any_Color and Plant_Barrier_Explode variable facing addition and tilt increment.
- **Prepare2Launch (2 lines):** Player_Marty roll (`+/-2`) while held by the tip (the kick script's reserved variables are excluded).
- **Prepare2Launch_Plane (15 lines):** Rings_Alex_Master roll (`6`) and orientation increments; Rings_Alex_collectable orientation increments; Rivet_Collectible facing (`3`).

Headless Linux checks: all eight levels run (18-20 s each, no crashes), repeated ConvoyChase chases at 60 fps with the pad held are crash-free (24 runs), and a ConvoyChase trace with the same held input gave distance after the 64 m start teleport of 216.7 m at 60 fps before the change and 216.4 m after; at 6 s the old build was 222.2 m at 120 fps and 222.5 m at 240 fps, while the fixed build was 217.3 m and 217.0 m. 60 fps positions stayed within the run-to-run timing variation before collisions. Real Windows, phone and Xbox verification remains.

## 4. For comparison: a fixed number of logic steps a second (`source/runtime/native_tick60.h`, off by default, 2026-12-26)
setlore's fix for the mod loader (mad2fps), rebuilt: the game's events and scripts run only when a 60th of a second is over, however many pictures are drawn; the pictures between two steps are moved on by the last movement.
`MAD2_TICK60=N` (N steps a second, 10 to 1000; 1 = 60; launcher: Game logic, Graphics page: "Fixed rate, whatever the frame rate"; with fewer pictures than about N + 8 % there is one step for every picture, as without it), `MAD2_TICK60_SMOOTH=0` without the movement in between. It cures every fixed amount per frame at once, also those not known yet,
and costs the smoothness and quick answer of a real high frame rate. The fixes above stay the ordinary way. At 240 fps: 250 steps for 1000 pictures.

**The jump boost (landing slide)**, a quirk of the original at any frame rate, is **kept by default** in both ways of running the logic, matching mad2patch v1.2's `Boost=1` default: when a step ends exactly at the ground, the next one turns the whole fall into speed forward
(9 m/s become 20) and the player slides on. Seen from outside (`t60_run`): falling faster than 6 m/s before a step, not after it, faster sideways by more than 1 m/s and about as fast in all. setlore counted
11 % of the original's landings at 60 fps and 26 % at 240. Removing the boost is opt-in: menu Graphics **"No speed boost out of a landing"** (off by default, on = removal) or `MAD2_LANDING_SLIDE=0`; `MAD2_LANDING_SLIDE=1` keeps the original behavior (same as default). The correction matches mad2patch's test and applies in normal and fixed-rate modes. `MAD2_LANDING_LOG=1` lists the landings.

**Mouse look** (`source/runtime/native_mousefix.h`, adapted from setLore's mad2patch v1.1, MIT): the camera reads the DirectInput mouse movement per step from the controller's list (igDisplay 0xa720, fields 6 and 7) and ignores 5 counts or fewer (ViewportRTLib 0x9a5b..0x9e30). With `MAD2_TICK60` each step gets the counts of its own step interval in whole counts and keeps the rest for the next step; at more than 60 steps a second it uses the 60 Hz allocation. In the ordinary one-step-per-picture mode, above 60 pictures a second slow movements use a virtual 60 Hz whole-count allocation so they cross the dead zone, while movements already larger than the dead zone pass every picture untouched; at 60 fps and below nothing is changed. `MAD2_MOUSE_FIX=0` turns it off, `MAD2_MOUSE_TRACE=1` logs allocations. Switches: `MAD2_MOUSE_FIX`, `MAD2_MOUSE_TRACE`.

The **debug camera** moved a fixed amount per frame in every level; `tools/content/build_freecam.py` multiplies it with the frame time.

## Remaining fixed-per-frame items
The audited gameplay values and clear per-frame object spins above are converted in those eight levels. Left unchanged in this pass: shared common-script camera smoothing, timer-gated or event one-shots, paired state-machine UI animations, and cutscene/camera edge cases that were not verified. `MAD2_TICK60` (section 4) remains the blanket fixed-rate option, and another search can still find such lines in these and other levels.

## Measuring
`T=dir PADS=.. EX="VAR=.." tools/test/physics.sh LEVEL SECS "KEYS" FPS...` then `physics.py FPS...`. `MAD2_POSTRACE=file` (time and position of the player; `MAD2_POSBALL=1`: the golf ball; `MAD2_POSACTOR=name`: an actor. Stick bits in
`MAD2_PAD_SCRIPT`: 0x10000 left, 0x20000 right, 0x40000 up, 0x80000 down), `MAD2_POSSET="ms:x,y,z"` puts the player somewhere (`MAD2_POSHOLD=1` keeps them there). Use the pad only: a second key press of `MAD2_KEY_SCRIPT` was ignored in Mort's level.
