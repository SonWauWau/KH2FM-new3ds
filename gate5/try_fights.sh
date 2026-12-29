#!/bin/bash
# tries room changes on the PC: try_fights.sh "SEEDS" "world room entrance map btl evt" ... -> did it go on to the end, step times on the PC, how much Roxas moved
cd ~/kh2-3ds; seeds=$1; shift; mkdir -p build/gate5/try; n=0
for w in "$@"; do for s in $seeds; do k=$(echo "$w" | tr ' ' '_')_$s; D=build/gate5/try/$k; rm -rf $D; mkdir -p $D/card
 ( python3 gate5/fight_keys.py $s 22600 28000 > $D/keys; WARP="22420 $w" TIMES=$D/pictures.txt STAT=1 PEEK="341708+70:3" CARD=$PWD/$D/card KEYS=$D/keys timeout 300 build/gate4fast/kh2pc -n 28000 > $D/out.txt 2>&1 ) & n=$((n+1)); [ $((n % 10)) = 0 ] && wait; done; done; wait 2>/dev/null
for w in "$@"; do for s in $seeds; do k=$(echo "$w" | tr ' ' '_')_$s; D=build/gate5/try/$k; echo "$w, seed $s: $(grep -q 'end of this run' $D/out.txt && echo ok || echo "STOP $(grep -o 'picture [0-9]*, 341' $D/out.txt | tail -1)"), places $(sed -n '/warp to/,$p' $D/out.txt | grep -c 341708:); $(python3 gate5/steps.py 22800 28000 5200 $D/pictures.txt 2>&1 | tail -1)"; done; done
