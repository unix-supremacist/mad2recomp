#!/bin/bash
# LVDIR=dir OV=override_dir OUT=dir first_game_level.sh NAME LEVEL SECS AT [KEYS] [AREA]: run one story level of the first game that is already built
# (LVDIR/LEVEL/Waterhole.bld; made by `go test -run TestStoryConvert` with MAD1_GAME, MAD2_WATERHOLE and MAD2_STORY_OUT, or by the launcher).
R=$(cd "$(dirname "$0")/../.." && pwd); : "${LVDIR:?}" "${OV:?}" "${OUT:?}"
[ -d "$OUT/$1/shots" ] && find "$OUT/$1/shots" -name '*.ppm' -delete
MAD2_MAD1MOVES=1 MAD2_TRACE_AREA=1 MAD2_MAD1AREA=$6 MAD2_MAD1LEVEL=$LVDIR/$2 OUT=$OUT OV=$OV SIZE=${SIZE:-640x360} QUALITY=${Q:-2} AT=$4 KEYS="$5" "$R/tools/test/run_game.sh" "$1" Waterhole "$3"
