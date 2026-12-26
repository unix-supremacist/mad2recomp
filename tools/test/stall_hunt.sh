#!/bin/bash
# Boot a level again and again (10 s each) and keep all thread stacks of any boot whose loading stops. usage: OUT=dir OV=.. stall_hunt.sh LEVEL BOOTS [PARALLEL]
R=$(cd "$(dirname "$0")/../.." && pwd); export OUT=${OUT:-/dev/shm/mad2-test} STALL_LEVEL=$1
one(){ n=hunt_$1; O=$OUT/$n; mkdir -p "$O"; : > "$O/log"
    bash "$R/tools/test/run_game.sh" $n $STALL_LEVEL 12 > "$O/res" & B=$!; sleep 10
    if ! grep -aq "PRESENT [1-9][0-9][0-9]$" "$O/log" || ! grep -aqE "streaming .*: (90|100)%" "$O/log"; then
        G=$(pgrep -f "mad2-retail" | while read p; do tr '\0' '\n' < /proc/$p/environ 2>/dev/null | grep -qx "MAD2_OVERRIDE_DIR=$O/ov" && echo $p; done | tail -1)
        [ -n "$G" ] && timeout 25 gdb -p $G -batch -ex "thread apply all bt 14" > "$O/stall.txt" 2>&1; echo "boot $1 STALLED: $(grep -a 'streaming' "$O/log" | tail -1) -> $O/stall.txt"
    fi; wait $B; }
export -f one; export R; seq 1 $2 | xargs -P${3:-3} -I{} bash -c 'one {}'; echo "$2 boots done"
