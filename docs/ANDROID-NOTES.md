# Android (started 2026-12-25)

State: the game runs in Google's Android emulator (Android 16 image), as x86-64 and as the ARM64 build phones use: title screen 60 fps, Waterhole.
**Runs on a real phone since 2026-12-25**: Pixel 10 Pro XL (Android 17, PowerVR DXT-48-1536, Vulkan 1.4). 60 fps (the cap) in Island Fever and first-game golf at 720 lines;
without the cap 70 at 1080 lines and 51 at the full 1344 (Island Fever), 120 (the screen's limit) in Waterhole's first scene at 720. Pictures right, Home and back in a level works, 1.05 GB of memory.
That was with a scripted pad, not longer than two minutes.
**Runs on the Redmi Note 8 since 2026-12-29** (Android 10, Adreno 610, Vulkan 1.1.87): DXVK-Sarek v1.15.0 with BC1-BC3 decoded in RGBA8; title and Waterhole render correctly, 12-13 fps at 1560x720 and 21-22 fps at 1040x480 (Present-bound); the touch trackpad later produced mouse deltas on a scripted swipe (see Tested and not tested).

## Making and installing it
1. In the launcher: install the game, then the page **Android phone**, **Make the app** (or `mad2launcher --build --android`). It makes `bin/mad2.apk` from the player's own game, like the PC program (own objects in
   `build/obj-android-*`). Nothing else has to be installed: the packages' `toolchain/` holds the compiler and the parts of Android's system library it needs (`tools/ship/android_sysroot.sh`), and the launcher puts
   the app together and signs it itself (`launcher/apk.go`). From the source tree without that folder the Android SDK with NDK is used (`ANDROID_HOME`, or `~/Android/Sdk`).
   The app contains translated code of the game: it is made at home and not given away. `--abi x86_64` makes one for the emulator (needs the SDK; the emulator also runs the ARM one).
2. The signing key is `android-key.pem` in the launcher's settings folder. Android only updates an app that has the same key: keep the file. With another key the app has to be uninstalled first, **and that deletes the saves**.
3. Phone: Android 10 or newer, 64-bit ARM, Vulkan 1.1, USB debugging on. **Send app and game** (or `mad2launcher --phone`) installs the app and copies the installed game (the Game folder must be an install made by the
   launcher), the launcher's game settings, the first game's minigames and the recomp's Lua mods (`mods/` scripts, libraries and assets; not `mods/data`, so each device keeps its own enabled list and mod settings).
   Again = only what changed. It needs Google's `adb` (platform-tools), which is not ours to hand out; the page says where it is found and takes its folder.
   Saved games on the phone are never touched by that, but **uninstalling the app deletes the copied game and the saves** (Android removes the app's folder).

## Playing without a controller
Touch controls (`source/runtime/native_touch.h`): the left part of the screen is a stick that appears where the thumb lands for walking; the rest of the screen is one big trackpad, like a Steam Controller's. Dragging a finger there
moves the game's mouse by the same distance (the camera handler; a left stick may be held at the same time), not a second stick. **Classic camera stick** (off by default, MENU → Settings → Touch controls
or `MAD2_TOUCH_CAMERA_STICK=1`) brings back the old right-side stick that turns the camera as player 1's right-stick axes; it changes live when switched. In **Volcano Rave** the right stick is forced on
for the level (the dance prompts need its axes) without changing the saved option; it returns to the trackpad in other levels. A B X Y, LB, D-pad, Start are always there. LT, RT and RB are left out because
the game has no use for them (only the cheat Free Camera and the debug camera, LT + RT + A, need a controller). **SEL** opens the achievements, **MENU** the recomp menu; tap and drag work in both, "Back to the game", "Close" or the phone's
Back leave them; while the menu is open fingers work the menu and not the camera trackpad. The controls hide while a controller is used and come back with a touch.
**MENU, page Settings** (`native_settings.h`) has what the launcher offers on a PC. It writes `my-settings.txt` at once. **Game quality** (Low/Medium/High, `MAD2_QUALITY`) takes effect when the running level starts again (the level is saved and
reloaded like in the game's own video options; on the title the next level uses it). **Lines of the picture** (resolution, `MAD2_ANDROID_LINES`) updates live: the engine makes its picture at the new height and resets the device, the same way a
window resize does on a PC. The other picture options (upscaling, anti-aliasing, shaders, shadows, distances) count from the next start; the touch controls change immediately.
On a PC: `MAD2_TOUCH=1` shows the controls, `MAD2_TOUCH_SIZE` (percent), `MAD2_TOUCH_ALPHA` (percent), `MAD2_TOUCH_CAMERA_STICK=1` uses the old right stick instead of the camera trackpad, `MAD2_TOUCH_SCRIPT` plays fingers for tests, `MAD2_SETTINGS_FILE=file` shows the page.

On the phone everything is in `Android/data/recomp.mad2/files`: `game/`, `override/`, `extra/`, `saves/`, `mods/`, `mad2.log`, `settings.txt` (written by the launcher,
NAME=value, the runtime's usual names) and `my-settings.txt` (yours, wins). Useful there: `MAD2_ANDROID_LINES=1080` (height of the picture, 720 unless set; the width follows
the screen's shape; changed live in the Settings menu), `MAD2_QUALITY=0|1|2` (Low/Medium/High), `MAD2_RENDER_SCALE`, `MAD2_AA`, `MAD2_ONE_CORE=1` (test, see below), `DXVK_LOG_PATH`, `DXVK_NO_ROBUSTNESS2=1`.

## How it works
- **64-bit runtime.** Android on new phones runs only 64-bit programs. `linux_runtime64.c` is the same runtime with `MAD2_HOST64` (`native_host64.h`): the game's 4 GB of
  addresses are one block at `xrc_mem`; `G2H(a)` makes a host pointer of a game address, `H2G(p)` the reverse (for local variables handed to the game's or
  Direct3D's functions: a token `0xE0000000|slot<<20|offset` from a ring of 256 per thread, which only `G2H` understands). On 32-bit both do nothing.
  New runtime code that gives a pointer to translated code or reads one from it has to use them.
- **Direct3D.** DXVK is a 64-bit library there, the game's objects are 32-bit addresses: `native_d3d9_64.h` gives the game small stand-ins (0xC0000000-0xE0000000) whose
  "function table" numbers lead to `d9_sig` (which argument is an interface, a structure, an output). Locked textures and buffers are copies in game memory, written back at Unlock.
- **Function pointers** in the call caches are 32-bit distances from `xrc_dispatch` (`XRC_FN_PACK` / `XRC_FN_OF` in `xrc.h`; redo when XRC is updated).
- **Start.** `native_android.h`: SDL's own activity calls `SDL_main`; settings, folders, log, size of the picture. It also has the `backtrace` Android 10-12 lacks.
- **DXVK 2.5.3 with a patch** (`tools/android/dxvk-2.5.3-android.patch`): phone drivers often lack `VK_EXT_robustness2`; without it empty picture and buffer slots get small dummies.
  `DXVK_NO_ROBUSTNESS2=1` behaves like that anywhere. Tested so on the PC: title, Waterhole, golf, convoy.
- **DXVK-Sarek v1.15.0 for Vulkan 1.1 phones** (`android/lib/{arm64-v8a,x86_64}/libdxvk_d3d9_sarek.so`): Direct3D 9 only, built from its tag with
  `tools/android/dxvk-sarek-1.15.0-native.patch` (native headers, SDL3 WSI, Android `VK_SUBOPTIMAL_KHR` handling, two compute shaders that decode BC1-BC3 when the GPU
  cannot read those formats). `native_android.h` asks the Vulkan loader for the highest device API version and uses DXVK-Sarek when it is below 1.3, DXVK 2.5.3 otherwise;
  `MAD2_DXVK_SAREK=1|0` forces one and `MAD2_DXVK_LIB` names a library directly; the log says `mad2-android: Vulkan x.y -> ...`. DXVK-Sarek needs no
  `VK_EXT_robustness2` (its dummy resources cover it). `DXVK_SAREK_FORCE_BC_FALLBACK=1` tests the BC decode on a PC GPU, and `DXVK_SAREK_STRICT=1` is DXVK-Sarek's
  strict extension test. Built by `DXVK_SAREK_SRC=<DXVK-Sarek checkout> tools/android/build_libs.sh ...`.
- **Phones without BC textures** (Redmi Note 8, Adreno 610: Vulkan 1.1, ETC2/ASTC, BC1-BC3 absent): when the adapter cannot use BC1-BC3, DXVK-Sarek keeps the
  D3D9 lock layout and decodes the blocks on upload into RGBA8 images with its own compute shaders (`d3d9_convert_bc1/2/3.comp`); that fallback stays for
  unconverted data (`bctest` checks it: DXT1/DXT3/DXT5, 0 bad on Linux). For the phone the launcher now converts the game's textures to ETC2 on the PC while
  copying the installed game over (`--phone`, `launcher/etc2/`, `launcher/etc2conv.go`, `launcher/etc2prepare.go`): DXT1 becomes ETC2 RGB8A1 (1-bit alpha),
  DXT3/DXT5 become ETC2 RGBA8/EAC, in every `igImage2` of the 46 level `.bld` files, the localized `.pak` pictures (`MAD2_LOGO_US.png` in `title.bld`'s
  language paks and `demo_logo.png` in the demo levels' paks) and every `.texs` of the 7 streamed `.arc` files that have them. The
  compact pieces format stays (`levels-1.pool`, a new `streams-2.pool`; `.arc.data` is not rewritten), and the converted copy is cached in the launcher's
  `etc2-phone` folder (55 files, 12,681 textures, 1.75 GB of texture bytes, about 3.5 min to build once). The first game's level packs that the launcher builds
  (`first-game-golf`, `first-game-rave`, `first-game-shuffle`, `first-game-level/<key>`, also uploaded as `extra/` folders) are converted too: their `.bld` IGA
  archives are rewritten with ETC2 `level.bld` entries into copies cached in `etc2-phone-mad1` (same folder base name and unchanged companion files, about 30 s to build
  once); the converted folders replace the old ones on Send. Only for phones that need it: the launcher reads `adb shell cmd gpu vkjson` (`phoneReadsBC` in `launcher/android.go`); with Vulkan 1.3 and BC1-BC3 that can be sampled the phone keeps the game's own textures and DXVK 2.5.3, an unclear report counts as needing it, `MAD2_PHONE_ETC2=1|0` forces one. Then `settings.txt` gets `DXVK_SAREK_ETC2=1`; `native_android.h` then picks Sarek even on a
  Vulkan 1.3 driver (DXVK 2.5.3 is not patched for ETC2), and the patched Sarek maps DXT1/DXT2-5 to ETC2 formats and enables `textureCompressionETC2`.
  Button icons are converted to ETC2 too (`M2E2` files and a small ETC2 decoder in `native_icons.h`). The conversion keeps 8/16 bytes per 4x4 block, so
  texture memory does not grow 4-8x. Checked on the x86-64 emulator with SwiftShader (ETC2 capable) using the rebuilt emulator APK: the log shows
  `DXVK-Sarek (ETC2 textures)` and `D3D9: DXT1/DXT5 textures are ETC2 (converted game data)`; the title screen and the Waterhole level render correctly, as
  do the touch controls' modern icons from the ETC2 icon file. On the Redmi Note 8 the log shows `Vulkan 1.1 -> DXVK-Sarek (ETC2 textures)`,
  `D3D9: DXT1/DXT5 textures are ETC2 (converted game data)` and `mad2-icons: picture 0 (1024x2048) in style 3`; the converted loading and legal
  pictures, title scene logo, crisp text and modern touch icons render correctly at 1040x480 (the game's own font/icon atlas matched the ETC2 modern set).
  The first Redmi run showed the title scene logo garbled (colored speckles) because the `.pak` pictures had been left as BC3 while Sarek mapped the DXT
  format to ETC2; the converter now converts `.pak` pictures too and the redone title logo renders solid. The title/startup log ranged from about 12 to
  28 fps (with Present sometimes 60-65 ms).
  Earlier, on 2026-12-29, the Redmi Note 8 with the BC decode fallback ran with `mad2-android: Vulkan 1.1 -> DXVK-Sarek`: title and Waterhole pictures were
  right, 12-13 fps at 1560x720 and 21-22 fps at 1040x480, Present taking 28-58 ms; only custom border colour and vertex attribute divisor degrade warnings;
  no crashes. After that the Android manifest was lowered from Vulkan 1.3 to 1.1 (`0x401000`) and the rebuilt app installed again. Touch controls were not
  script-verified (adb refuses to inject input); the emulator was not tried for the BC fallback Sarek run.
- `android/lib`, `android/classes.dex`: finished SDL 3.4.22, DXVK 2.5.3, DXVK-Sarek 1.15.0 and vkd3d-shader 1.18; `tools/android/build_libs.sh` makes them from their sources.
- `tools/android/run_app.sh SECS [SETTING=value ...]` starts the app through adb, takes a picture and shows crashes and frame rate.
- The 64-bit runtime can be built for the PC too (`tools/android/build_pc64.sh`): the quick way to find 64-bit mistakes.

## What a real phone has to show
- **Order of memory accesses.** x86 shows other threads writes in order, ARM does not have to. The game's own `lock` instructions are full barriers, all its critical sections are
  real on ARM (`MAD2_REAL_CS=0` = as on the PC), and the table of Direct3D objects is published in order. Code of the game that relies on plain writes between threads could still
  fail now and then. The emulator translates ARM on an x86 processor and cannot show this. If a phone crashes at random: `MAD2_ONE_CORE=1`; if that cures it, this is the cause.
- **Graphics driver.** DXVK needs Vulkan 1.3 and texture formats BC1-BC3; DXVK-Sarek takes over on the others (Vulkan 1.1). Recent Qualcomm Adreno (Snapdragon 8 Gen 1 and later) has the best chances; Mali, Xclipse and PowerVR are open.
- Speed and memory: 0.9 GB in Waterhole.

What the first real phone needed (all in `dxvk-2.5.3-android.patch`, except the last):
- PowerVR has the BC1-BC5 formats but not the feature `textureCompressionBC`, which DXVK demanded: now only asked for where it exists.
- A phone held sideways answers `VK_SUBOPTIMAL_KHR` to every picture, because we leave the turning to Android. DXVK made the swap chain again each time: 23 fps instead of 120, with processor and graphics
  chip nearly idle. Now accepted on Android.
- Its screen shows 120 pictures a second, the game's physics are made for 60: `MAD2_FPS_LIMIT=60` unless set (0 = no cap).
Measuring: the manifest allows Android's profiler (`profileable`): `adb shell simpleperf record --app recomp.mad2 --trace-offcpu -e cpu-clock --call-graph fp --duration 5 -o /data/local/tmp/p.data`.

## Tested and not tested
In the emulator with real touches (rc15): the opening movies and skipping them, title, a new game with its save, pause page, achievements, Settings, first scene of Waterhole. Fingers for walking, camera and jumping: on the PC with `MAD2_TOUCH_SCRIPT`.
2026-12-29, emulator x86_64 and PC: Launcher **Send** deploys the Lua mods (16 listed on the phone; an existing `mods/data/enabled_mods.txt` is left unchanged); **Game quality** and live **Lines of the picture**
(rendered backbuffer 1600x720 -> 2000x900); real adb swipe on the right side generated mouse deltas (the old right stick did not); Sarek forced with BC decode on the title and menu.
2026-12-29, Redmi Note 8 with the final build: launcher **Send** installed the app and deployed the mods without changing the user's `settings.txt`, `my-settings.txt` or saves; Sarek + BC decode; Settings **Lines of the picture** 1040x480 -> 1300x600 live
(device reset, backbuffer 1300x600) and **Game quality** saved; a scripted right-side swipe produced mouse deltas; the clean title logo/text was captured after the BC3 decode fix, and the installed APK's Sarek library matches the rebuilt one. Still not tried on a real phone: camera turning while walking (done on PC with `MAD2_TOUCH_SCRIPT`, and swipes on the emulator), a real controller, long play.
2026-12-29, ETC2 conversion: emulator x86_64 with SwiftShader and the rebuilt APK: `DXVK-Sarek (ETC2 textures)` / `DXT1/DXT5 textures are ETC2`; title, Waterhole, and the ETC2 M2E2 touch icons render correctly. On the Redmi Note 8 the rebuilt app ran with converted ETC2 game data: the log shows `DXVK-Sarek (ETC2 textures)`, `DXT1/DXT5 textures are ETC2 (converted game data)` and `mad2-icons: picture 0 (1024x2048) in style 3`; the converted loading/legal pictures, title scene logo (after adding localized `.pak` conversion: the first run's title logo was garbled because `.pak` pictures stayed BC3), crisp text and modern touch icons render correctly; `my-settings.txt` and saves stayed unchanged.
2026-12-29, classic camera stick: emulator x86_64 in Waterhole with real adb touch events. Default (option unset/off): a right-side drag turned the camera only while the finger moved, and holding it still left the camera on the same view. With `MAD2_TOUCH_CAMERA_STICK=1` (in `my-settings.txt` across a restart) the right stick circle drew and the camera kept turning while an off-center finger was held still, then stopped on release. Settings page write and reload, missing value = off, and live switching (pending trackpad deltas and the active camera gesture dropped) were checked with a header harness against `native_touch.h`/`native_settings.h`; the emulator's `my-settings.txt` was put back afterwards.
2026-12-29, first-game packs on ETC2: the converted `first-game-shuffle` folder was pushed to the x86_64 emulator as `extra/first-game-shuffle` and started with `startLevel = Minigame_HotDurian`, `MAD2_MAD1MODE=2`, `MAD2_MAD1SHUFFLE=extra/first-game-shuffle` and `DXVK_SAREK_ETC2=1`. The log shows `mad1level: extra/first-game-shuffle/Waterhole.bld`, `mad1shuffle: the level runs (22)` and 18 of 18 figures found; the Shuffleboard menu renders with its pool scene, characters and text correct. Conversion of shuffle, rave and all nine golf archives was compared byte-for-byte with direct conversion of their `level.bld` entries; the emulator's `my-settings.txt`, `override/alchemy.xml` and extra files were restored afterwards.
2026-12-29, Volcano Rave camera stick: with the saved camera-stick option off, starting `VolcanoRave.bld` in the rebuilt x86_64 emulator APK logs `mad2-touch: camera stick on (Volcano Rave)` from the level-open hook (and the harness checks the right-stick axes, no mouse deltas, and the trackpad returning after another level while the saved option stays off). The cut-down emulator game copy enters the known Volcano Rave missing-cutscene loop, so a dance prompt itself was not rendered there; not yet tried on the Redmi.
