#!/bin/bash
# many_starts.sh OUTDIR ROUNDS PARALLEL SECS [LEVEL...]: starts levels again and again (small, silent), counts crashes and starts that got stuck.
# OV = the made-up override folder (see run_game.sh). To find races: put a pause into build/gen/MODULE/src (that is what the launcher
# compiles; the change stays until the module is translated again), see FMOD-STATUS.md, critical sections.
cd "$(dirname "$0")/../.." || exit 1
export SDL_AUDIODRIVER=dummy OUT=$1 SIZE=${SIZE:-320x180} QUALITY=0; mkdir -p "$OUT"; ulimit -c 0; R=$2 N=$3 S=$4; shift 4
L=("$@"); [ $# -gt 0 ] || L=(IslandFever penguins Morts_Adventure Waterhole Prepare2Launch RitesOfPassage)
one() {
  bash tools/test/run_game.sh "$1" "$2" "$S" > /dev/null 2>&1; l=$OUT/$1/log; p=$(grep -a -o 'PRESENT [0-9]*$' "$l" | tail -1)
  if grep -a -q CRASH "$l"; then echo "CRASH $2 $(grep -a -m1 CRASH "$l" | cut -c14-130)"; cp "$l" "$OUT/crash_$1.log"
  elif [ "${p#PRESENT }" -lt 120 ]; then echo "STUCK? $2 $p"; cp "$l" "$OUT/stuck_$1.log"; else echo ok; fi >> "$OUT/res"
}
: > "$OUT/res"
for ((r = 0; r < R; r++)); do for ((k = 0; k < N; k++)); do one b$k "${L[$(((r + k) % ${#L[@]}))]}" & done; wait; done
sort "$OUT/res" | uniq -c
