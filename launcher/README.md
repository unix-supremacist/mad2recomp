# mad2launcher

Small launcher for the native Linux recomp. Go, no cgo: SDL3 is loaded at run time through
[purego](https://github.com/ebitengine/purego) (needs a 64-bit `libSDL3.so.0` on the system; set `SDL3_LIB` to
point elsewhere). Text is SDL's built-in debug font, so there are no font files.

    ./build.sh            # -> ./mad2launcher (static, ~3 MB)
    ./mad2launcher        # run it from anywhere inside the recomp tree, or: --root DIR / MAD2_RECOMP_ROOT

Mouse: click a row's `<` / `>` half to change it, click LAUNCH / LAUNCH DEMO (STOP while the game runs), `[Browse]` and `[Install]`.
Keyboard: Up/Down select, Left/Right change, Enter/Space activate, Esc quits (a running game keeps running).
Controller: D-pad or left stick select/change (hold to repeat), A or Start activates, B jumps back to LAUNCH, View/Back quits. Anything SDL3 knows as a
gamepad works, also plugged in later (`gamepad.go`). The launcher lets go of every controller before a game starts and takes them again after it ends.

What it sets (saved to `~/.config/mad2recomp-launcher/config.json`):

| Row | Effect |
|---|---|
| **LAUNCH** | the game (`run-retail.sh`) |
| **LAUNCH DEMO** | the demo's own title screen, Waterhole and Convoy Chase, from an installed copy (below); same recomp as LAUNCH, `startLevel = "title_Demo"` and `isDemo = "true"` (the demo's own pause menu and logo), saves in `<game>/saves-demo` because the demo writes save_game0 as soon as it starts. Without an install, a separate demo copy is started with `run.sh` if there is one |
| Resolution / Quality | `MAD2_WINDOW_SIZE`, plus `ScreenWidth/ScreenHeight/VideoQuality/VideoSettingsSet` in a **private copy** of the override `alchemy.xml` (`~/.config/mad2recomp-launcher/override-*/`); the shipped files are never edited |
| Display mode | `MAD2_WINDOW_MODE`: in a window; `borderless` = over the whole monitor, whose mode stays as it is (a resolution of another shape is replaced by the monitor's own, or the picture would be distorted); `fullscreen` = the monitor is switched to the resolution, and borderless when it has no such mode (always so on Wayland). *Monitor* Auto = the main one in these two |
| Anti-aliasing | `MAD2_AA`: off, FXAA, MSAA 2x/4x/8x, TAA (GRAPHICS-NOTES.md) |
| Render scale | `MAD2_RENDER_SCALE`: the 3D picture in a lower (enlarged with FSR 1) or higher resolution; menus stay sharp |
| Shaders | `MAD2_LOOK=1`: light, contrast and colour effects of the recomp, only with Quality High |
| Shadows | `MAD2_SHADOW_RES`: the characters' shadows in 1024 (original), 2048 or 4096 |
| Water Caves | `MAD2_WII_CAVES=1`: light and fog like on the Wii (CAVES-NOTES.md) |
| Button icons | `MAD2_ICONS`: automatic, Xbox, PlayStation, Nintendo or modern (CONTROLLER-NOTES.md) |
| VSync / Frame cap | off by default (no frame limit). On: the game draws at most the chosen number of frames, with the recomp's own timing (`MAD2_FPS_LIMIT`; DXVK's limiter gave 53 instead of 60 and uneven frames). Off: `MAD2_NOVSYNC=1`, no cap |
| Audio | off sets `MAD2_AUDIO_OFF=1` |
| Language | `MAD2_LANGUAGE`; the seven of retail, plus the ones an install added (Czech, Polish, Russian) |
| Mods | opens the list of Lua mods (`mods/*.lua`); all are off until switched on. The list is `mods/data/enabled_mods.txt`, shared with the Mods page of the debug menu in the game (`mods.go`) |
| Slow-PC profile | Windows only: `MAD2_WINPROF=1` writes up to six 10 s thread samples to `last-run.log` (module shares, top 40 functions/addresses, target CPU vs wall time, exceptions per second). `MAD2_IMPORT_HIST=1` is separate and changes hot import dispatch |
| Keyboard | *Game's own keys* (default): the PC keyboard and mouse controls, `MAD2_KEYBOARD_PAD=0` and `MAD2_MOUSE_CAPTURE=auto` (mouse held during play, free in menus). *As a controller*: `MAD2_KEYBOARD_PAD=1`. Saved as `keys_as_controller`; the old `keyboard_pad` setting is ignored (it was on by default, and off did nothing) |
| Renderer | Linux: *DX9 + DXVK* (default), *DX11 + DXVK*, *DX9 + DXVK-Sarek* (old Vulkan 1.1 cards) or *Software (slow)*. `MAD2_GPU` (0 = the system's software Vulkan, very slow), `MAD2_D3D11`, `MAD2_DXVK_SAREK`; Windows has its own list of programs |
| Game folder | `MAD2_GAME_DIR`; the folder with `Mad2.exe`. Set to the original retail copy before installing; a finished install puts itself here |
| Extra languages | the folder of a Czech, Polish or Russian copy, or one with finished `.lang` files or `mad2recomp-languages.zip`; shows which are still missing |
| First game | optional: a folder with Madagascar (2005) for PC. Its animations are used by the cheats First Game Alex, Marty, Gloria and Melman (`--first-game DIR` without the window) |
| *(no row)* First game's minigames | always there with a first game folder: Africa Arcade > Quick Play gets three entries of its own next to the game's: Mini-Golf (2005), a round that starts with Tiki and goes on with the nine holes of the first game, Shuffleboard, and Lemur Rave, which runs from the first game's own scripts (`MAD2_MAD1GOLF`, `MAD2_MAD1SHUFFLE`, `MAD2_MAD1RAVE`; `golf.go`, `golflevel.go`, `shuffle.go`, `storylevel.go`, `m1kit.go`). On by itself. Made at the next launch from the folder, about 400 MB in `~/.config/mad2recomp-launcher/first-game-golf`, `first-game-shuffle` and `first-game-rave`; switched off, they are deleted at the next launch. The game's own golf stays as it is; the best scores of the first game's holes are not kept. `--first-game-golf` without the window |
| First game level | with a first game folder: Launch starts in one of the eleven story levels of the first game (Coming of Age in two parts), to walk around in; missions, characters, cutscenes and sounds of the first game are not in it. The first game's own doorways lead from area to area and back, a yellow ring leads on where it had a scene instead, and the ring at the end of a level loads the next one (`MAD2_MAD1LEVEL`; `storylevel.go`). Made at the next launch in 5 to 15 seconds from the folder, about 80 MB in `~/.config/mad2recomp-launcher/first-game-level`, the one after it is made too, the others go. Saves of its own (`first-game-saves`). `--first-game-level KEY`; Off = the usual game |
| Install to / Install | see "Install" below |

The game's output goes to `~/.config/mad2recomp-launcher/last-run.log`. Stop sends SIGTERM to the game's process
group (SIGKILL after 4 s).

Testing without a display: `go test ./...` (input handling, XML patching, env building and process start/stop use
synthetic events and a fake game); `SDL_VIDEODRIVER=offscreen ./mad2launcher --screenshot out.bmp` renders one frame;
`--dry-run` writes the override and prints the command and `MAD2_*` environment.

## Windows

The release zip has everything: `mad2launcher.exe` and x64 `SDL3.dll` on top, `source\XRC\xrc.exe`, the compiler in `toolchain\` (clang and the 32-bit system files
of llvm-mingw, GNU `ld.exe`), x86 `SDL3.dll` and `libvkd3d-shader-1.dll` in `bin\` (made by `tools/ship/build_parts.sh`). On Windows the launcher uses that compiler
when it is there; every tool runs without a console window (`hideConsole`). From Linux: `GOOS=windows GOARCH=amd64 go build -ldflags='-s -w -H windowsgui'` makes
`mad2launcher.exe`, `mad2launcher --build --windows --game DIR` cross-compiles `bin\mad2-retail.exe` (clang and `i686-w64-mingw32-gcc`).
The game sets the defaults of `run-retail.sh` itself and uses the system `d3d9.dll`. Without its `SDL3.dll` the launcher says so in a message box.
Tested in Wine (Proton GE, 2026-12-24: game, launcher, `go test`, `--prepare`; `tools/test/wine_run.sh`, `wine_game.sh`); 2026-12-25: translation, compiling and install with the release zip in a folder with spaces); never on real Windows. Wine cannot run the compiler from `/dev/shm`.

### Xbox (UWP)

**Xbox: experimental, untested.** Install the game with the launcher first, keep the original PC game folder available, and run `mad2launcher --build --xbox --game INSTALL_DIR` from a terminal. On Windows, use `mad2launcher.exe` and the toolchain included in the ZIP. On Linux, the AppImage's desktop toolchain is for Linux only: install `clang` and the x64 mingw-w64 development toolchain (`g++-mingw-w64-x86-64` on Debian/Ubuntu). The builder needs clang with the Windows x64 target and the x64 mingw-w64 headers, UCRT and compiler runtime. Both downloads include our copies of the Store import libraries `libwindowsapp.a` and `libxinputuap.a`, so an older Debian/Ubuntu mingw-w64 without the first one still works. Microsoft's Windows SDK, xwin, MakeAppx and SignTool are unnecessary. The renderer and shader compiler are already in both downloads.

The launcher makes its own signing certificate and keeps the private key (`uwp-key.pem`) in its settings folder. It puts the public `mad2recomp-uwp.cer`, `XBOX-SETUP.md` and `Mad2Recomp.appx` in `bin/uwp/` (override with `MAD2_UWP_OUT`). Only the public certificate is needed on the Xbox. Keep the key for updates and do not share the game package, which contains your own game's files. The finished package has to be smaller than 4 GiB.

Only the separate probe has run on a console. For game package feedback, follow `XBOX-SETUP.md` and send `LocalState/mad2-uwp-log.txt` or the Device Portal's error if the package does not start.

`--xbox-backend own` (the default) uses our CoreWindow, XInput and XAudio2 code. `--xbox-backend sdl3` packages the optional SDL3-UWP 3.4.22 backend: it lets `SDL3.dll` own the WinRT window and use SDL3's gamepads and WASAPI audio, and writes the marker `uwp-backend-sdl3.txt` into the package. `d3d9on11.dll`, `libvkd3d-shader-1.dll` and `lib/uwp/SDL3.dll` are always packaged; with a default package you can try SDL3 without rebuilding by putting a file named `mad2-uwp-backend-sdl3.txt` in LocalState. SDL3-UWP is a prebuilt Microsoft-compiler DLL (`XboxEmulationHub/SDL3-UWP`, zlib) and needs the UWP C++ runtime DLLs (`MSVCP140_APP.dll`, `VCRUNTIME140_APP.dll`, `VCRUNTIME140_1_APP.dll`, `vccorlib140_app.DLL`). If `SDL3.dll` cannot be loaded, the log says so and the game falls back to the built-in backend. The SDL3 backend has not been run on an Xbox.

For developers: see `source/uwp/` and `tools/uwp/`; `python3 tools/uwp/check_imports.py FILE` checks the UWP imports.

## Install

The button first makes the game program from the game's DLLs when it is missing or older than its sources (`build.go`, BUILDING.md; only this step:
`--build --game DIR`), then the copy of the game.

*Install to* picks the folder, *Install* makes a compact copy of the game there (a folder with other things in it gets a `Madagascar 2 Recomp`
subfolder). The original retail folder is only read, and it is not needed any more to play afterwards. No demo copy is needed.

- **4.24 GB** (measured) instead of 6.3 for retail, with the demo levels and all 10 languages (`install.go`, `compact.go`):
  voice lines that 4 or more levels have are stored once in `global.arc`; the 11 golf courses, 3 diving spots, Musical Chairs and Hot Durian
  use the `.arc` that already contains theirs (every file is compared by content first; an archive with a different file stays); the
  minigames that new-cheats folds into another level are left out.
- **Languages:** Czech, Polish and Russian, all voiced, come from `patches/languages/*.lang`, which the row *Extra languages* (`--make-lang-file DIR`) makes from a copy of that
  release or takes ready-made. All three are needed, or the install stops before it starts (`needLanguages`): 4.24 GB with all ten (measured).
- **Level files as pieces** (`iga/pieces.go`; the game's side: `source/runtime/native_pool.h`): instead of `X.bld` there is `X.bld.pieces`, a list
  of about 16 KB long pieces, and one `levels-N.pool` with every piece once (1.78 GB of level files become 0.89). The game unpacks ahead of its own
  reading and opens a level in 0.3 s instead of 1.2 (files in the disk cache; from an empty cache on a SATA SSD 0.1 to 0.2 s more; not measured on a mechanical disk). A plain `.bld` in the same place or in the override folder comes first, so mods and own
  files work as before; `--extract` reads both. Every Install press checks the whole pool and writes damaged levels again; what updates leave
  behind is cleared away when it is more than an eighth of the pool.
- **Streamed files as pieces** (`iga/arc.go`): instead of `X.arc` there are `X.arc.pieces` (the list), `X.arc.data` (voices, music, movies: they do not
  get smaller and are kept as they are) and one `streams-N.pool` (animations, picture sets, what two archives share). The game still sees the
  uncompressed archive. A missing or cut-off `.arc.data` is written again by Install; what is inside it is only checked by `tools/test/pooltest.c`.
- **The rest is packed again** as tightly as the format allows (`deflate.go`; this used to be a separate Recompress button). It only works on pieces that can
  need a disk block less, on all cores.
- **Patch packs are built in** (every retail pack, whatever the Patches row says), including `patches/demo-levels`.
- Not copied: backups, `*_Demo` files, mods, logs, most DLLs and anything else the recomp does not read (it
  does need the names in `rtplugins/` and `commonplugins/`: without them the game crashes right after opening global.arc). Saves are copied, never replaced.
- Stop it any time (press Install again, or close the launcher) and press Install to continue. After a pack changed, the same button
  updates: only the files it touches are written again. `mad2-install.json` in the folder keeps track; it also holds the redirects, which
  go to `~/.config/mad2recomp-launcher/override-install/redirects.txt` at each start.
- Refused: another game version (checked by checksum; the patched files are made first, so it shows in the first minute), an incomplete copy, too little space, the original folder itself or a folder inside
  it, a non-empty folder that is not an install, more than 32 redirects (the recomp's table size).

    ./mad2launcher --install DIR                 # the same without the window (source: Game folder or MAD2_GAME_DIR)
    ./mad2launcher --start [--demo]              # start without the window

Demo movies: the demo's intro and trailer (26 MB per language) are not in retail and are not carried; the retail intro and attract movie stand in.
The recomp does not play movies yet, so nothing is missing on screen today.

`patches/demo-levels` (install-only, 14.7 MB) is made by `tools/demo-levels/build_demo_pack.sh` from a retail and a demo copy. **Run it again
after every change of new-cheats to global.bld**: the pack builds on that file, and an install refuses it otherwise.

Extra `patch.json` fields for installs: `install_only`; `create` (a new archive, each file a delta of the same file in `container`); `add` (one more
file in an `.arc`: `same_as` another entry, or a `delta` of `base`); `make` (a loose file from another; `Mad2Demo.exe`, which the recomp reads
at start; the pack has it whole, so any `Mad2.exe` will do, also a no-CD one).

## Patches

*Patch packs* live in `patches/<name>/` next to `run.sh`: a `patch.json` plus one binary `.delta` per changed file. On Play with
Patches on, the launcher opens the original archive in the game folder, checks the entry's CRC32 (a pack made for another game version
is refused), applies the delta, and writes the rewritten archive (zlib-chunked, like the originals) into its private override folder
(`~/.config/mad2recomp-launcher/override-<game>/Content/...`). The game's own files are never touched; turning Patches off removes the
patched copies again. The result is cached (stamp file), so only the first launch pays for the rewrite.

Two packs may change the same archive entry only if one was made on top of the other's result (matched by checksum; anything else is
refused), so related changes share a pack: `patches/new-cheats` also carries the restored Duty Free costumes (DutyFree + 13 clothing levels, see COSTUMES-NOTES.md).

Archive rewriting (`iga.RepackFromArchive`): each compressed file's chunk rows go in one of three tables (4-, 2- or 1-byte rows,
header 0x20/0x24/0x28 = row counts, descriptor Mode = first row in that table). The engine picks the table from the file's
decompressed size (< 0x80 sectors -> 1-byte, < 0x8000 -> 2-byte, else 4-byte), so the writer does the same per file and keeps
each source row's zlib/stored flag. (Until 2026-12-21 it put every pak in 1-byte rows, which crashed HungryHippo, whose paks are
~300 KB.) Regression test against a real game folder: `MAD2_GAME_DIR=/path/to/game go test ./iga` (every archive repacked
unchanged must keep a byte-identical header and file table).

Make or update a pack from an edited file (the delta is verified before it is written):

    ./mad2launcher --make-patch NAME --patch-game retail --patch-desc "text" Content/Streams/win/title.bld level.bld /path/to/new-level.bld
    ./mad2launcher --prepare          # apply the packs per the saved config and exit
