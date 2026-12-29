#!/bin/bash
# builds the runner around Play! into build/play. Nothing outside ~/kh2-3ds is written
B=~/kh2-3ds/build/play; mkdir -p $B; cmake -S ~/kh2-3ds/gate4/play -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release > $B/cmake.log 2>&1 && ninja -C $B kh2play > $B/build.log 2>&1 && echo built || { grep -m8 "rror" $B/cmake.log $B/build.log | cut -c1-220; echo "NOT BUILT"; exit 1; }
