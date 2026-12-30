# What is in this tree and whose it is

The runtime, launcher, tools, mods and notes of this project are under the MIT licence (`LICENSE`). The parts below are by others and keep their
own licences; the texts are in `licenses/` or next to the source. How the finished libraries were made: `tools/ship/build_parts.sh`. The sources of the
LGPL and GPL parts are on the release page as `mad2recomp-<version>-library-sources.tar`.

| Part | Origin | Licence |
|---|---|---|
| `source/XRC` | xrc, the translator, with changes (`docs/XRC-UPDATES.md`) | public domain (Unlicense), `source/XRC/LICENSE` |
| `source/runtime/third_party/lua` | Lua 5.4 | MIT |
| `source/runtime/third_party/bink` | The movie decoder of FFmpeg 7.1.1 (Bink 1 video and sound), cut down to one file; what was changed is written at its top | LGPL 2.1 or later (`COPYING.LGPLv2.1` next to it); its source is in every download, and the player's own compiler builds it in |
| `source/runtime/third_party/nuklear` | Nuklear | public domain or MIT |
| `source/runtime/third_party/stb` | stb_vorbis 1.22 (songs of Mad2 in Lemur Rave) | public domain or MIT |
| `source/third_party/include/SDL3`, `lib/libSDL3.so.0`, `lib/launcher/libSDL3.so.0`; Windows: `SDL3.dll`, `bin/SDL3.dll`, `bin64/SDL3.dll` | SDL 3.4.22 | zlib |
| `source/third_party/include/vkd3d`, `lib/libvkd3d-shader.so.1`; Windows: `bin/libvkd3d-shader-1.dll`, `bin64/libvkd3d-shader-1.dll` | vkd3d 2.0, unchanged | LGPL 2.1 or later |
| `lib/uwp/libvkd3d-shader-1.dll` | vkd3d 2.0 changed for UWP (`tools/uwp/vkd3d-uwp.patch`, `tools/uwp/vkd3d_uwp_compat.c`; built by `tools/uwp/build_vkd3d.sh` from the upstream vkd3d-2.0 source) | LGPL 2.1 or later, `licenses/Wine-msvcr80-and-vkd3d-LGPL-2.1.txt`; changes and rebuild steps in `licenses/vkd3d-UWP-changes.txt` |
| `lib/uwp/d3d9on11.dll` | our Direct3D 9 on 11 renderer (`source/d3d9on11`) built for UWP by `tools/uwp/build_d3d9on11.sh`, statically linked with MinGW-w64 `libstdc++`/`libgcc` | MIT (project); compiler runtime under GPL 3 with the GCC runtime exception as in the Windows toolchain row |
| `lib/uwp/libxinputuap.a`, `lib/uwp/libwindowsapp.a` | copies of the MinGW-w64 x64 Store import libraries from the llvm-mingw 20261215 toolchain (`x86_64-w64-mingw32/lib`) | Zope Public License 2.1 and others, `licenses/MinGW-w64-import-libs.txt` |
| `lib/uwp/SDL3.dll` | SDL3-UWP 3.4.22 for UWP from XboxEmulationHub/SDL3-UWP (branch `uwp-3.4.22`, commit `a26646c48035f9829a9395a8b5fc8a048f5274b3`, release `release-uwp-3.4.22-1`, `SDL-UWP.zip` sha256 `f4c22b3c091b71aebe07812bb14f520305b01ab4ea351ece35859b798df60743`; prebuilt `bin/SDL3.dll` sha256 `abf5e58600cb0e547fac7873d4b8bc895f5c22c3bc0f54297df967f00830d76d`) | zlib, `licenses/SDL3.txt` |
| `source/patches/igCore.object-append.edit` | igObjectList::append race fix, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_pace.h` | loading-screen pacing (no wait while clearing, 60/240 pictures a second while loading), adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_loadfast.h`, `source/patches/igCore.loadfast.edit` | parallel reading/unpacking of packed level `.bld` files, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/linux_runtime.c` (FMOD gate), `source/patches/fmod.{update,events,play,silence,double-stop}.edit`, `source/runtime/native_tick60.h` (tick call) | FMOD channel-list thread gate (update, playSound, Channel::stop hand-over, Sound::release), adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_sliders.h`, `source/patches/igCore.sliders.edit` | sliders pointing into level memory end before `igObjectDirectory::reset` frees it, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_screencopy.h`, `source/patches/igGfx.screencopy.edit` | screen effect copy on the card (`copyD3DSurfaces` with `StretchRect` instead of a `GetRenderTargetData`/`UpdateSurface` readback), adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_bones.h`, `source/patches/igGfx.bones.edit` | skip `updateMatrixPalette` bone inversion while `softwareBlending` (+0x68) is off, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_names.h`, `source/patches/igCore.names.edit`, `source/runtime/native_tick60.h` (drawing flag) | cache the string pool's canonical strings by text address while drawing on the main thread (text compared again, reference held), adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_savefix.h`, `source/patches/igCore.savelate.edit`, `source/patches/ScriptInfoLib.savestate.edit`, `source/runtime/linux_runtime.c` (file error codes, atomic save writes, 0-byte saves), `source/runtime/win_compat.h` (UTF-8 environment and wide paths) | failed save errors get their Windows error code and error status, a resting save error state retries twice before finishing or showing the game's damaged-data question, saves are written to a temporary file and renamed on close, 0-byte saves read as missing, and Windows reads folder settings as UTF-8 and uses wide file paths so non-ASCII save folders work, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_fallfix.h`, `source/patches/ViewportRTLib.fall.edit`, `source/patches/fmod.3dlistener.edit`, `source/patches/fmod.3dchannel.edit` | camera uses the figure's own height at the end of a fall instead of the -1.7e38 ground height, and FMOD's listener and 3D channel calls refuse non-number vectors, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/patches/igInsight.clock{1,2,3}.edit`, `source/runtime/native_clockfix.h`, `source/runtime/native_tick60.h` (test hook) | 32-bit tick clock wraps with 16384 s instead of 16383 in `handleEvents` and `drawFrame`, so the first step after 4 h 33 min is not one second long backwards, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_bodyworld.h`, `source/patches/TfbHavokLibrary.bodyworld.edit` | skip the rigid-body step (TfbHavokLibrary 0x2c8d0) when the body was taken out of the physics world for leaving the level's physics box, avoiding the crash at 0x6ebb0 reading address 8, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/runtime/native_mousefix.h`, `source/runtime/native_tick60.h` (mouse allocation call), `source/runtime/linux_runtime.c` (getEvents hook) | whole-count mouse-look allocation per step at uneven frame rates and a virtual 60 Hz allocation for slow movements at high picture rates, adapted from setLore's mad2patch v1.1 (`https://github.com/setLore/mad2patch`) | MIT, `licenses/mad2patch.txt` |
| `source/third_party/wine/msvcr80.dll` | C runtime of Wine 11.23 (`dlls/msvcr80`, `dlls/msvcrt`), as built by Kron4ek/Wine-Builds, moved to address 0x60000000 with `source/scripts/rebase_pe.py` | LGPL 2.1 or later |
| `lib/libdxvk_{d3d9,d3d11,dxgi}.so.0` (3.1.1, unchanged); Windows: `dxvk/*/{d3d9,d3d11,dxgi}.dll` (3.2.1, unchanged) | DXVK | zlib, `licenses/DXVK.txt` |
| `android/lib/*/libdxvk_d3d9.so` | DXVK 2.5.3, changed (`tools/android/dxvk-2.5.3-android.patch`) | zlib |
| `lib/libdxvk_d3d9_sarek.so`, `android/lib/*/libdxvk_d3d9_sarek.so` | DXVK-Sarek v1.15.0, Direct3D 9 only, changed for native Linux/Android (`tools/android/dxvk-sarek-1.15.0-native.patch`); native headers and compatibility fixes partly from DXVK 2.x and hyperwin-dxvk; DirectX headers from MinGW-w64 | zlib, `licenses/DXVK-Sarek.txt`, `licenses/hyperwin-dxvk.txt`; headers LGPL 2.1 or later (notice in `licenses/MinGW-w64-headers.txt`) |
| `android/lib/*/libSDL3.so`, `android/classes.dex` | SDL 3.4.22 for Android | zlib |
| `android/lib/*/libvkd3d-shader.so` | vkd3d 1.18 (source: dl.winehq.org/vkd3d/source; built by `tools/android/build_libs.sh`) | LGPL 2.1 or later |
| `source/third_party/include/ffx` | headers of AMD's FidelityFX SDK 2.3.0 | MIT, in each file |
| `tools/gfx/post.hlsl` (EASU, RCAS) | AMD FidelityFX Super Resolution 1 | MIT, `tools/gfx/LICENSE-FSR1.txt` |
| `source/runtime/native_uifont.h` | DejaVu Sans, a part of its letters (`tools/content/make_ui_font.py`) | Bitstream Vera / DejaVu |
| `source/runtime/native_lua_font.h` | DejaVu Sans Mono | Bitstream Vera / DejaVu |
| in the launcher | Go 1.27 and its library | BSD, `licenses/Go.txt` |
| in the launcher | purego 0.11.3 | Apache 2.0, `licenses/purego-Apache-2.0.txt` |
| Windows: `toolchain/` | clang and lld 23 and the MinGW-w64 headers and libraries of llvm-mingw 20261215 | Apache 2.0 with LLVM exception; MinGW-w64: ZPL and others, `toolchain/licenses/` (`MinGW-w64-COPYING.txt` is the ZPL notice) |
| Windows: `toolchain/bin/ld.exe` | GNU binutils 2.47 with the changes of w64devkit 2.12.1 | GPL 3 or later, `toolchain/licenses/` |
| AppImage: `toolchain/` | clang and lld 23 of llvm-mingw 20261215 | Apache 2.0 with LLVM exception, `toolchain/licenses/` |
| `toolchain/android` and two files in `toolchain/lib` | headers and link libraries of Android's C library, compiler-rt and libunwind, from the Android NDK r27c | Apache 2.0 and BSD (compiler-rt, libunwind: Apache 2.0 with LLVM exception); Linux headers: GPL 2 with the syscall note; `toolchain/licenses/Android-NDK.txt` |
| AppImage: `toolchain/bin/ld` | GNU binutils 2.47, unchanged | GPL 3 or later, `toolchain/licenses/` |
| AppImage: `toolchain/sysroot` | 32-bit glibc 2.36, libgcc 12 and Linux headers of Debian 12 | LGPL 2.1 or later; GPL 3 with the GCC runtime exception; GPL 2 with the syscall note |
| AppImage: `toolchain/lib/libz.so.1`, `libzstd.so.1` | zlib, Zstandard (Debian 12) | zlib; BSD |
| AppImage: the file's start | type2-runtime 20251108 (AppImage project); in it libfuse 3.15 with their patch, squashfuse 0.5.2, zstd, zlib, mimalloc, musl | MIT; libfuse LGPL 2.1, squashfuse and zstd BSD, zlib, MIT |
| `icons/kenney` | Input Prompts by Kenney | CC0, `icons/kenney/License.txt` |

**Not free, belongs to the owners of the game** (Activision, DreamWorks, Toys for Bob):

- `source/demo-exe`: the start-up code of the demo's `Mad2Demo.exe`, translated to C
- `patches/`, only in the release downloads: differences to the game's files. They only work with the game, but contain pieces taken from it (demo levels, the
  costumes of the console versions, translated texts). The texts and voices of the Czech, Polish and Russian releases are not in any download: the launcher takes them from a copy of that release
- function lists and declarations in `source/maps` and `source/overrides` describe the game's DLLs; they contain no code of it

Not included: AMD's FSR, Intel's XeSS and NVIDIA's DLSS libraries. The launcher downloads them from their makers when the player asks for it; they keep their makers' licences, which are saved beside them in `upscalers/`. NVIDIA's DLSS also needs the NGX core of the NVIDIA driver (`nvngx.dll`); NVIDIA's NGX headers and static library are not in this tree, `source/d3d9on11/dlss_ngx.h` only declares the few calls used.

`tools/uwp/uwp-win32-apis.txt`: the names of the Windows functions allowed in UWP apps, from Microsoft's page "Win32 and COM APIs for UWP apps" (https://learn.microsoft.com/en-us/uwp/win32-and-com/win32-apis, documentation under CC BY 4.0; only the list of names was taken).
