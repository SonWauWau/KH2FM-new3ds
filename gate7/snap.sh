#!/bin/bash
# what a fight of gate7/arena.py looks like at some pictures. usage: snap.sh SCRIPT OUT.png COLUMNS PICTURE...   (STRONG=.. as in the run)
cd ~/kh2-3ds; D=$(mktemp -d); cp -r build/scr/card_load $D/card; G="0 40"; for p in "${@:4}"; do G="$G $p $((p + 3))"; done; E=${!#}
KEYS=/dev/null SOUND=1 CARD=$D/card SCRIPT=$1 GFX="$G" GFXOUT=$D/g.bin build/gate4fast/kh2pc -n $((E + 20)) > $D/log.txt 2>&1; mkdir $D/s; build/play/kh2gfx $D/g.bin $D/s > /dev/null 2>&1
F=""; for p in "${@:4}"; do for k in 2 1 3 0; do f=$D/s/$((p + k))_0.ppm; [ -f $f ] && { F="$F $f"; break; }; done; done; python3 build/x_ppm.py $2 $3 $F; echo "$(echo $F | wc -w) pictures"; rm -r $D
