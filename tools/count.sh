#!/bin/bash
# builds the app, runs it in Azahar and prints the counts against native. SEEDS=5 for a quick one
cd ~/kh2-3ds; set -o pipefail; gate2/build_3ds.sh > build/gate2/build.log 2>&1 || { tail -5 build/gate2/build.log | cut -c1-300; echo 'NOT BUILT, NOT COUNTED'; exit 1; }; cat build/gate2/build.log | grep -i 'error\|lean_fast\|lean_size\|failed\|^build'|cut -c1-300; tools/azahar_test.sh build/gate2/kh2gate2.3dsx kh2gate2/result.txt > build/gate2/az.txt; grep -E 'WRONG|equal|^lean|^nocheck' build/gate2/az.txt
sed -n '/^hot/,/^cold/p' build/gate2/az.txt | awk 'NF==8 && $2+0>0{printf "%s %.0f/%.0f=%.2f  ", $1,$6,$2,$6/$2} END{print ""}'
