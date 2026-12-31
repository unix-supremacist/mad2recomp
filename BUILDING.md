# How it is built

GitHub Actions runs the launcher's Go vet/test suite and the content shop/syntax/path checks on every push to `main` and pull request (`.github/workflows/ci.yml`). These headless checks need no game files; building and running the translated game still needs the retail game folder as below.

From this tree: install Go and what the README lists, run `./launcher/build.sh`, put `mad2recomp-patches.zip` from the release page into this folder, start `./launcher/mad2launcher`.

`launcher/mad2launcher --build --game DIR` makes `bin/mad2-retail` (the first step of the Install button; code: `launcher/build.go`):

1. **DLLs.** The 40 engine DLLs are found in the game folder and compared with `source/metadata/dlls.json` (checksums of code and data; build
   dates and signatures may differ). All of them want the same address, so each is moved to its own. The results, which the game also loads
   at start-up, go to `input/recomp-retail/`.
2. **Translation.** `source/XRC/xrc` writes C for every function (`build/gen/`, 3 seconds). The function lists in `source/maps/` came from Ghidra;
   `source/overrides/*/xrc.cfg` says how floating-point values cross calls. `source/patches/` has the two changes to FMOD and one to igCore (a rare crash of the original while loading).
   Then the launcher makes the result faster (docs/PERFORMANCE-NOTES.md, third round): registers stay in the processor across calls (`keep.go`), short calls (`short.go`), the 28 300 calls from one DLL to
   another become direct ones, except where the runtime has a hook (`bind.go`), and the functions that run all the time move into one file (`hot.go`, with the lists in `source/profile/`).
   `build/gen/*/bound.txt` lists the direct calls; start the game with `MAD2_CHECK_BIND=build/gen` after adding a hook: the log says how many of them would miss one (it must be 0).
   When building: `MAD2_KEEP=check` makes a program that checks the registers, `MAD2_KEEP=0`, `MAD2_SHORT=0`, `MAD2_PROFILE=0` leave a step out.
   `Mad2.exe` itself is copy-protected, so its small start-up code is in the tree already translated (`source/demo-exe`, from the demo).
3. **Compiling.** clang builds that and `source/runtime/` (Windows API, Direct3D through DXVK, sound, input, mods) as one 32-bit program.
   On Windows there is a 64-bit one too (`bin64/`, with `linux_runtime64.c` like the Android app): the game's 32-bit addresses live in one 4 GB block.

Options: `--jobs N`, `--windows` (cross-compile `bin/mad2-retail.exe`; also needs `i686-w64-mingw32-gcc`; on Windows the compiler in `toolchain/` is used), `--windows --x64` (`bin64/mad2-retail.exe`; needs `x86_64-w64-mingw32-gcc`), `CLANG=` another compiler,
`toolchain/` in this folder (as in the AppImage) is used before the compiler of the system on Linux, too,
`--android` (`bin/mad2.apk`; the packages have all it needs, from the source tree also with the Android SDK and NDK; see `docs/ANDROID-NOTES.md`),
`--xbox` (`bin/uwp/Mad2Recomp.appx`; experimental, untested; builds from a finished install in `--game DIR`; `--xbox-backend sdl3` selects the optional SDL3-UWP backend instead of the built-in one; see [Xbox toolchain, signing and setup](launcher/README.md#xbox-uwp)).
Runtime options are environment variables; `run-retail.sh` shows the common ones. `MAD2_VERBOSE=1` logs a lot more.

| Folder | |
|---|---|
| `launcher/` | the launcher: building, installing, settings (Go; `go test ./...`). From an AppImage it copies the recomp to `~/.local/share/mad2recomp` first (`appimage.go`) |
| `source/` | see `source/README.md` |
| `patches/` | changes to the game's files, as differences to the originals. Not in the repository, but in the release downloads. For a launcher built from this tree: put `mad2recomp-patches.zip` into the main folder (unpacked by `launcher/bundle.go`) |
| `tools/content/` | makes `patches/`: `build_packs.sh RETAIL DEMO WORK` (needs `developer-packs.zip`, which is not published, unpacked here, a real demo copy and, for the languages, those releases) |
| `tools/test/` | scripted runs without touching saves or settings: `run_game.sh`, `title_game.sh`, `physics.sh`; Windows programs in Wine: `wine_run.sh`, `wine_game.sh` |
| `tools/gfx/` | shaders of the picture effects, button pictures |
| `tools/ship/` | `build_parts.sh` makes the libraries, the Windows translator and the compiler folders; `make_release.py` packs the downloads, the AppImage too; `make_languages.py` packs your `.lang` files; `common.py` searches the repository for personal paths (run it before a commit) |
| `android/`, `tools/android/` | finished parts of the Android app and how they are made; test scripts |
| `tools/uwp/` | UWP/Xbox build tooling: `build_runtime.sh`, `build_d3d9on11.sh`, `build_vkd3d.sh` (vkd3d 2.0 plus `vkd3d-uwp.patch`/`vkd3d_uwp_compat.c`, source notice in `licenses/vkd3d-UWP-changes.txt`), `patch_pe.py`, `check_imports.py` (UWP import allowlist and AppContainer/subsystem check) |
| `source/d3d9on11/` | our Direct3D 11 backend: a library that takes the game's Direct3D 9 calls and draws with Direct3D 11 (`docs/GRAPHICS-NOTES.md`). `sh source/d3d9on11/build.sh linux32\|linux64\|win32\|win64 OUTPUT [dxvk-native folder]` |
| `lib/` | 32-bit DXVK (native), DXVK-Sarek for old graphics cards (Vulkan 1.1), our Direct3D 11 backend, vkd3d-shader and SDL3; `lib/launcher/` 64-bit SDL3 for the launcher |
| `tools/android/dxvk-sarek-1.15.0-native.patch` | changes that build DXVK-Sarek v1.15.0's Direct3D 9 for Linux and Android (native headers, SDL3 WSI, BC decode when the phone cannot read BC textures); `DXVK_SAREK_SRC=... tools/android/build_libs.sh ...` builds it |

`source/XRC/xrc` is built from `source/XRC/src` with [Odin](https://odin-lang.org) (`build.sh`); the C it writes is the same.
