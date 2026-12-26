#!/bin/bash
# LVDIR=.. OV=.. OUT=.. [L="kingofny beach"] first_game_tour.sh: all areas of the levels, 5 s each, three games at once; pictures with sheet.py OUT.png DIR...
i=0; for l in ${L:-kingofny street escape mutiny beach lemurs jungle coming coming2 banquet rescue battle}; do i=$((i+1))
MAD2_MAD1TOUR=5 bash "$(dirname "$0")/first_game_level.sh" t_$l $l 42 620,920,1220,1520,1820,2120 & [ $((i%3)) = 0 ] && wait; done; wait
