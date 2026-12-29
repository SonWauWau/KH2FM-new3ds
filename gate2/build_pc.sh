#!/bin/sh
# builds and runs the PC check. usage: gate2/build_pc.sh [seeds]
# ORIGFLAGS=-DFIX_FTOI: with PS2Recomp's float to integer fault corrected, everything must agree
cd "$(dirname "$0")" || exit 1; B=../build/gate2; P=../external/PS2Recomp
F="-std=c++20 -O2 -w -g -msse4.2 -fno-strict-aliasing -frounding-math -ffp-contract=off -I. -I$B -I$P/ps2xRuntime/include -I$P/ps2xIOP/include -I$P/ps2xRuntime/src/lib/Kernel"
L(){ g++ $F $GMX -DVAR=$1 -DVARNAME='"'$1'"' -DCTXNAME=ctx_$1 -DRESNAME=res_$1 $2 -c lean.cpp -o $B/pc_$1.o; }
g++ $F -DVAR=v_orig -DVARNAME='"orig"' $ORIGFLAGS -c orig.cpp -o $B/pc_orig.o && L v_small -DGM_LOCALS=0 && L v_fast '-DGM_FAST="lean33fast.inc"' && L v_nochk '-DGM_FAST="lean33fast.inc" -DGM_NOCHECK=1' && L v_abi '-DGM_FAST="lean33poison.inc"' \
 && g++ $F -c native.cpp -o $B/pc_native.o && g++ $F -c ext.cpp -o $B/pc_ext.o && g++ $F -c pc_test.cpp -o $B/pc_test.o || exit 1
# each version keeps its own copies of shared inline functions
for v in orig v_small v_fast v_nochk v_abi; do ld -r --force-group-allocation $B/pc_$v.o -o $B/pcl_$v.o || exit 1; objcopy -w --keep-global-symbol='v_*' --keep-global-symbol='*ctx_*' --keep-global-symbol='*orig_ctx*' --keep-global-symbol='*res_v*' $B/pcl_$v.o || exit 1; done
g++ -o $B/pc_test $B/pcl_*.o $B/pc_native.o $B/pc_ext.o $B/pc_test.o && exec timeout ${LIMIT:-600} $B/pc_test "$@"
