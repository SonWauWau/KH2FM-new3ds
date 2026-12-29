#!/bin/bash
# compares the game's functions one by one with the emulator Play!. [MOD=ovl_shop] func.sh [seeds]
cd ~/kh2-3ds; B=build/play; export MOD=${MOD:-main}; [ "$(cat build/mass/mod 2>/dev/null)" = $MOD ] || { python3 -I tools/mass_test.py 1 > $B/mass.log 2>&1; echo $MOD > build/mass/mod; }      # makes build/mass, which has PS2Recomp's text
python3 -I gate4/play/traps.py || exit 1; mkdir -p $B/orig; rm -f $B/orig/*.cpp; for f in build/mass/o*.cpp; do sed "1s|.*|#include \"mass_orig.h\"\n${PLAYBUG:+#define LIKE_PLAY\n}#include \"exact.h\"|" $f > $B/orig/$(basename $f); done; touch gate4/play/CMakeLists.txt; cmake -S gate4/play -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release > $B/cmake.log 2>&1 && ninja -C $B kh2func > $B/func_build.log 2>&1 || { grep -m12 "rror" $B/cmake.log $B/func_build.log | cut -c1-250; echo "NOT BUILT"; exit 1; }
$B/kh2func ${1:-20} > $B/func_$MOD.txt; tail -2 $B/func_$MOD.txt
