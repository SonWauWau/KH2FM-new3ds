#!/bin/bash
# translates a recorded picture. usage: trans.sh PICTURE [OUT.ppm]   (needs build/gate4/gfx.bin and build/gate4/ram_PICTURE)
cd ~/kh2-3ds; [ build/kh2trans -nt gate6/lists.h ] && [ build/kh2trans -nt gate6/trans.cpp ] || g++ -std=c++20 -O2 -Wall -Wno-misleading-indentation -o build/kh2trans gate6/trans.cpp || exit 1
build/kh2trans build/gate4/gfx.bin ${RAM:-build/gate4/ram_$1} $1 ${2:-build/gfx/trans_$1.ppm} build/gate6/*.k6
