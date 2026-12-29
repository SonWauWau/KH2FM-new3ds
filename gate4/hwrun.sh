#!/bin/bash
# finds the places in the running game that reach hardware registers through an ordinary memory access (the fast form for the 3DS would go wrong there). hwrun.sh [PICTURES]
cd ~/kh2-3ds; python3 gate4/build.py -DGM_WATCHHW > build/gate4_build.log 2>&1 || { grep -m5 error build/gate4_build.log | cut -c1-200; echo "BUILD FAILED"; exit 1; }
KEYS=${KEYS:-gate4/walk.keys} PEEK="341708+70:3" timeout 1500 build/gate4/kh2pc -n ${1:-22400} -v > build/gate4/outhw.txt 2>&1
grep "end of this run\|^STOP" build/gate4/outhw.txt; echo "$(grep -c 'ordinary access' build/gate4/outhw.txt) places"
grep "ordinary access" build/gate4/outhw.txt | awk '{print $NF,$(NF-2)}' | while read p a; do echo "$a $(addr2line -f -e build/gate4/kh2pc $p | tr '\n' ' ')"; done | sort | uniq -c
