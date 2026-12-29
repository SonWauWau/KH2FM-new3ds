#!/bin/bash
# random play with several seeds at once. many.sh LAST_PICTURE SEED...   each run: build/gate4/many/SEED.{keys,txt}; a run is good if it ends with "end of this run"
cd ~/kh2-3ds; mkdir -p build/gate4/many; n=$1; shift; cp build/${B:-gate4}/kh2pc build/gate4/many/kh2pc      # B=gate4fast: the form for the 3DS
for s in "$@"; do ( D=build/gate4/many; python3 gate4/random_play.py $s $n > $D/$s.keys; rm -rf $D/card$s; mkdir $D/card$s
  PEEK="341708+70:3" CARD=$PWD/$D/card$s KEYS=$D/$s.keys timeout ${T:-1500} $D/kh2pc -n $n -v > $D/$s.txt 2>&1; echo "seed $s: exit $?, $(grep -c 'end of this run' $D/$s.txt) finished, last $(grep -o '^\[ *[0-9.]*\]' $D/$s.txt | tail -1), $(grep ' file ' $D/$s.txt | sed 's/.* file //' | sort -u | wc -l) files; $(grep -B1 -m1 '^STOP' $D/$s.txt | head -1 | cut -c1-150)" ) & done; wait
