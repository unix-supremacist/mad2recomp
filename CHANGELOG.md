# Changes

## Unreleased

- **Issue #1: cheat pricing, Free Camera off sale, merged magnet families and All Shop rules.** One shared catalogue (`tools/content/shop_catalog.py`, generated `source/runtime/native_shoplist.h`) now classifies buyable cheats, shop goods and code-only cheats for Duty Free, pause, the title master code, achievements and docs. Free Camera is code-only (still has its code, Toggle row and saved state, but is not sold and the unlock-all code leaves it locked). Fruit Magnet, every repulser, Photo Album, the Monkey Match bonus card and Melman's Trash cost 10 coins; the permanent buyable total is 1595 against the 1600 coins obtainable in the 18 levels. Monkey + Cub magnets/repulsers are merged into the Monkey family, and Durian into Fruit (old codes unlock the merged cheat, old `.cheats` sidecars migrate without double-counting). Fruit Repulser covers peppers, carrots, durians and other lions' thrown mangoes. Penguin hats are Costumes only (no cheat/code/Toggle/master entries; legacy saved flags remain). Pause Extras is grouped into Cheats / Character Moves / Costumes / Minigames with submenus. All Shop / All Cheats count only the buyable list; unlock-all targets exactly those buyable cheats and preserves code-only states. New repulser-collection achievements cover cub, durian, pepper, carrot and mango (alongside coin and monkey).
- **More Players body variety.** Players 2–4 now get distinct compatible bodies wherever available: Alex the Waterhole lion and the Rites of Passage lions (Zuba, Makunga, Lion1 and Lion2), Gloria the two hippos and both Moto models, Melman the one other giraffe (repeated with a tint when the list is exhausted), and Private Skipper, Kowalski and Rico. Marty stays on his own zebra body as the documented exception. The extra cutscene figures live in `global.bld` (`tools/fold/figures_global.py`, with Waterhole, Rites of Passage, Wooing Gloria and penguins as delta sources) and remain available after restarts and level transitions; body selection has a deterministic per-character priority order, rejected incompatible rigs are logged and the next model is tried, and only an exhausted list falls back to player 1's body. Headless multi-player checks are separate from real controllers and console play.
- **Monkey Match Marathon achievement.** Finishing 10 Monkey Match rounds unlocks the new **Monkey Match Marathon** achievement. Every completed round result counts once across saved games (single-player win, tie or loss; multiplayer win or tie); starting a round or quitting before the cards are exhausted does not count. Headless verification used the real card-game result branches; real Windows/phone/Xbox play is still to be verified.
- **Technoblade Animal Chess AI.** A new buyable difficulty, **Jungle Chess Technoblade A.I.** (25 coins in Duty Free and pause Extras > Minigames), uses a native randomized alpha-beta search stronger than Sun-Tzu; moves stay legal and time-bounded, and normal play varies between games. Technoblade takes the first turn when facing a player (keeping Sun-Tzu and other difficulties unchanged), and beating it awards the new **Technoblade Never Dies** achievement (only a human win against Technoblade; AI-vs-AI, draws, losses and other difficulties do not count). Its defeat also counts as a Hard Animal Chess win for BestDifficulty_AnimalChess / Arcade Emperor. The purchase persists in the profile sidecar; old saves start without it. Headless/engine checks are separate from real Windows/phone/Xbox play.
- **Pause Exit submenu.** In normal story levels, pause now has one **Exit** item containing **Restart**, **Exit to Map** and **Exit Story** instead of three top-level items. The submenu reuses the game's existing handlers and confirmation dialogs; Checkpoint Select still opens its checkpoint list from Restart, Convoy Chase Restart keeps its replay mode (chase, hunt or free roam), and launch-level half handling stays with the original scripts. Pause branches for minigames, tournaments, map and demo are unchanged. Label translations are in all 10 languages. Tested headless with scripted pad and keyboard input (including confirm, cancel/back, checkpoint list and representative levels); real Windows/phone/Xbox gameplay remains to be verified.
- **Welcome to Africa Checkpoint Select (issue #6).** In a saved game that had finished Welcome to Africa, the level's startup copied Save Point 6 over the chosen `start_point` whenever `Wilds_Complete` was set, so Pause > Restart's checkpoint list always restarted at checkpoint 6. `tools/content/build_checkpoints.py` now handles BraveNewWild and applies the completed-level Save Point 6 before the chosen checkpoint, so all six checkpoints restart at their own points; Continue and the normal story still start at Save Point 6 after completion. Verified headless with scripted pad input on a completed-state save: the checkpoint values set Save Point and placed the player at their points (checkpoint 4 keeps its original roller cutscene before control), Pause > Restart -> Checkpoint 3 reloaded at checkpoint 3, and normal Continue stayed at checkpoint 6. Real Windows/phone/Xbox gameplay remains to be verified.
- **Headless/host verification only:** pack builders, catalogue and runtime compile checks passed in the host environment; real Windows/phone/Xbox gameplay is still to be verified.

## 1.0 beta 2 rc23

- **Xbox: optional SDL3-UWP backend.** Build the package with `--build --xbox --xbox-backend sdl3`; the default remains our own CoreWindow/XInput/XAudio2 code. Both downloads include `lib/uwp/SDL3.dll` and the Xbox package includes `SDL3.dll` (SDL3-UWP 3.4.22, zlib). `--xbox-backend sdl3` adds a package marker, or put a marker file named `mad2-uwp-backend-sdl3.txt` in `LocalState` to try SDL3 with a default package. SDL3 handles the WinRT window, gamepads and WASAPI audio; it needs Microsoft's UWP C++ runtime DLLs, and if `SDL3.dll` cannot be loaded, the log says so and the game falls back to the built-in backend. The game package and SDL3 backend are still untested on an Xbox; only the separate probe has run on one
- The Xbox Ubuntu build fix and the other rc22 changes are included

## 1.0 beta 2 rc22

- **Xbox build on Linux fixed:** on Ubuntu/Debian, `clang` and `g++-mingw-w64-x86-64` are enough for `--build --xbox`. The launcher now uses its own copies of the Store import libraries (`libwindowsapp.a` and `libxinputuap.a`), works with the older mingw-w64 headers, links the UWP C runtime (UCRT) instead of msvcrt, and the Windows launcher's toolchain compiles the Xbox package with Windows 10 headers (also when stdout is redirected, without a blocking dialog). The game package is still experimental and has not been installed or played on an Xbox
- The controller-state change and Slow-PC profile from rc21 are included; the Windows speed fix is still not confirmed on a real Windows PC

## 1.0 beta 2 rc21

- Windows and Xbox: the state of the controller is handed to the game directly. Before, Windows was asked about the game's memory first, about 7 times a picture (`WriteProcessMemory`, on Xbox `VirtualQuery`). The likely cause of about 20 pictures a second on a real Windows PC; not confirmed there yet
- Slow-PC profile: `last-run.log` also names the places in the program that call into Windows

## 1.0 beta 2 rc20

- **Xbox: experimental, untested.** Build a private package from your own finished install with `--build --xbox --game INSTALL_DIR`. The launcher generates the signing certificate, reports packages that exceed the size limit, and writes setup instructions. On Xbox the small test app ran; the game package has only been checked on the build computer.
- **Textures converted to ETC2 for the phone**: when **Send** copies the installed game to a phone that cannot read the PC's textures or has no Vulkan 1.3, the launcher converts the game's BC1/BC3 textures to ETC2 on the PC (DXT1 to ETC2 RGB8A1 with 1-bit alpha, DXT5/DXT3 to ETC2 RGBA8/EAC; same block sizes, in-place in every level `.bld`, localized `.pak` pictures such as the title and demo logos, and streamed `.texs`, compact pools kept, cached in the launcher's `etc2-phone` folder). The first game's minigame and story packs (`first-game-golf`, `first-game-rave`, `first-game-shuffle`, `first-game-level/<key>`) get converted `extra/` copies too (`etc2-phone-mad1`). DXVK-Sarek accepts the converted data behind the D3D9 DXT formats with `DXVK_SAREK_ETC2=1` (DXT1/DXT5 map to ETC2 formats and `textureCompressionETC2` is enabled); button icons are ETC2 too (`M2E2`). Verified on the Android x86-64 emulator with SwiftShader (title, Waterhole and modern touch icons render; logs show `DXVK-Sarek (ETC2 textures)` and `DXT1/DXT5 textures are ETC2`; the converted Shuffleboard replacement pack opens and renders its menu) and on the Redmi Note 8 (loading/legal pictures, title logo scene and crisp text render, modern icon atlas replaced); the BC decode fallback remains for unconverted data.
- **Android / touch**: camera movement is a trackpad by default: the free screen is one big trackpad that moves the game's mouse/camera like a Steam Controller touchpad (the left stick still walks and can be held at the same time; the menu takes the fingers while open). The old right-side camera stick is still there as an off-by-default option: **MENU → Settings → Touch controls → Classic camera stick** (`MAD2_TOUCH_CAMERA_STICK=1`); Volcano Rave forces it on for the level because its dance prompts need the right stick
- **Loading crash fix adapted from setLore's mad2patch (MIT)**: `igObjectList::append` now writes its entry before raising the count (with a barrier for ARM), so another thread walking the list cannot see a counted but empty slot while a level loads (`source/patches/igCore.object-append.edit`)
- **Repeated string pool lookups cached while drawing, adapted from setLore's mad2patch (MIT)**: `igInternalStringPool::setString` and its inlined copies tail-jump to the lookup at igCore 0x6d970, which took a system lock, hashed and compared for every draw call; while drawing on the main thread that lookup now remembers the canonical string by its text address (1024 slots), compares the text again every time, and the cached entry holds a reference to the string (`source/runtime/native_names.h`, `source/patches/igCore.names.edit`, drawing flag around drawFrame in `source/runtime/native_tick60.h`; `MAD2_NAMES_FIX=0` turns it off, `MAD2_NAMES_TRACE=1` logs counts, `MAD2_NAMES_CHECK=1` also asks the original lookup and compares). Headless Linux: Waterhole 6 s made 90,493 lookups, 90,000 hits and 493 misses; `MAD2_NAMES_CHECK=1` compared 90,000 hits with the original and found 0 different, and Waterhole -> IslandFever -> Waterhole compared 150,000 hits with 0 different and no crash. bench.py at 1280x720 (fix off -> on, same binary): IslandFever held 4.85M -> 4.56M cycles and playing 9.19M -> 8.65M cycles, Waterhole playing 12.48M -> 11.62M cycles, instructions 0.6-0.9 % lower per picture (held Waterhole cycles varied while its instructions fell 10.411M -> 10.326M). Not measured on real Windows, the Direct3D 11 backend or the phone.
- **Failed saves no longer hang at "Saving...", adapted from setLore's mad2patch (MIT)**: the game's file layer now reports host open/read/write errors to the engine with the matching Windows error code (access denied, full disk, read-only folder, missing path), and an overlapped save read or write that completes with an error gets its error status instead of staying "under way" (`source/patches/igCore.savelate.edit`, `source/runtime/native_savefix.h`); the save screen tries a resting error twice more and then finishes (0) or, after loading, shows the game's own damaged-data question (18) (`source/patches/ScriptInfoLib.savestate.edit`; `MAD2_SAVE_FIX=0` turns it off, `MAD2_SAVE_TRACE=1` logs it, test-only `MAD2_SAVE_LATE=TYPE:CODE` forces a pending save read/write completion error). Headless Linux: a read-only saves folder recovered from "Saving..." to the game's question and then the menu; a save file writing to `/dev/full` reported ERROR_DISK_FULL (112), retried twice and then started the level; forcing a write completion error gave the same retries and ended at state 0, while `MAD2_SAVE_FIX=0` stayed at "Saving..." (or stuck under injection); normal New Game still wrote `save_game0` (13568 bytes) and Waterhole ran. Not tried on real Windows, the phone or Xbox.
- **Whole save writes and empty saves treated as missing, adapted from setLore's mad2patch saves research (MIT)**: a new save is written to `save_gameN.tmp`, flushed and synced, and renamed over `save_gameN` when the game closes the file, so a stopped or crashed write cannot leave an empty or half save in its place; a failed flush or rename keeps the old save and removes the temporary file. An existing 0-byte `save_gameN` opened for reading is reported as missing, so the title skips that slot instead of showing "Game data is corrupt..." (a read-only, directory or symlink target still keeps the original open failure). Headless Linux: a 0-byte `save_game0` stayed 0 bytes, was logged as missing, slots 1-3 were scanned and the title slot menu showed New Game/Quit with no damaged-data question; a normal New Game wrote `save_game0.tmp` and renamed it to a 13568-byte `save_game0` with the same sha256 (`7a3106aa...`) as before and no `.tmp` left, and a second run read it (profile `save_game0` active); a temporary file pointing to `/dev/full` failed with ERROR_DISK_FULL (112), kept the old file and the savefix retry saved normally. Windows 32/64 runtime syntax checks pass. Not tried on real Windows, the phone or Xbox.
- **Windows folders with letters outside the code page, adapted from setLore's mad2patch saves research (MIT)**: the Windows runtime now reads `MAD2_*` folder settings from the wide environment as UTF-8 and converts file paths back to UTF-16 for its file calls (`fopen`, `stat`, `mkdir`, `rename`, `remove`, `access`, `GetFileAttributesW`, `MoveFileExW`), and finds its program folder and sets the working folder with the wide APIs, so saves and their backups/sidecars work when a user's folder has Cyrillic or Polish letters instead of turning them into `?`. Headless Proton check with the Windows 64-bit build and a Cyrillic save directory: the path kept its Cyrillic letters, a fresh save folder was made with `mkdir`, New Game wrote `save_game0.tmp` and renamed it to a 13568-byte `save_game0` with the same sha256 (`7a3106aa...`) as the Linux build, and the next scan read it back; the same build before this change logged `????` and every save open failed. Not tried on real Windows, the phone or Xbox.
- **Unused bone palette work skipped, adapted from setLore's mad2patch (MIT)**: `updateMatrixPalette` (igGfx 0x5ced0) no longer inverts and transposes every bone of a figure for each of its parts that is drawn while `softwareBlending` (igDxVisualContext +0x68) is off, which is false in alchemy.xml as shipped; the original's count at +0x70 still rises, and with software blending on or `MAD2_BONES_FIX=0` the original code runs (`source/runtime/native_bones.h`, `source/patches/igGfx.bones.edit`; `MAD2_BONES_TRACE=1` logs skipped calls). Headless Linux bench.py at 1280x720: Waterhole 10.934M -> 10.432M instructions (7.677M -> 6.971M cycles) on the held picture and 14.527M -> 14.027M instructions playing; MartyRace held 2.365M -> 2.326M instructions; a second run with the fix on repeated the same instruction counts. Not measured on real Windows, the Direct3D 11 backend or the phone.
- **Screen effect copy on the graphics card, adapted from setLore's mad2patch (MIT)**: while the screen effect (blur) is on, `igDxVisualContext::copyD3DSurfaces` (igGfx 0x55700) copies the whole picture between two same-size render targets with `StretchRect` instead of reading it back into main memory (`GetRenderTargetData` + `UpdateSurface`) every picture; partial or other copies, and a refusal by the card, still run the original way (`source/runtime/native_screencopy.h`, `source/patches/igGfx.screencopy.edit`; `MAD2_SCREENCOPY_FIX=0` turns it off, `MAD2_SCREENCOPY_TRACE=1` logs fast/slow). Headless Linux Direct3D 9 at 1280x720: DrMelman start held picture 9.63M -> 1.27M cycles (163 -> 2193 fps), with 4x MSAA and render scale 2 9.58M -> 1.71M cycles (125 -> 1207 fps), and the held pictures were byte-identical off against on in both settings; Waterhole and Credits started with the fast path and no crash. Not measured on real Windows, the Direct3D 11 backend or the phone.
- **Sliders left over a level change fix adapted from setLore's mad2patch (MIT)**: before `igObjectDirectory::reset` gives a level's memory back, sliders in ScriptInfoLib's `_sliderList` that point into those blocks have their pointers forgotten (+0x30, +0x34, +0x38, +0x40; not +0x3c), their time left is set to 0 and they are taken off the list; this is the original's rare crash in `igCore 0x56772/0x56777` from ScriptInfoLib when a lasting slider (cameras and the like) keeps writing into the next level's memory (`source/runtime/native_sliders.h`, `source/patches/igCore.sliders.edit`; `MAD2_SLIDER_FIX=0` turns it off, `MAD2_SLIDER_TRACE=1` logs resets/removals, test-only `MAD2_SLIDER_INJECT=1` points a slider at a block being given back). Tested headless on Linux: Waterhole -> IslandFever -> Waterhole ran with no crash; forced injection cleared two fields and removed one slider (37->36, 36->35, 7->6) on each reset, while `MAD2_SLIDER_FIX=0` left them unchanged.
- **Falling out of a level and non-number audio vectors fix adapted from setLore's mad2patch (MIT)**: at the end of a fall where a figure hangs in the air, the camera received the -1.7e38 ground height and became NaN (ViewportRTLib 0x21d3), soon breaking the camera and FMOD's sound direction (fmod 0x7d20). `jumpTargetCorrection` (ViewportRTLib 0x25d0) now takes the figure's own height (+0x64) when the look-at height is below -1e30 and the figure is not in the air (+0x68 & 0x200), and FMOD's `System::set3DListenerAttributes` (0x10056110) and `Channel::set3DAttributes` (0x10014b60) return FMOD_OK without calling the original when a position, velocity, forward or up vector contains NaN or infinity (`source/runtime/native_fallfix.h`, `source/patches/ViewportRTLib.fall.edit`, `source/patches/fmod.3dlistener.edit`, `source/patches/fmod.3dchannel.edit`; `MAD2_FALL_FIX` default 3, 0 turns both off, `MAD2_FALL_TRACE=1` logs replacements/blocked calls, test-only `MAD2_FALL_INJECT=1` forces the end-of-fall state on a grounded figure). Headless Linux (installed `.pieces` copy, MartyRace): with injection, `MAD2_FALL_FIX=0` made the camera matrix NaN (13 non-finite entries) and the 0x21d3 calculation saw NaN inputs; `MAD2_FALL_FIX=2` (FMOD guard only) blocked 4 listener calls carrying non-finite vectors; `MAD2_FALL_FIX=3` replaced the injected -1.7e38 look-at with the figure's height (-2890 m), kept the camera matrix finite and blocked none; normal MartyRace and Waterhole runs with the fix on logged 0 replacements and 0 blocked calls with no crash. Windows 32/64 syntax checks pass. Not tried on real Windows, the phone or Xbox.
- **Clock wrap after 4 h 33 min fixed, adapted from setLore's mad2patch (MIT)**: the 32-bit tick clock (1/262144 s a tick) wraps at 16384 s, but the wrap corrections in `handleEvents` (igInsight 0x5ef7 and 0x5f77) and `drawFrame` (0x60c1) used 16383, making the first step after the wrap about one second long backwards (-0.98 s). The constant is now 16384.0 (`source/patches/igInsight.clock{1,2,3}.edit`; test-only `MAD2_CLOCK_INJECT=1` with `source/runtime/native_clockfix.h` and the tick hook in `source/runtime/native_tick60.h`). Headless Linux (installed `.pieces` copy, MartyRace): setting the core's previous time (+0x38) to 16383.95 s before `handleEvents` gave a delta (+0x3c) of -0.0261 s before the fix (current 0.9241 s; 16383 formula matches, 1 s error); after the fix the delta was 0.9643 s with current 0.9145 s, matching the 16384 formula (error 0); a normal Waterhole run continued with no crash. Windows 32/64 syntax checks pass. Not tried on real Windows, the phone or Xbox.
- **Car or golf ball outside the physics box fix adapted from setLore's mad2patch (MIT)**: a rigid body that leaves the level's physics box (about 256 m larger than the level) is taken out of the physics world by the border callback (TfbHavokLibrary 0x25250), which clears the body's world pointer (+8); its own step (0x2c8d0) then asks for that world and 0x6ebb0 reads address 8 and crashes. Before the step, when its time argument is positive, the body exists, its owner (+8) is present and the body has no world (+8), the step now returns 0 as it already does for a missing body (`source/runtime/native_bodyworld.h`, `source/patches/TfbHavokLibrary.bodyworld.edit`; `MAD2_BODY_FIX=0` turns it off, `MAD2_BODY_TRACE=1` logs skipped steps). Headless Linux (installed `.pieces` copy, Golf Maze ball and Convoy Chase car moved to -6000 m with the library's own setPosition 0x7bed0 from a test Lua mod): the move cleared the body's world pointer and `MAD2_BODY_FIX=0` crashed in the next step (signal 11 at address 8); with the guard on the game kept running at 240 fps with the body's step skipped each tick (1200 skips in 10 s, no crash); normal Waterhole and Golf Maze runs logged no skips and no crash. Windows 32/64 syntax checks pass. Not tried on real Windows, the phone or Xbox.
- **Mouse look at uneven frame rates fixed, adapted from setLore's mad2patch (MIT)**: the camera reads the DirectInput mouse movement once per step (`igDisplay` 0xa720, numbers 6 and 7 of the list at `+0x18c`) and only turns when one of them is greater than 5 (`ViewportRTLib` 0x9a5b..0x9e30). With the fixed logic rate (`MAD2_TICK60`), uneven steps gave one step the movement of two pictures and the next little or none, so the camera turned less or jerked; at high picture rates in the ordinary one-step-per-picture mode, slow movements fell under the 5-count dead zone. `source/runtime/native_mousefix.h` now gives each fixed-rate step the counts of its own step interval in whole counts and keeps the rest for the next step, as mad2patch does, and gives high-picture-rate normal mode a virtual 60 Hz allocation while movements larger than the dead zone still pass every picture untouched; at 60 fps and below the numbers pass through unchanged (`source/runtime/native_tick60.h` calls the allocation around the engine tick, `source/runtime/linux_runtime.c` wraps `getEvents`; `MAD2_MOUSE_FIX=0` turns it off, `MAD2_MOUSE_TRACE=1` logs allocations). Headless Linux Waterhole with scripted mouse movement (keys skipping the intro): 400 counts/s at 60 fps gave the same camera matrix with the fix off and on (150.5 degrees over 2 s); at 75 fps the fix changed 55.2 to 148.4 degrees in normal mode and 95.8 to 149.4 degrees with `MAD2_TICK60=1`; at 240 fps normal mode 600 counts/s stayed still with the fix off and turned 225.3 degrees with it on (ordinary 60 fps run 225.9 degrees), while 240 counts/s stayed under the dead zone at 240 fps as it does at 60. Windows 32/64 syntax checks pass. Not tried with a real mouse on real Windows, the phone or Xbox.
- **Sound-thread crash and freeze fix adapted from setLore's mad2patch (MIT)**: the main thread and SoundRTLib's own thread now share a gate around FMOD's channel lists (System update, event update, playSound, Channel::stop and Sound::release); a stop from the sound thread is handed to the main thread for its next tick, or done by itself while the main thread is loading, and every wait has a timeout so nothing can deadlock (`source/patches/fmod.{update,events,play,silence,double-stop}.edit`, `source/runtime/linux_runtime.c`, `source/runtime/native_tick60.h`). Tested headless in Proton: a real Waterhole -> IslandFever level switch handed its stop over (done=1) and forced-alone/stall runs exercised the gate timeouts without a crash or hang; `MAD2_FMOD_GATE=0` turns it off for comparison, `MAD2_FMOD_GATE_LOG=1` logs the counters. The race itself was not reproduced in the recomp.
- **Loading screen pacing adapted from setLore's mad2patch (MIT)**: while the old level is cleared away the frame cap is lifted, and while the next level loads the engine runs at up to 60 pictures a second when the cap is 60 or lower, else 240; normal gameplay pacing returns when the level is there (`source/runtime/native_pace.h`; `MAD2_LOAD_PACE=0` turns it off, `MAD2_LOAD_TRACE=1` logs the phases)
- **Level loading from an original game folder adapted from setLore's mad2patch (MIT)**: big blocking reads of a plain packed `.bld` are read and unpacked into the caller's buffer on up to eight threads, eight blocks at a time (`source/runtime/native_loadfast.h`, `source/patches/igCore.loadfast.edit`), with any doubtful read left to the engine's own `igArchive::addWork`; installed copies keep their `.bld.pieces` pool reader. On Waterhole -> IslandFever -> Waterhole the load phase fell from 1.24 to 0.71 s (initial) and 1.36 to 0.78 s (transition) in Proton; every fast read's bytes were checked against the original archives (26 of 26 CRC32 equal)
- **Windows slow-PC profile**: new launcher row **Slow-PC profile** (`MAD2_WINPROF=1`, Windows only) samples the game/render thread for up to six 10 s windows, 1-2 ms apart, and writes to `last-run.log` the share per module, the 40 most frequent functions/addresses (with symbols for our program), the thread's CPU time against wall time, and exceptions per second; import counts stay separate under `MAD2_IMPORT_HIST=1` because it turns off hot import handlers. Tested through the launcher in Proton (readable report, ~806 samples/s, CPU 85 % of wall; no profile lines when Off); not validated on a real Windows PC and no native Xbox/UWP build

## 1.0 beta 2 rc19

- **Direct3D 11** is faster: its bookkeeping between the game and Direct3D 11 was measured and cut (about 10 % more pictures in our held-picture test of the Watering Hole). A second pass caches texture/sampler/stream fields, avoids the virtual texture type lookup, and fixes vertex streams after a state block Apply (the Direct3D 9 backend is still ahead in held and some playing tests; what is left is in `docs/RENDERER-NOTES.md`)
- **DXVK-Sarek v1.15.0** for graphics cards that have only Vulkan 1.1: Direct3D 9 only, as an additional backend beside DXVK. Linux: launcher row **Renderer**, *DX9 + DXVK-Sarek* (never the default; the others say *DX9 + DXVK*, *DX11 + DXVK* and *Software (slow)*), or `MAD2_DXVK_SAREK=1`; Android: chosen by itself on such phones (or `MAD2_DXVK_SAREK=1|0`). Textures in BC1-BC3 on phones that cannot read them are decoded into RGBA8 when uploaded (the picture is right; this takes more graphics memory). Built from the tag with `tools/android/dxvk-sarek-1.15.0-native.patch`; tested on Linux (title, 12 levels, speed) and on the Redmi Note 8 (title and Waterhole render through Sarek with BC decoding; 12-13 fps at 1560x720, 21-22 fps at 1040x480); the Android manifest now asks for Vulkan 1.1
- **Textures converted to ETC2 for the phone**: when **Send** copies the installed game to a phone that cannot read the PC's textures or has no Vulkan 1.3, the launcher converts the game's BC1/BC3 textures to ETC2 on the PC (DXT1 to ETC2 RGB8A1 with 1-bit alpha, DXT5/DXT3 to ETC2 RGBA8/EAC; same block sizes, in-place in every level `.bld`, localized `.pak` pictures such as the title and demo logos, and streamed `.texs`, compact pools kept, cached in the launcher's `etc2-phone` folder). DXVK-Sarek accepts the converted data behind the D3D9 DXT formats with `DXVK_SAREK_ETC2=1` (DXT1/DXT5 map to ETC2 formats and `textureCompressionETC2` is enabled); button icons are ETC2 too (`M2E2`). Verified on the Android x86-64 emulator with SwiftShader (title, Waterhole and modern touch icons render; logs show `DXVK-Sarek (ETC2 textures)` and `DXT1/DXT5 textures are ETC2`) and on the Redmi Note 8 (loading/legal pictures, title logo scene and crisp text render, modern icon atlas replaced); the BC decode fallback remains for unconverted data.
- **Linux launcher Renderer names**: the row now reads *DX9 + DXVK* (default), *DX11 + DXVK*, *DX9 + DXVK-Sarek* and *Software (slow)*, making the game API and the layer under it clear
- **Android / touch**: camera movement is no longer a right stick: the free screen is one big trackpad that moves the game's mouse/camera like a Steam Controller touchpad (the left stick still walks and can be held at the same time; the menu takes the fingers while open)
- **Phone Settings**: **Game quality** Low/Medium/High (`MAD2_QUALITY`; saves and starts the level again for its shaders, on the title the next level uses it) and **Lines of the picture** now updates live (engine picture resize and device reset, like a window resize on a PC)
- **Phone deploys**: **Send** in the launcher now copies the recomp's Lua mods (`mods/` scripts, libraries and assets; `mods/data` stays the device's own enabled list and settings)
- New cheat **Unlimited Mangoes**: while it is on, Alex's mangoes are not used up when he throws one, and he can still throw with 0. Works with Fast Mangoes, Super Mangoes, Penguin Projectiles and Mort Projectiles. Collecting mangoes and the Dodgeball game are unchanged. Code: Lion, Lion, Zebra, Zebra, Monkey, Monkey, Lady, Lady; also in Duty Free and the pause menu

## 1.0 beta 2 rc18

- **DLSS** for the 64-bit Windows program with the renderer Direct3D 11: in the launcher's row **Anti-aliasing**, with **Render scale** for the quality. NVIDIA's file is not in the package; the launcher shows whose it is, its size and its licence, and downloads it from NVIDIA's own repository when you press Enter. Without it, without an NVIDIA RTX card or driver, or if it does not start, the game uses TAA and the log says why.
- DLSS was not tried on an NVIDIA card yet. In our Proton test on a Radeon RX 6600, OptiScaler (test only, not part of the package) stood in for it: our calls were accepted and the picture came out. Please report whether DLSS itself draws right on an NVIDIA card, and send `%AppData%\mad2recomp-launcher\last-run.log` if something goes wrong.

## 1.0 beta 2 rc17

- **FSR and XeSS** for the 64-bit Windows program with the renderer Direct3D 11: in the launcher's row **Anti-aliasing**, with **Render scale** for the quality. AMD's and Intel's files are not in the
  package; the launcher downloads them from their makers when you press Enter on the row. Without them, or if they do not run, the game uses TAA. Tried in Proton only so far, on a
  Radeon RX 6600, where AMD's library takes FSR 3.1.5. DLSS is not in yet

## 1.0 beta 2 rc16

- **Direct3D 11**: a new backend of our own (`source/d3d9on11/`) that draws the whole game with Direct3D 11, in the launcher's row **Renderer**. Windows: on Windows' own Direct3D 11 or on DXVK's, each with the
  32-bit or the 64-bit program. Linux: *GPU, Direct3D 11*, on DXVK's. All settings, mods and the menu work with it, and the picture is the same as before. Direct3D 9 and DXVK stay, and stay the normal choice:
  in our test without a frame limit Direct3D 11 was about 15 % slower (287 against 340 pictures a second)
- Not tried on a real Windows PC yet, only in Proton. If it does not start there, the game takes Direct3D 9 by itself

## 1.0 beta 2 rc15

- **Android: the launcher makes the app**, on Linux and on Windows, without any other program: page **Android phone**. It is made on your PC from your own game; the launcher then copies app and game to the phone over the cable (for that it needs
  Google's adb, the page says where to get it). A phone with Android 10 or newer, 64-bit ARM and Vulkan 1.3
- **Android: touch controls**, with only the buttons the game uses: a stick that appears under the left thumb, the camera under the right one, A B X Y, LB, D-pad and Start; SEL opens the achievements, MENU the recomp menu. They go away while a controller is used
- **Android: a page Settings in the recomp menu** (MENU): size of the picture, upscaling, anti-aliasing, shaders, shadows, distances, pictures a second, and how large and how solid the touch controls are
- The recomp menu and the achievements work with fingers: tap, drag, and the phone's Back closes them

## 1.0 beta 2 rc14

- **TAA is much sharper while you move.** It only knew that the camera turned, not that it walked, so the ground and the grass smeared. Now it knows both
- TAA follows what moves by itself: characters with their fur, and objects. They no longer blur or leave a trail
- **Windows: DXVK can draw instead of Windows' own Direct3D 9** (launcher, row Renderer). Worth a try if the game runs slowly. Without a graphics driver that can do it, the game takes Direct3D 9 by itself
- **Windows: a 64-bit program**, for trying out (same row). It is needed for newer graphics techniques later; about as fast as the 32-bit one, which stays the normal choice until this one has been tried more

## 1.0 beta 2 rc13

- **New mod More Players: two to four on one screen**, in every level where Alex, Marty, Melman, Gloria or Private walks. The others are the same kind of animal with another body: Alex plays with other lions
  (Zuba and Makunga among them), Gloria with other hippos, Melman with other giraffes. Marty's friends are zebras, so they look like Marty. Each has a controller and all the moves of the character; health is shared
  and the camera follows the first player. Recomp menu (`), page Mods: switch on More Players; F8 calls the others together. Off by default. See docs/MODS.md

## 1.0 beta 2 rc12

- **Achievements have their own window**, no longer a page of the recomp menu: Tab on the keyboard, Select (Back / View) on a controller. It can be used with either: scroll, choose all / unlocked / still to get, switch the notices
- **20 new achievements**: Welcome to Africa and Mort's Adventure in under 2 minutes, the story in Mirror Mode, every goal, every monkey and coin in all four saved games, 100 patients, 500 mangoes and 300 at once, a perfect Samba de
  Amigos, monkeys in Volcano Rave on hard, a decorated Monkey Gallery, every cheat, everything in Duty Free, Give Coins, the PS2 warp, a coin and a monkey in spite of the repulsers, playing with a cheat, and two for the first game's
  minigames (Lemur Rave and shuffleboard). What counts exactly: docs/ACHIEVEMENTS.md
- "Good With Monkeys" needs all 101 monkeys now, Pietro included. Who has it keeps it

## 1.0 beta 2 rc11

- The first game's story levels: Alex, Marty, Gloria and Melman are Madagascar 2's in the scenes as well, moving as the first game's do. The levels are converted once more on the first start
- First game's story: the end of a level leads to the next one (King of New York to Final Battle); losing the last life starts the same level again instead of ending on the title screen.
- First game's story: the penguins' fishing game can be won. Fish that swam into each other stopped for good, until nothing took the bait any more.
- First game's story: a rare crash when a level was started again.
- First game's story: Alex's roar knocks the policemen in the street over, down the manholes and into the dinosaur, so that game can be won. The same mistake (who stands in front of whom, and how far away) made some Foosa, the tank game's enemies and the cars in the street react to the wrong things
- First game's story: whoever falls out of the world is put back to where they last stood, instead of falling for ever.
- First game's story, Mysterious Jungle: the starry sky of the last scene no longer hangs as a blue triangle in the evening sky of the waterfall, and the last scene has all of it.
- First game's story: in Marty to the Rescue the walls beside a scene's clouds are sky blue, not white, and the dark cave of Coming of Age is brighter. Both had been meant for these levels and never reached them.

## 1.0 beta 2 rc10

- **New mod Randomizer.** Any level can be anywhere, mini-games in the story and story levels in the arcade included. It is drawn when a new game begins and belongs to that save; every drawing can be finished. Coins and
  monkeys trade places inside their level, and if you like the crocodiles and lions of the Watering Hole too. Recomp menu (`), page Randomizer: switch it on and start a new game. The map shows where you have been, and the page
  can show the whole route. See docs/MODS.md
- **The picture follows the window.** Drag the window to any size while you play: the picture and the displays follow at once, without loading anything. (In the two fullscreen modes the picture has the size you chose.)
- **Video options in play.** Pause > Options now has the entry "Video". Another resolution counts at once, in a window and in both fullscreen modes, and the list has all usual sizes that fit on your monitor instead of a few.
  Another quality needs the level loaded anew: the game says so first, and with "Yes" the level starts again. On the title it is as it was. The next start from the launcher has the launcher's resolution again
- For mods: `vars` (the scripts' variables), `objects.shuffle` and `objects.remove`, the events `level_request`, `level_start`, `save_new` and `save_write`, `modloader.change_level`, `modloader.save_slot`, and smooth letters with `hud.write`

## 1.0 beta 2 rc9

- **Achievements**, 82 of them: the 49 of the console game under their own names, and 33 more from the RetroAchievements set for the PS2 game (without the ones both have). A notice at the top of the picture, and a list with
  your progress in the recomp menu (`), page Achievements, which also switches the notices off. What a saved game has already reached (monkeys, coins, finished levels, arcade games on hard …) counts as soon as it is
  loaded and played. The game's own scripts still award most of them; the ones they kept for the Xbox are opened. Mods can add their own (`achievements` in docs/MODS.md). See docs/ACHIEVEMENTS.md
- **The menu and the notices have real lettering**, made for the size of the picture, and the menu grows with it (it stayed tiny and blurred on big screens). `MAD2_MENU_SCALE` sets another size
- **New cheat Free Camera**: the debug camera without Debug Mode. Hold LT + RT and press A. Code: Penguin, Giraffe, four times; or in the shop
- **New cheat Alex's Claws**, the first game's attack: B swipes, up to three times in a row, in the air it is a dive. It hurts what the roar hurts. Code: Lion, Leaf, four times; or in the shop
- **Chaos Mode: Cheat Shuffle.** For a while some cheats are on and some of yours are off. They are only lent: nothing is unlocked or saved. For mods: `cheatvars.lend`
- **The game closes when it is told to**: by the window's close button, the desktop, Ctrl+C or the launcher's Stop. It ignored them or was cut off. A save that is being written is finished first
- **Debug camera: Drop Player and Reset were missing in every level except the first one after starting the game** (after Restart, from the title menu, from the map). The camera did not know that there was a player
- **Cutscenes at the full frame rate.** Figures and camera of scenes moved 30 times a second, whatever the frame rate, and unevenly at that. Their stored poses are now blended, and they follow a clock that runs on evenly instead of
  jumping with each block of sound. `MAD2_SCENE_BLEND=0` and `MAD2_SOUND_CLOCK=0` give back the original's way
- First game's story: every touch between two figures counts, not only the player's (tank shells, claws, traps)
- **First game's story: you play Madagascar 2's animals**, with their own way of standing, running and jumping, and the first game's moves (kick, slide, roll, roar, head smash, spin) carried over to them
- First game's story: Melman's spin up a slope no longer ends below the ground
- First game's story: "reset" in the scripts really starts things over (peppers and minigames that come back, figures left over from scenes)
- First game's story: after a switch at a totem (Jungle Banquet) the new character can jump, steers the right way round, and the totem works again and again
- First game's story: cameras fade and close like an iris, scripts wait for it, and the warps in Jungle Banquet no longer send the player straight back: they arrive facing away from the warp, and the body really goes along
- **First game's story: rigid things move.** Doors, manholes, the elevator, carts, totems, clams, durians, signs, tanks, the arcade's ships and every other figure without a skin stood still, whatever their animation: their joints were counted
  wrongly. An animation a script asked for now stays on until the next one, as in the original
- **Save the Lemurs: the bridges.** Marty's kick brings them down, they carry him, and as long as they stand they are in his way
- **First game's story: gates, doors, stalagmites, platforms, webs and parked cars are solid.** One could walk through all of them, and fall through the mushrooms and shelves one has to stand on. Gates let you through once they are open.
- **Marty to the Rescue: crawling and sliding under things.** Marty's body stayed as high as when he stands, so low vines and branches stopped him.
- **First game's story: no more waiting for a memory card.** The scripts ask for a save when a life is lost or a new part begins, and waited for its end forever: after the switch to Melman in the **street chase** he had lost his moves, and being run over left the picture on the car for good; other levels could hang the same way
- **Marty's Escape: the elephant talks again** and throws the power card. Scripts that ask how far away something touched a figure got the wrong answer, more than a hundred places in all levels
- **Marty's Escape: the guards' torches light up the ground** in front of them, up to the walls; whoever steps into the light is caught. The guards of the other levels have theirs too
- First game's story: after a lost life the level's opening scene no longer plays again, and gold coins no longer vanish as soon as one of them has been collected and one walks away
- **First game's story: things are held.** Cards, torches, hats and tools hang on the hand or head they belong to, with every movement; in the final battle the bats carry the penguins and those the power cards. They lay at the wrong place or on the ground
- **First game's story: fishing works** (King of New York): the float falls into the water, fish bite and are counted. Three causes: scripts that wanted to go back to "where they were before" went nowhere (the cause of many menus and talks that got stuck), water and slippery ground did not tell anybody, and invisible helpers were in the way
- **First game's story: Gloria's "Crazy Traffic" crossings** (street chase): the black screen without an end is gone, and there is traffic
- **First game's story: cars, gulls, pigeons, crocodiles, tortoises and people in the street keep moving** where they stood still before
- **First game's story: the plane arcade machine** (street chase): your plane is there, banks and climbs, and flies at the right height
- **First game's story: Alex's claws hit the foosas** in the final battle
- **Jungle Banquet: the mud slides** run all the way down into the mud, with the camera behind the player; before, the warp to them sent the player off in the wrong direction and out of the level
- **First game's story: Gloria's peppers work**, and with them everything else that asks who was touched (health, vehicles, crates …)
- **First game's story: the mango scene** (Mysterious Jungle) runs to its end
- **Chaos Mode**: four more effects (Inside-Out World, Cut in Half, Down the Drain, Eight Ways), and the control effects now also reach those who play with keyboard and mouse
- New mod **Controller Remap**: every button, trigger and stick direction can count as any other one
- Launcher, new row **Detail distance** (Original, 2x, 3x, 4x): how far away the animals keep their fine model. The game swaps it for a simple one at 32 m for the friends, 40 m
  for elephants, 16 m for lemurs, 12 m for toads (scenery has only one version)
- **Shuffleboard: Big Louie, Crocky, Wilbur and King Foosa** play too, as in the first game, with its own models and moves. All eight say something after a hanger (on Tiki the five) and when they win. The level is
  converted once more on the first start
- **Shuffleboard against the computer**: easy, medium or hard, in its menu. It plays blue, goes for the far fields and knocks your pucks off
- First game's story: in a scene only those who take part are in the picture; the player stood about in it as a second Marty or Alex

- Launcher: a controller that does not answer (a Steam Controller Puck that lost its connection) no longer keeps the window from opening; it is tested apart and tried again later. Esc and View no longer close the launcher while a
  game is being made ready, and it says in its output why it closed

## 1.0 beta 2 rc8

- **Windows: the 3D world was black or stood still while menus and sound went on**, with Shaders switched on. Microsoft's Direct3D is stricter than the one Linux uses and refused our shader programs. They now keep to its
  rules, and one that is refused all the same costs only its own effect. Tried with a stand-in for Microsoft's Direct3D, not yet confirmed on a real Windows PC
- Windows: on laptops with two graphics chips the game asks for the strong one. If it runs slowly, last-run.log now says on what the time goes, and names processor, graphics card and driver
- **Debug camera, Drop Player**: the player lands on firm ground. The game puts him 15 feet in front of the camera, and where nothing is below that he fell out of the world for good; now it is the nearest ground, or the place he came
  from if there is none. The Character Switcher's "back at the camera" does the same
- **Fruit Magnet**: a pepper that has grown back comes to Gloria again, two seconds later. Before she had to be more than 60 feet away once
- **Shuffleboard** (Madagascar 2005): every puck counts for its side, so a round can give points to both. In the original only the side whose puck lies deepest gets any; that is now a choice in its menu ("Leader scores"). The
  dolphins, numbers and letters on the lanes no longer vanish depending on where one is, and the mods' display lies over the game's, not under it. The level is converted once more on the first start
- Launcher: 16:10 resolutions (1280x800 for the Steam Deck, 1440x900, 1680x1050, 1920x1200, 2560x1600)
- The game checks a few times after the start whether the finished 3D picture reaches the screen; if it does not, it goes on without the picture effects. The log now names the graphics card and driver
- New cheats **Coin, Monkey, Durian, Cub and Fruit Repulser**, the reverse of the magnets: the things run away from you, slower than you run and not for ever. Codes: the magnet's code backwards. Also in Duty Free and in pause > Extras;
  of a magnet and its repulser the one switched on last works
- Chaos Mode shuffles textures, texts and sounds for a while without the shuffle mods being switched on
- Chaos Mode: jumpscares have a sound, the .wav with the same name as the picture in mods/data/jumpscares. For mods: `sound.load`, `sound.play`
- Chaos Mode, "Things Changed Places": now the whole level, coins with coins, crocodiles with crocodiles, monkeys, fruit, items and so on. Before it was only what the physics moved near the player

## 1.0 beta 2 rc7

- **Windows: "Game failed to start (code 2)"**, always on some PCs and now and then on others: Windows, or the program itself, already used memory that the game needs at fixed places. They are now claimed before anything
  else happens. If the game still does not start, the launcher shows why
- New mod **Chaos Mode**: every few seconds something happens to the picture (35 filters, from Spinning to Drawn on Paper), the controls (swapped, inverted or phantom buttons, stick drift, input lag...) or the world (slow
  motion, fast forward, teleports...), for a while. Several at once if you like, each with its own chance, names in a corner. It also has the shuffle mods deal anew when they are on, and shows jumpscares if you put
  pictures of your own (.bmp) into mods/data/jumpscares. It takes the place of Input Chaos and Game Effects
- For mods: picture filters (`fx`), button maps, inverted buttons and input lag, the speed of time, "is a level being played" (docs/MODS.md)
- Story levels of the first game: Penguin Mutiny can be played: the penguins walk, jump and fight, the camera comes back after a talk, and the grey walls are gone. The tank in King of New York's tank game no longer drives
  through the walls and the fort, and neither do the shells

## 1.0 beta 2 rc6

- Much faster: about 60 % more pictures a second than rc5 in The Watering Hole, and there now ahead of the PC version, also with 60 logic steps a second on both sides. Measured on Linux
- New cheat Cub Magnet: in Rites of Passage the cubs that have to be caught come to Alex. Code: Lion, Pawprint, Lion, Pawprint, Flower, Lion, Flower, Lion; also in Duty Free and the pause menu
- New cheat Fruit Magnet: peppers fly to Gloria and carrots to Marty. Code: Leaf, Zebra, Leaf, Zebra, Flower, Lion, Flower, Lion; also in Duty Free and the pause menu
- No speed boost out of a landing any more: the original now and then turns the whole fall into speed forward (more often the higher the frame rate). Graphics page: "No speed boost out of a landing"
- Shuffleboard (Madagascar 2005) counts like the original: a puck on a line has the lower number, on the foul line it is a foul, sticking out over the end is 4; it counts only as long as no puck of the other
  side lies deeper. Every puck that counts shows its number, and at the end of a round they are counted one after the other. Aiming goes to 35 degrees to either side, as there
- New mod Speedometer: your speed and top speed, in any corner, in m/s, km/h, ft/s or mph. After a mod by setlore
- **The first game's story, to try out**: every level of Madagascar (2005) now also exists with its own scripts, scenes, people and tasks (launcher, First game level: the names with "(story)"). In them the
  characters move and fight as in the first game. This is new and unfinished: expect tasks that hang and things that look wrong, and please report them. Each level is played on its own; at its end the game
  goes to the title. Penguin Mutiny cannot be played yet: the penguins do not walk, and grey walls stand in the picture
- IGT Timer, Input Display and Player Coords HUD keep their settings after a restart
- **Game logic** (launcher, Graphics page) can run at any fixed rate, to compare and to test: 30 to 240 steps a second in the launcher, any number from 10 to 1000 on the Graphics page. Off by default: one step for
  every picture. The logos at the start came late with it, after a black screen; fixed
- Text and Sound Shuffle: the song that was playing when Music was switched on could never be ended by the game again; it changes at once now. Every song can become any song of the game (Convoy
  Chase and Marty's race only have one of their own and never changed). Sound effects crashed Convoy Chase; fixed
- Windows: the game did not start on a real Windows PC ("not a valid Win32 application"). It had only been tried in Wine, which is less strict
- Launcher: the version no longer runs into the title, long messages are not cut off

## 1.0 beta 2 rc5

- New cheat Skip Monkey Scenes: a monkey is collected without the scene, you keep running. Code: Monkey eight times; also in Duty Free and the pause menu
- New cheat Mort Projectiles: Alex throws Mort instead of a mango, like Penguin Projectile. Code: Giraffe, Monkey, Giraffe, Monkey, Giraffe, Monkey, Giraffe, Monkey; also in Duty Free and the pause menu
- New mod Texture Shuffle: the pictures on the scenery, the models or both change places. Off by default
- Wooing Gloria really starts at the checkpoint that was chosen: the fix announced for rc4 was missing in it
- Marty against Alex at the end of In Madagascar: shots with a nearly full bar bent towards the goal, now every shot flies straight
- Debug camera opened during a level's intro (In Madagascar): Drop Player did nothing, because the level put its player in afterwards; fixed

## 1.0 beta 2 rc4

- New cheat Durian Magnet: in Juicy Juicy the durians fly to Gloria. Code: Hippo, Leaf, Hippo, Leaf, Flower, Lion, Flower, Lion; also in Duty Free and the pause menu
- New cheat Marty's Kick: B kicks like in the first game and hurts enemies like Alex's roar. Works with Marty's ordinary movement too, the first game is not needed. Code: Zebra, Monkey, Zebra, Monkey, Zebra, Monkey, Zebra, Monkey; also in Duty Free and the pause menu
- Convoy Chase, free roam: no rocks on the roads any more; Y starts the monkey hunt. After the level is won it starts in the free roam, and Restart keeps what you were playing. The jeep in Waterhole offers Free Roam beside Drive
- Map: a level that was entered outside the minigame menu is open on the map from then on, with the levels on the way to it
- Wooing Gloria starts at the checkpoint that was chosen (it always began where the story was, in the original too)
- Debug camera (Debug Mode, hold LT + RT and press A): the same speed at every frame rate. B ends it, A drops the player there, Y goes back
- New mod Character Switcher: play as any character or object of a level (F6, F7; F5 brings the player back at the camera)
- Graphics page and launcher: "Game logic 60 a second", another way to deal with high frame rates, to compare. After a mod by setlore. Off by default

## 1.0 beta 2 rc3

- New cheat Give Coins: costs 100 coins, gives 1 back
- The monkey counter on the screen counts the 101st monkey too; it stopped at 100
- Text and Sound Shuffle: with Texts on, the game could not change levels any more (rc2)

## 1.0 beta 2 rc2

- Shuffleboard (Madagascar 2005): the pucks were still invisible with saves in which the crocodile boss is beaten; fixed
- A new game over an old save no longer keeps the old one's cheats, moves, hats and golf holes
- New cheat Monkey Magnet: like Coin Magnet, for the monkeys. Code: Monkey, Pink, Monkey, Pink, Lion, Flower, Lion, Flower; also in Duty Free
- New mod Text and Sound Shuffle: texts, voices, effects and music change places, across all languages if wanted
- Light effects and the Water Caves in the Wii's colours: two ways they could stay off until the next start are gone (reported by a player; not yet known if it was one of these)

## 1.0 beta 2 rc1

Fixes from the first players:

- The same speed at every frame rate: moving Melman's bed in the clinic, Mort's aim in Up to the Plane, Mort's copter in Fix the Plane
- Diving: turning the stick for flips works at high frame rates
- Coin Magnet pulls coins in again
- Penguin Caper starts in Waterhole again; the game no longer goes straight to collecting monkeys
- Free Roam leaves the story's save points alone
- Forced Story Mode is no longer for sale; its code still unlocks it
- Debug menu: Credits can be chosen (it did nothing in the original)
- Shuffleboard (Madagascar 2005): the pucks no longer turn invisible
- Golf (Madagascar 2005): Ball Slow and Ball Stop no longer leave the ball stuck in a teleporter's exit

## 1.0 beta

First release: Linux, and Windows as a beta.

- The whole game as a native 32-bit program, made on the player's computer from their own copy
- Any resolution, wide screens, frame rates over 60 with the right speed, anti-aliasing, render scale, better shadows, optional light effects
- Controllers, keyboard and mouse at the same time, with button pictures that fit
- The movies: logos, intro, cutscenes, credits and the ones in the shop, in the right shape on every screen
- The demo levels, restored costumes, new cheats, a new Volcano Rave song, Lua mods, save editor
- All ten languages in one copy
- With Madagascar (2005): its moves, its golf, shuffleboard and Lemur Rave, and its levels as a test
- Launcher with installer and updates; on Linux as an AppImage with its own compiler
