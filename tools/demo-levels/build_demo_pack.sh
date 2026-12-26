#!/bin/bash
# Rebuild patches/demo-levels (the demo made from retail files). Needs a real demo copy; players do not.
# Run it again whenever new-cheats changes global.bld: the pack builds on that file (an install refuses a pack that does not fit).
# usage: build_demo_pack.sh RETAIL_DIR DEMO_DIR WORK_DIR     (WORK_DIR: an empty scratch folder, about 700 MB)
set -e
R=$(cd "$1" && pwd); D=$(cd "$2" && pwd); W=$3; HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); S=Content/Streams/win
mkdir -p "$W/cfg" "$W/nc" "$W/rt" "$W/dm" "$W/out"
ML=${ML:-$ROOT/launcher/mad2launcher}; export XDG_CONFIG_HOME=$W/cfg
MAD2_GAME_DIR=$R "$ML" --root "$ROOT" --extract "$W/nc" $S/global.bld &
MAD2_GAME_DIR=$R "$ML" --root "$ROOT" --raw --extract "$W/rt" $S/global.bld &
MAD2_GAME_DIR=$D "$ML" --root "$ROOT" --raw --extract "$W/dm" $S/global.bld $S/title_Demo.bld $S/Waterhole_Demo.bld $S/ConvoyChase_Demo.bld &
wait
python3 -I "$HERE/build_hybrid_global.py" "$W/dm/global.level.bld" "$W/nc/global.level.bld" "$W/out/global.level.bld"
python3 -I "$HERE/merge_global_paks.py" "$W/dm" "$W/rt" "$W/nc" "$W/out"
python3 -I "$HERE/remap_demo_keys_any.py" "$W/dm/global.level.bld" "$W/out/global.level.bld" "$W/out" "$W"/dm/{title,Waterhole,ConvoyChase}_Demo.level.bld
MAD2_GAME_DIR=$R "$ML" --root "$ROOT" --make-demo-pack "$W/out" "$D"
