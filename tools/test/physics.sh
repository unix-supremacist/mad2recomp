#!/bin/bash
# physics.sh LEVEL SECS "KEYS" FPS...: the same scripted keys at several frame rates (0 = no limit), all at once; position traces in $T (default /dev/shm/mad2-phys)
#   GD= OV= SAVES= like run_game.sh; EX="VAR=1 ..." more settings. Then: python3 tools/test/physics.py FPS...
L=$1; S=$2; K=$3; shift 3; R=$(cd "$(dirname "$0")/../.." && pwd); T=${T:-/dev/shm/mad2-phys}; mkdir -p "$T"
for f in "$@"; do ( env AT= OUT="$T/runs" KEYS="$K" SIZE=${SIZE:-480x270} QUALITY=0 MAD2_POSTRACE="$T/$f.txt" $EX MAD2_FPS_LIMIT=$f MAD2_NOVSYNC=1 "$R/tools/test/run_game.sh" "$f" "$L" "$S" > /dev/null
  echo "$f fps: $(wc -l < "$T/$f.txt") frames" ) & done; wait
