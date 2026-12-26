#!/bin/bash
# title_game.sh NAME SECS "ms:KEY ..."   title_keys.sh (keys S A B U D L R) on an invisible display, without sound, with what a launcher config folder holds:
#   CFG=dir    config folder that `XDG_CONFIG_HOME=X launcher/mad2launcher --root . --game GD --first-game DIR --prepare` filled (X/mad2recomp-launcher)
#   GD=dir     game folder (an install or a retail copy)      LV=Level: start there instead of the title (PADS, KEYS, VARS, AT, SAVES as in run_game.sh)
#   NO1=1      without the first game's golf and shuffleboard   OUT=dir (default /dev/shm/title_game)
# From the title with an empty profile to Quick Play: 10500:S 13500:A 16500:A 19500:A 26000:R 27500:A 32000:A; with a profile in slot 2: 10500:S 13500:A 17000:R 19000:A 25000:R 27000:A 31000:A
HERE=$(cd "$(dirname "$0")" && pwd); cd "$HERE/../.." || exit 1; : "${CFG:?}" "${GD:?}"; export GD OUT=${OUT:-/dev/shm/title_game} SDL_AUDIODRIVER=dummy
OV=$CFG/override-retail; [ -f "$GD/mad2-install.json" ] && OV=$CFG/override-install; export OV
[ -z "$NO1" ] && export MAD2_MAD1GOLF=$CFG/first-game-golf MAD2_MAD1SHUFFLE=$CFG/first-game-shuffle MAD2_MAD1RAVE=$CFG/first-game-rave
mkdir -p "$OUT"; if [ -n "$LV" ]; then set -- run_game.sh "$1" "$LV" "$2"; T=$4; else set -- title_keys.sh "$@"; T=$3; fi
timeout $((T+20)) gamescope --backend headless -W 1280 -H 720 -r 60 -- bash "$HERE/$1" "${@:2}" > "$OUT.$2.gs" 2>&1 < /dev/null; command grep -aE "ran [0-9]|STALL" "$OUT.$2.gs"
