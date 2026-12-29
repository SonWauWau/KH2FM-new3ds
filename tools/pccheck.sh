#!/bin/bash
# generates the test code and runs the PC check. usage: pccheck.sh [seeds] [seconds]
cd ~/kh2-3ds; python3 -I gate2/gen.py && LIMIT=${2:-200} ORIGFLAGS=-DFIX_FTOI gate2/build_pc.sh ${1:-100} > build/gate2/pc.log 2>&1; echo "exit $?"
grep -E 'error|rror:' build/gate2/pc.log | cut -c1-260 | head -12; tail -${LINES_:-14} build/gate2/pc.log | cut -c1-200 | grep -v '^ *[|0-9]* *|'
