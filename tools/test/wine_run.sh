#!/bin/bash
# Run a Windows program in Proton on an invisible display (gamescope headless), without sound, and keep pictures of it.
#   [AT="12 20"] [KEYS="9:Return 14+3:Up"] [PFX=dir] [OUT=dir] wine_run.sh NAME SECS FOLDER EXE [ARGS]
# AT: seconds at which a picture is written to OUT/NAME-SEC.png. KEYS: second[+how long]:X key name, or Button1..3 of the mouse; they go only to the invisible display.
# HZ: pictures a second of the invisible display (60).
# PFX: the Wine folder (made on first use, about 700 MB). DLLS: more WINEDLLOVERRIDES. PROTON: which Proton. Everything the run started is stopped at the end.
N=$1 T=$2 D=$3; shift 3; HERE=$(cd "$(dirname "$0")" && pwd); O=${OUT:-/dev/shm/wine-test/out}; U=winerun-$$; mkdir -p "$O"
export WINEPREFIX=${PFX:-/dev/shm/wine-test/pfx} GAMEID=0 PROTONPATH=${PROTON:-$(ls -d "$HOME"/.local/share/Steam/compatibilitytools.d/GE-Proton10* 2>/dev/null | tail -1)} UMU_RUNTIME_UPDATE=0
export WINEDEBUG=${WINEDEBUG:--all} WINEDLLOVERRIDES="winemenubuilder.exe=;$DLLS" SDL_AUDIODRIVER=dummy PULSE_SERVER=none; mkdir -p "$WINEPREFIX"
cd "$D" || exit 1; systemd-run --user --scope -q --unit=$U gamescope --backend headless -W ${W:-1280} -H ${H:-720} -r ${HZ:-60} -- umu-run "$@" > "$O/$N.log" 2>&1 & 
python3 -I "$HERE/wine_drive.py" $U "$T" "$O/$N" "$AT" "$KEYS"
systemctl --user stop $U.scope 2>/dev/null; wait
