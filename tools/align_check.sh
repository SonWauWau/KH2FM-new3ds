#!/bin/bash
# PC run of all versions with an alignment detector: the 2DS crashes on some misaligned addresses, the PC and Azahar do not. Leaves build/gate2 alone. align_check.sh [seeds]
cd ~/kh2-3ds; mkdir -p build/align; cp build/gate2/*.inc build/gate2/*.tab build/align/
sed -e 's#B=../build/gate2#B=../build/align#' -e 's#-std=c++20 -O2#-std=c++20 -O1 -fsanitize=alignment#' -e 's#g++ -o \$B/pc_test#g++ -fsanitize=alignment -o $B/pc_test#' -e 's#cd "$(dirname "$0")"#cd ~/kh2-3ds/gate2#' gate2/build_pc.sh > build/align/run.sh
LIMIT=500 ORIGFLAGS=-DFIX_FTOI sh build/align/run.sh ${1:-100} > build/align/out.txt 2> build/align/err.txt || { tail -3 build/align/err.txt; exit 1; }
tail -1 build/align/out.txt; echo "misaligned: $(grep -c 'misaligned address' build/align/err.txt)"
