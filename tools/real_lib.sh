#!/bin/bash
# PS2Recomp replaces known library functions by its own C++. For 47 that only compute (sceVu0*, sine and cosine, memory and strings, rand, 64 bit division) the game's own
# code is better: exact, testable, and part of tools/lean_sum.py's analysis. Makes it with tools/kh2fm_reallib.toml and puts it into generated/main; PS2Recomp's versions stay in generated/main_stubs
set -e; cd ~/kh2-3ds; mkdir -p generated/real generated/main_stubs; build/ps2recomp/ps2xRecomp/ps2_recomp tools/kh2fm_reallib.toml > build/real.log 2>&1
for f in $(diff -rq generated/main generated/real | awk '$2 ~ /_0x/ {print $2}'); do b=$(basename $f); grep -q ps2_stubs:: $f || { echo "$b is not a replaced function"; exit 1; }; [ -e generated/main_stubs/$b ] || cp $f generated/main_stubs/; cp generated/real/$b $f; done
ls generated/main_stubs | wc -l; rm -r generated/real
