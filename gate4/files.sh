#!/bin/bash
# the files the last run loaded (first time each), without animations, voices and sounds. files.sh [SECOND from which on]
sed 's/^\[ *//; s/\]//' ~/kh2-3ds/build/gate4/out.txt | grep " file \|35db10\|movie left\|overlay" | awk -v f=${1:-0} '$1+0>=f+0 && !s[$2 $3 $4 $5 $6 $7]++' | grep -v "\.anb\|\.vag\|se/\|voice/" | cut -c1-100
