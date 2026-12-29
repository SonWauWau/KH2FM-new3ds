#!/bin/bash
# Tram Common, steered -> build/walk/kh2walk.cia. First FAST=1 python3 gate4/build.py; build.sh [-q: keep the packed files]. Contains game code and game files: never share it
cd ~/kh2-3ds || exit 1; . ~/wii_recomp/devkit_env.sh; B=build/walk; RF=$PWD/$B/romfs; X=$DEVKITARM/bin/arm-none-eabi-; T=$DEVKITPRO/tools/bin; A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"; mkdir -p $B
[ "$1" = -q ] || python3 gate6/walk/pack.py || exit 1
S=gate6/walk/sh; L="list bone soft shade flat"      # the order of the numbers in stage.cpp
mkdir -p $B/sh; for s in $L; do $T/picasso -o $B/sh/$s.shbin $S/$s.v.pica || exit 1; done; $T/picasso -o $B/all.shbin $(for s in $L; do echo $S/$s.v.pica; done) && $T/bin2s -H $B/all_shbin.h $B/all.shbin > $B/all.s && ${X}gcc -march=armv6k -mfloat-abi=hard -mtp=soft -c $B/all.s -o $B/all.o || exit 1
build/gate3/app/hwcheck $(for s in $L; do echo $B/sh/$s.shbin; done) && python3 gate6/hwcheck6.py $RF/m || { echo 'the real chip would not take this'; exit 1; }
python3 gate5/build.py > $B/build.log 2>&1 || { grep "error\|undefined" $B/build.log | head; echo "NOT BUILT"; exit 1; }
ID=$(cat build/gate5/id.txt gate6/*.h gate6/walk/*.cpp gate6/walk/*.h gate6/walk/sh/*.pica $B/all.shbin $RF/*.* $RF/m/* | sha256sum | cut -c1-8); echo -n $ID > $B/id.txt; I="-Igate6/app -I$B -I$DEVKITPRO/libctru/include"; F="$A -O2 -std=gnu++20 -Wall -Wno-misleading-indentation -Wno-missing-field-initializers -Wno-format-truncation -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -D__3DS__"
${X}g++ $F -DBUILD_ID="\"$ID\"" $I -c gate6/walk/walk.cpp -o $B/host.o || exit 1
${X}g++ $F $EXTRA $I -c gate6/walk/stage.cpp -o $B/stage.o || exit 1
O=$(sed -n 's/^build .*kh2gate5.elf: ln //p' build/gate5/build.ninja | sed "s#[^ ]*/build/gate5/host.o#$PWD/$B/host.o#"); case "$O" in *$B/host.o*) ;; *) echo "no list of parts"; exit 1;; esac
${X}g++ -specs=3dsx.specs -g $A -Wl,-Map,$B/kh2walk.map $O $B/stage.o $B/all.o -L$DEVKITPRO/libctru/lib -lcitro3d -lctru -lm -o $B/kh2walk.elf || exit 1
smdhtool --create "KH2 walk" "Tram Common, steered by you" "YOU" $DEVKITPRO/libctru/default_icon.png $B/kh2walk.smdh || exit 1
{ sed 's/"memtest"/"kh2walk"/; s/CTR-P-NSMT/CTR-P-KHG8/; s/0xF4E57/0xF4E67/' ~/wii_recomp/3ds/memtest/memtest.rsf; printf '\nRomFs:\n  RootPath: "%s"\n' "$RF"; } > $B/kh2walk.rsf
"$MAKEROM" -f cia -o $B/kh2walk.cia -elf $B/kh2walk.elf -rsf $B/kh2walk.rsf -icon $B/kh2walk.smdh -exefslogo -target t || exit 1
echo "build $ID"; ls -l $B/kh2walk.cia | awk '{print $5, $9}'; python3 ~/wii_recomp/tools/cia_sysmode.py $B/kh2walk.cia
