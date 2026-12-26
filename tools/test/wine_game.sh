#!/bin/bash
# The Windows build (bin/mad2-retail.exe) in Wine: use it as RUN of run_game.sh, which sets everything else (saves, keys, pictures from inside the game):
#   RUN_SHELL=bash RUN=tools/test/wine_game.sh [everything run_game.sh takes] tools/test/run_game.sh NAME LEVEL SECS
# Not real Windows: a pass here says the program starts and draws, not that every Windows machine is fine.
HERE=$(cd "$(dirname "$0")" && pwd); R=$(cd "$HERE/../.." && pwd)
for v in $(compgen -e | command grep '^MAD2_'); do case ${!v} in /*) export $v="Z:${!v}";; esac; done
# the two DLLs a Windows player has in bin\: here Proton's own (32-bit)
export MAD2_SDL_LIB=${SDL_DLL:-Z:$(ls "$HOME"/.local/share/Steam/compatibilitytools.d/GE-Proton10*/files/share/wine/mono/*/lib/x86/SDL3.dll | tail -1)}
[ -n "$MAD2_EXE_IMAGE" ] || export MAD2_EXE_IMAGE="$MAD2_GAME_DIR/Mad2Demo.exe"
export MAD2_STDERR_FILE=${MAD2_OVERRIDE_DIR%/ov}/win-stderr.txt MAD2_NATIVE_XINPUT=1
KEYS= AT= OUT=${WOUT:-/dev/shm/wine-test/out} exec env -u LD_LIBRARY_PATH "$HERE/wine_run.sh" win ${WSECS:-40} "$R" "$R/bin/mad2-retail.exe"
