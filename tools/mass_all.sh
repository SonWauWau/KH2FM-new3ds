#!/bin/bash
# the wide test over the main program and all overlays. mass_all.sh [seeds]: at least 200, some faults only show with that many
cd ~/kh2-3ds; bad=0
for m in ${MODS:-main ovl_gumibattle ovl_gumimenu ovl_movie ovl_shop ovl_title}; do
  MOD=$m python3 -I tools/mass_test.py ${1:-200} > build/mass_$m.log 2>&1 || bad=1
  echo "$m: $(grep -o '[0-9]* of them ran through at least once' build/mass_$m.log), $(grep 'differences' build/mass_$m.log || echo 'DID NOT FINISH')"; grep 'seed\|FAILED\|not translated' build/mass_$m.log | head -4 | cut -c1-170
done; [ $bad = 0 ] && echo ALL CLEAN || echo NOT CLEAN
