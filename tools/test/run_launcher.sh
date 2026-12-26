#!/bin/bash
# Like run_game.sh, but through the launcher (packs, redirects, demo) with a scratch config made from the given one.
#   OUT=dir [CFG=config.json] [SET='{"res":3}'] [KEYS/PADS/MOUSE/AT as in run_game.sh] run_launcher.sh NAME SECS [launcher options, e.g. --demo]
N=$1 T=$2; shift 2; R=$(cd "$(dirname "$0")/../.." && pwd); O=${OUT:-/dev/shm/mad2-test}/$N
mkdir -p "$O/shots" "$O/saves" "$O/nomods" "$O/cfg/mad2recomp-launcher"
python3 - "${CFG:-$HOME/.config/mad2recomp-launcher/config.json}" "$O/cfg/mad2recomp-launcher/config.json" "$SET" <<'P'
import json, sys
c = json.load(open(sys.argv[1]))
if sys.argv[3]: c.update(json.loads(sys.argv[3]))
json.dump(c, open(sys.argv[2], 'w'))
P
[ -n "$SAVES" ] && cp "$SAVES"/* "$O/saves/" 2>/dev/null
export XDG_CONFIG_HOME=$O/cfg MAD2_SAVE_DIR=$O/saves MAD2_MODS_DIR=${MODS:-$O/nomods} MAD2_MODS_ENABLE=${MODS_ON:-all} MAD2_KEY_SCRIPT=$KEYS MAD2_MOUSE_SCRIPT=$MOUSE MAD2_FMOD_MUTE=${MUTE-1} MAD2_STEAM_SAFE=1
[ -n "$PADS" ] && export MAD2_PAD_SCRIPT=$PADS
[ -n "$AT" ] && export MAD2_D3D_DUMP_BB=1 MAD2_D3D_DUMP_BB_DIR=$O/shots MAD2_D3D_DUMP_BB_AT=$AT
cd "$R" && setsid launcher/mad2launcher --root . --start "$@" > "$O/log" 2>&1 & P=$!
for ((i=0;i<T;i++)); do sleep 1; kill -0 $P 2>/dev/null || break; done
kids(){ for c in $(pgrep -P $1); do kids $c; echo $c; done; }
kill -9 $(kids $P) $P 2>/dev/null; wait 2>/dev/null
L=$(ls "$O"/log "$O"/cfg/mad2recomp-launcher/*.log 2>/dev/null)
echo "[$N] ran ${i}s; crash $(cat $L | grep -ac CRASH); shots $(ls "$O/shots" | wc -l); logs $L"
