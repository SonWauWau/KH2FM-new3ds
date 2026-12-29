#!/bin/bash
# measuring only: puts a build with other flags in the place of "nocheck", runs it in Azahar. usage: exp.sh "flags" [file for GM_FAST]. Never copy its app anywhere
cd ~/kh2-3ds/gate2 || exit 1; . ~/wii_recomp/devkit_env.sh; S=../build/gate2; B=../build/exp; P=../external/PS2Recomp; X=$DEVKITARM/bin/arm-none-eabi-; mkdir -p $B; cp $S/a*_*.o $S/*.inc $S/*.tab $S/kh2gate2.smdh $B/
A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"; O="${OPT:--O2 -fno-tree-pre -finline-functions --param max-inline-insns-auto=30}"
F="-std=c++20 -w $A -D__3DS__ -fno-strict-aliasing -mword-relocations -ffunction-sections -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables -DBUILD_ID=\"exp\" -I$B/../shim -I$HOME/XenonRecomp/thirdparty/simde -I. -I$B -I$P/ps2xRuntime/include -I$P/ps2xIOP/include -I$P/ps2xRuntime/src/lib/Kernel -I$DEVKITPRO/libctru/include"
M="-fno-math-errno -fno-trapping-math -frounding-math"; n=lean_nochk
${X}g++ $F $O $M -DGM_FAST="\"${2:-lean33fast.inc}\"" $1 -DVAR=$n -DVARNAME="\"$n\"" -c lean.cpp -o $B/a_$n.o && ${X}ld -r --force-group-allocation $B/a_$n.o -o $B/al_$n.o && ${X}objcopy --keep-global-symbol=$n $B/al_$n.o || exit 1
${X}g++ -specs=3dsx.specs -g $A -Wl,--gc-sections $B/al_*.o $B/a_native.o $B/a_ext.o $B/a_main.o $B/a_evict.o $B/a_keep.o -L$DEVKITPRO/libctru/lib -lctru -lm -o $B/exp.elf && 3dsxtool $B/exp.elf $B/kh2gate2.3dsx --smdh=$B/kh2gate2.smdh >/dev/null || exit 1
cd ..; tools/azahar_test.sh build/exp/kh2gate2.3dsx kh2gate2/result.txt > build/exp/az.txt; echo "[$1] $(grep -E '^nocheck' build/exp/az.txt) $(grep -c WRONG build/exp/az.txt) wrong"
sed -n '/^hot/,/^cold/p' build/exp/az.txt | awk 'NF==8 && $2+0>0{printf "%s %.0f/%.0f=%.2f  ", $1,$8,$2,$8/$2} END{print ""}'
