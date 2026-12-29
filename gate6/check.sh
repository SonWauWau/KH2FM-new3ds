#!/bin/bash
# translated pictures against the reference (software vector unit), both from the same recorded lists. usage: check.sh FOLDER PICTURE...   (gfx.bin must hold them; RAM=dump of the same room)
cd ~/kh2-3ds; D=$1; shift; for m in "$@"; do gate6/trans.sh $m > $D/$m.txt || { cat $D/$m.txt; exit 1; }; echo "$(head -1 $D/$m.txt | sed 's/ camera blocks.*states//;s/ (shadows)//')"; echo "   $(python3 gate6/diff.py $D/$m.png build/gfx/trans_$m.ppm $D/${m}_scene.ppm)"; python3 gate6/tris.py $D/${m}_scene.tri build/gfx/trans_$m.ppm.tri $V; done
