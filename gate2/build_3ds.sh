#!/bin/bash
# builds kh2gate2.3dsx and kh2gate2.cia (needs build_pc.sh to pass first; takes the expected results from it)
cd "$(dirname "$0")" || exit 1; . ~/wii_recomp/devkit_env.sh; B=../build/gate2; P=../external/PS2Recomp; X=$DEVKITARM/bin/arm-none-eabi-
LIMIT=300 ORIGFLAGS=-DFIX_FTOI ./build_pc.sh ${SEEDS:-100} > $B/pc.txt || { tail -5 $B/pc.txt; echo "PC check failed"; exit 1; }
python3 - $B/pc.txt $B/pcsums.inc <<'P' || exit 1
import re, sys
s = re.findall(r'(\w+)=([0-9a-f]{8})', open(sys.argv[1]).read()); assert len(s) == 20
open(sys.argv[2], 'w').write('static const uint32_t pcsum[] = {' + ', '.join('0x' + x for _, x in s) + '};\n')
P
ID=$(cat *.cpp *.h *.s $B/lean33.inc $B/lean33fast.inc | sha256sum | cut -c1-8)
A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
F="-std=c++20 -w $A -D__3DS__ -fno-strict-aliasing -mword-relocations -ffunction-sections -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables -DBUILD_ID=\"$ID\" -I$B/../shim -I$HOME/XenonRecomp/thirdparty/simde -I. -I$B -I$P/ps2xRuntime/include -I$P/ps2xIOP/include -I$P/ps2xRuntime/src/lib/Kernel -I$DEVKITPRO/libctru/include"
v(){ ${X}g++ $F $3 -DVAR=$1 -DVARNAME="\"$1\"" -c $2 -o $B/a_$1.o && ${X}ld -r --force-group-allocation $B/a_$1.o -o $B/al_$1.o && ${X}objcopy --keep-global-symbol=$1 $B/al_$1.o || exit 1
  echo "$1 $(${X}nm -S $B/a_$1.o | awk '$4~/_0x[0-9a-f]+/{s+=strtonum("0x"$2);n++} END{print s, "bytes for", n, "functions"}')"; }   # code of the test functions alone
v orig_Os orig.cpp -Os; v orig_O2 orig.cpp -O2
O="-O2 -fno-tree-pre -finline-functions --param max-inline-insns-auto=30"      # picked by trying 12 settings in Azahar
M="-fno-math-errno -fno-trapping-math -frounding-math"
v lean_small lean.cpp "-Os $M -DGM_LOCALS=0"; v lean_fast lean.cpp "${FASTO:-$O} $M -DGM_FAST=\"lean33fast.inc\""; v lean_size lean.cpp "${SIZEO:--Os} $M -DGM_FAST=\"lean33fast.inc\""; v lean_nochk lean.cpp "$O $M -DGM_FAST=\"lean33fast.inc\" -DGM_NOCHECK=1"
${X}g++ $F $M -O2 -c native.cpp -o $B/a_native.o && ${X}g++ $F -O2 -c ext.cpp -o $B/a_ext.o && ${X}g++ $F -O2 -c main3ds.cpp -o $B/a_main.o && ${X}gcc $A -c evict.s -o $B/a_evict.o && ${X}gcc $A -c keep.s -o $B/a_keep.o \
 && ${X}g++ -specs=3dsx.specs -g $A -Wl,--gc-sections -Wl,-Map,$B/kh2gate2.map $B/al_*.o $B/a_native.o $B/a_ext.o $B/a_main.o $B/a_evict.o $B/a_keep.o -L$DEVKITPRO/libctru/lib -lctru -lm -o $B/kh2gate2.elf || exit 1
smdhtool --create "KH2 Gate 2" "Speed test for translated code" "YOU" $DEVKITPRO/libctru/default_icon.png $B/kh2gate2.smdh && 3dsxtool $B/kh2gate2.elf $B/kh2gate2.3dsx --smdh=$B/kh2gate2.smdh || exit 1
sed 's/"memtest"/"kh2gate2"/; s/CTR-P-NSMT/CTR-P-KHG2/; s/0xF4E57/0xF4E62/' ~/wii_recomp/3ds/memtest/memtest.rsf > $B/kh2gate2.rsf
"$MAKEROM" -f cia -o $B/kh2gate2.cia -elf $B/kh2gate2.elf -rsf $B/kh2gate2.rsf -icon $B/kh2gate2.smdh -exefslogo -target t || exit 1
echo "build $ID"; ls -l $B/kh2gate2.3dsx $B/kh2gate2.cia | awk '{print $5, $9}'; python3 ~/wii_recomp/tools/cia_sysmode.py $B/kh2gate2.cia
