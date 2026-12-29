#!/bin/bash
# builds what changed and starts the game on the PC. usage: run.sh PICTURES [-v] (KEYS=file with "picture buttons lx ly length" per line)
cd ~/kh2-3ds; rm -f build/gate4/out.txt; python3 gate4/build.py > build/gate4_build.log 2>&1 || { grep "error\|undefined" build/gate4_build.log | head -20; exit 1; }
timeout ${T:-400} build/gate4/kh2pc -n "$@" > build/gate4/out.txt 2>&1; echo "exit $?, $(wc -l < build/gate4/out.txt) lines"
