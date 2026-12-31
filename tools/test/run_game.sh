#!/bin/bash
# Run the retail recomp for a fixed time with scripted input and dump chosen frames. Nothing of the player's is touched:
# scratch saves, empty mods folder, sound muted.
#   QUALITY=0|1|2: the game's Low/Medium/High
#   OUT=dir OV=override_dir [GD=game] [SIZE=1280x720] [KEYS=..] [PADS=..] [MOUSE=..] [AT=900,1200] [SAVES=dir] [MODS=dir] [DEMO=1] [REDIR=A=B] run_game.sh NAME LEVEL SECS
# KEYS/PADS/MOUSE: see MAD2_KEY_SCRIPT / MAD2_PAD_SCRIPT / MAD2_MOUSE_SCRIPT in source/runtime. OV may hold Content/... (e.g. what `--prepare` wrote).
N=$1 LV=$2 T=$3; R=$(cd "$(dirname "$0")/../.." && pwd); O=${OUT:-/dev/shm/mad2-test}/$N
mkdir -p "$O/shots" "$O/ov" "$O/saves" "$O/nomods"
# never a window on the desktop: the game runs in an invisible gamescope, unless SHOW=1 or it already is in one
if [ -z "$SHOW" ] && [ -z "$GAMESCOPE_WAYLAND_DISPLAY" ]; then
    command -v gamescope > /dev/null || { echo "[$N] needs gamescope to run without a window (SHOW=1: with one)"; exit 1; }
    S=${SIZE:-1280x720}; exec gamescope --backend headless -W "${S%x*}" -H "${S#*x}" -r 240 -- bash "$0" "$@" 2> "$O/gamescope.log" < /dev/null
fi
[ -n "$SAVES" ] && cp "$SAVES"/* "$O/saves/" 2>/dev/null
[ -n "$OV" ] && ln -sfn "$OV/Content" "$O/ov/Content" && cp "$OV/redirects.txt" "$O/ov/" 2>/dev/null
# VARS="Minigame Launch Mode=1;Cheat_X=2": game variables kept at a value (MAD2_TEST_VARS).
# REDIR="ConvoyChase=Card_Match_Game": New Game on the title loads another level (the title's "Press Esc" makes keyboard+mouse the player)
[ -n "$REDIR" ] && for x in bld arc; do printf 'Content/Streams/win/%s.%s\tContent/Streams/win/%s.%s\n' "${REDIR%=*}" $x "${REDIR#*=}" $x; done > "$O/ov/redirects.txt"
sed "s/startLevel = \"[^\"]*\"/startLevel = \"$LV\"/; s/isDemo = \"[^\"]*\"/isDemo = \"$([ -n "$DEMO" ] && echo true || echo false)\"/" "$R/override-retail/alchemy.xml" | sed "s/<Gfx/<Gfx ${QUALITY:+VideoQuality = \"$QUALITY\" VideoSettingsSet = \"1\" ScreenWidth = \"$(echo ${SIZE:-1280x720} | cut -dx -f1)\" ScreenHeight = \"$(echo ${SIZE:-1280x720} | cut -dx -f2)\"}/" > "$O/ov/alchemy.xml"
export MAD2_GAME_DIR=${GD:-$HOME/src/mad2modloader/mad2} MAD2_OVERRIDE_DIR=$O/ov MAD2_SAVE_DIR=$O/saves MAD2_MODS_DIR=${MODS:-$O/nomods} MAD2_MODS_ENABLE=${MODS_ON:-all}
# the original folder has no Mad2Demo.exe (an install made by the launcher has): EXE=path, or the one next to it
[ -f "$MAD2_GAME_DIR/Mad2Demo.exe" ] || for x in "$EXE" "$HOME/mad2/Mad2Demo.exe" "$R/tools/perf/wine-game/Mad2Demo.exe"; do [ -f "$x" ] && export MAD2_EXE_IMAGE=$x && break; done
export MAD2_WINDOW_SIZE=${SIZE:-1280x720} MAD2_KEY_SCRIPT=$KEYS MAD2_MOUSE_SCRIPT=$MOUSE MAD2_FMOD_MUTE=${MUTE-1} MAD2_STEAM_SAFE=1
[ -n "$VARS" ] && export MAD2_TEST_VARS=$VARS || unset MAD2_TEST_VARS
[ -n "$PADS" ] && export MAD2_PAD_SCRIPT=$PADS || unset MAD2_PAD_SCRIPT
[ -n "$AT" ] && export MAD2_D3D_DUMP_BB=1 MAD2_D3D_DUMP_BB_DIR=$O/shots MAD2_D3D_DUMP_BB_AT=$AT
cd "$R" && setsid ${RUN_SHELL:-sh} ${RUN:-./run-retail.sh} > "$O/log" 2>&1 & P=$!
for ((i=0;i<T;i++)); do sleep 1; kill -0 $P 2>/dev/null || break; done
# a run that is still alive but drew (almost) nothing: keep every thread's stack, the stall is rare (seen once in ~60 boots, during loading).
# Check even short runs (15 s or less): the rc20 review stall sat at PRESENT 1 and was killed before the old 20 s check could look.
F=$(grep -a 'PRESENT [0-9]*$' "$O/log" | tail -1 | grep -o '[0-9]*$')
if [ "${F:-0}" -lt 60 ] && kill -0 $P 2>/dev/null; then
    G=$(pgrep -g $P -f mad2-retail | tail -1); [ -n "$G" ] && timeout 20 gdb -p "$G" -batch -ex "thread apply all bt 12" > "$O/stall.txt" 2>&1; echo "[$N] STALLED at frame $F, stacks in $O/stall.txt"
fi
kids(){ for c in $(pgrep -P $1); do kids $c; echo $c; done; }
kill -9 $(kids $P) $P 2>/dev/null; wait 2>/dev/null
echo "[$N] ran ${i}s; crash $(grep -ac CRASH "$O/log"); $(grep -a 'PRESENT [0-9]*$' "$O/log" | tail -1 | grep -o 'PRESENT.*'); shots $(ls "$O/shots" | wc -l)"
