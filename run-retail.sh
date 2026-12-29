#!/bin/sh
# Start the game program (the launcher does this too, with its settings in the environment).
#   ./run-retail.sh [SECONDS] [-v|-q]     SECONDS: end by itself, -v: also write mad2.log with every import, -q: no output
# MAD2_GAME_DIR: the game folder (an install made by the launcher, or the original). MAD2_EXE_IMAGE: Mad2Demo.exe (an install has it).
# MAD2_GPU=0: software rendering, very slow. MAD2_NOVSYNC=1: no vsync.
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE" || exit 1

VERBOSE=0 QUIET=0
for a in "$@"; do
    case "$a" in
        -v) VERBOSE=1 ;;
        -q) QUIET=1 ;;
        *[!0-9]*) ;;
        *) export MAD2_HANG_ALARM="$a" ;;
    esac
done
fail() { echo "$1" >&2; exit 1; }

BIN=${MAD2_BIN:-bin/mad2-retail}          # MAD2_BIN: another build, for comparisons (tools/perf/ab.py)
[ -x "$BIN" ] || fail "The game program is not made yet: start mad2launcher, choose the Game folder and press Install."
[ -d "$MAD2_GAME_DIR" ] || fail "Set MAD2_GAME_DIR to the game folder (the one with Content in it), or use mad2launcher."
[ -n "$MAD2_EXE_IMAGE" ] || export MAD2_EXE_IMAGE="$MAD2_GAME_DIR/Mad2Demo.exe"
[ -f "$MAD2_EXE_IMAGE" ] || fail "There is no Mad2Demo.exe in $MAD2_GAME_DIR. Install the game with mad2launcher first."

# Window and controllers. The Steam Controller's own keyboard/mouse and its pad would both reach the game otherwise.
export DISPLAY="${DISPLAY:-:0}" SDL_VIDEODRIVER=x11 DXVK_WSI_DRIVER=SDL3
if [ "${MAD2_STEAM_SAFE:-0}" = 1 ]; then
    export SDL_HIDAPI_IGNORE_DEVICES="${SDL_HIDAPI_IGNORE_DEVICES:-0x28de/0x1304,0x28de/0x1142,0x28de/0x1102,0x28de/0x1205}"
    export SDL_GAMECONTROLLER_IGNORE_DEVICES="${SDL_GAMECONTROLLER_IGNORE_DEVICES-0x28de/0x1142,0x28de/0x1304}"
    export SDL_JOYSTICK_HIDAPI_STEAM="${SDL_JOYSTICK_HIDAPI_STEAM-0}"
else
    export SDL_JOYSTICK_HIDAPI_STEAM="${SDL_JOYSTICK_HIDAPI_STEAM-1}"
fi
export MAD2_NATIVE_XINPUT=1 MAD2_KEYBOARD_PAD="${MAD2_KEYBOARD_PAD:-0}" MAD2_MOUSE_CAPTURE="${MAD2_MOUSE_CAPTURE:-off}"
if [ "${MAD2_VIRTUAL_GAMEPAD:-1}" = 1 ]; then export MAD2_VIRTUAL_GAMEPAD=1; else unset MAD2_VIRTUAL_GAMEPAD; fi

# Graphics
export MAD2_WINDOW_SIZE="${MAD2_WINDOW_SIZE:-1280x720}"
if [ "${MAD2_GPU:-1}" = 1 ]; then
    unset VK_DRIVER_FILES
else
    for f in /usr/share/vulkan/icd.d/lvp_icd.i686.json /usr/share/vulkan/icd.d/lvp_icd.json; do [ -f "$f" ] && { export VK_DRIVER_FILES="$f"; break; }; done
fi
if [ "${MAD2_NOVSYNC:-0}" = 1 ]; then
    export DXVK_CONFIG="d3d9.presentInterval = 0; dxgi.syncInterval = 0; dxvk.tearFree = False" vblank_mode=0 MESA_VK_WSI_PRESENT_MODE=immediate
fi
LIBS=${MAD2_LIB_DIR:-$HERE/lib}          # MAD2_LIB_DIR: other libraries, for the 64-bit test program (tools/android/build_pc64.sh)
export LD_LIBRARY_PATH="$LIBS" XDG_CACHE_HOME="$HERE/.cache"
if [ "${MAD2_D3D11:-0}" = 1 ]; then      # our Direct3D 11 backend on DXVK's Direct3D 11
    export MAD2_DXVK_LIB="$LIBS/libd3d9on11.so" MAD2_D3D11_LIB="$LIBS/libdxvk_d3d11.so.0" MAD2_D3D11_CACHE="${MAD2_D3D11_CACHE:-$HERE/.cache/d3d11}"
fi
# DXVK-Sarek (Vulkan 1.1) is an optional choice for old graphics cards, never the default on Linux:
# MAD2_DXVK_SAREK=1 picks it when MAD2_DXVK_LIB does not name a library already.
if [ -z "${MAD2_DXVK_LIB:-}" ] && [ "${MAD2_DXVK_SAREK:-0}" = 1 ]; then
    [ -f "$LIBS/libdxvk_d3d9_sarek.so" ] && MAD2_DXVK_LIB="$LIBS/libdxvk_d3d9_sarek.so"
fi
export MAD2_SDL_LIB="$LIBS/libSDL3.so.0" MAD2_DXVK_LIB="${MAD2_DXVK_LIB:-$LIBS/libdxvk_d3d9.so.0}"
export MAD2_NATIVE_D3DX_CTAB=1 MAD2_NATIVE_D3DX_SEMANTICS=1 MAD2_NATIVE_D3DX_COMPILER="$LIBS/libvkd3d-shader.so.1"

# The game: MAD2_DEMO names the start program (that of the demo, without copy protection), MAD2_RETAIL the full game's DLLs and levels.
export MAD2_OVERRIDE_DIR="${MAD2_OVERRIDE_DIR:-$HERE/override-retail}"
export MAD2_DEMO=1 MAD2_RETAIL=1 MAD2_ANY_LEVEL=1 MAD2_HAVOK_REAL=1 MAD2_AWL_INIT_FORCEC=1
# Window messages that end the pause the game starts in (native_d3d9.h)
export MAD2_BOOT_EVENT2="${MAD2_BOOT_EVENT2-0xB0}" MAD2_BOOT_EVENT3="${MAD2_BOOT_EVENT3-0xB0}" MAD2_BOOT_EVENT3_AT=150 MAD2_BOOT_EVENT3_EVERY=120
export MAD2_ARK_FORCE="${MAD2_ARK_FORCE-0}"

if [ "$VERBOSE" = 1 ]; then
    MAD2_VERBOSE=1 MAD2_TRACE_IMPORTS=1 "$BIN" 2>&1 | tee mad2.log
elif [ "$QUIET" = 1 ]; then
    exec "$BIN" >/dev/null 2>&1
else
    exec "$BIN"
fi
