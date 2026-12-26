#!/bin/bash
# From the title screen with a scripted pad: OV=.. OUT=.. [REDIR=IslandFever=ConvoyChase] [AT=frames] title_keys.sh NAME SECS "ms:KEY ms:KEY ..."
# KEY: U D L R (D-pad), A, B, S (Start). The way to test Restart: a level booted directly has no "loaded level" and hangs there.
P=$(python3 - "$3" <<'P'
import sys
K = dict(U=1, D=2, L=4, R=8, A='0x1000', B='0x2000', S='0x10')
print(';'.join('%s+130=%s' % (t, K[k]) for t, k in (x.split(':') for x in sys.argv[1].split())), end='')
P
)
PADS=$P exec "$(dirname "$0")/run_game.sh" "$1" title "$2"
