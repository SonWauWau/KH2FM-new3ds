#!/bin/bash
# the first room on the 3DS -> build/gate6room/kh2room.cia. First FAST=1 python3 gate4/build.py and gate6/pack6.py. build.sh [-q: keep the packed files]. Contains game code and game files: never share it
cd ~/kh2-3ds || exit 1; . ~/wii_recomp/devkit_env.sh; B=build/${OUT:-gate6room}; RF=$PWD/$B/romfs; X=$DEVKITARM/bin/arm-none-eabi-; T=$DEVKITPRO/tools/bin; A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"; mkdir -p $B/romfs
if [ "$1" != -q ]; then
  ROMFS=$B/romfs LIVE="17600 22400" LISTS=$PWD/$B/lists.bin python3 gate5/pack.py gate4/walk.keys 22410 "2000 9000 18390 22406" || exit 1; mkdir -p $RF/m; cp $B/lists.bin $RF/ || exit 1; cp build/gate6/models.txt build/gate6/*.k6 $RF/m/ || exit 1
  grep "^LIVE" build/gate5/pc.txt; echo "17922 18500 21060 21460 21860 22060 22260 22400" > $RF/shots.txt
fi
for s in list bone; do $T/picasso -o $B/$s.shbin gate6/app/$s.v.pica && $T/bin2s -H $B/${s}_shbin.h $B/$s.shbin > $B/$s.s && ${X}gcc -march=armv6k -mfloat-abi=hard -mtp=soft -c $B/$s.s -o $B/$s.o || exit 1; done
build/gate3/app/hwcheck $B/list.shbin $B/bone.shbin && python3 gate6/hwcheck6.py $RF/m || { echo 'the real chip would not take this'; exit 1; }
python3 gate5/build.py > $B/build.log 2>&1 || { grep "error\|undefined" $B/build.log | head; echo "NOT BUILT"; exit 1; }
ID=$(cat build/gate5/id.txt gate6/lists.h gate6/app/*.cpp gate6/app/*.h $B/*.shbin $RF/*.* $RF/m/* | sha256sum | cut -c1-8); echo -n $ID > $B/id.txt; I="-Igate6/app -I$B -I$DEVKITPRO/libctru/include"; F="$A -O2 -std=gnu++20 -Wall -Wno-misleading-indentation -Wno-missing-field-initializers -Wno-format-truncation -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -D__3DS__"
${X}g++ $F -DBUILD_ID="\"$ID\"" $I -c gate6/app/host.cpp -o $B/host.o || exit 1
${X}g++ $F $EXTRA $I -c gate6/app/room.cpp -o $B/room.o || exit 1
O=$(sed -n 's/^build .*kh2gate5.elf: ln //p' build/gate5/build.ninja | sed "s#[^ ]*/build/gate5/host.o#$PWD/$B/host.o#"); case "$O" in *$B/host.o*) ;; *) echo "no list of parts"; exit 1;; esac
${X}g++ -specs=3dsx.specs -g $A -Wl,-Map,$B/kh2room.map $O $B/room.o $B/list.o $B/bone.o -L$DEVKITPRO/libctru/lib -lcitro3d -lctru -lm -o $B/kh2room.elf || exit 1
smdhtool --create "KH2 first room" "The game's own drawing, one room" "YOU" $DEVKITPRO/libctru/default_icon.png $B/kh2room.smdh || exit 1
{ sed 's/"memtest"/"kh2room"/; s/CTR-P-NSMT/CTR-P-KHG7/; s/0xF4E57/0xF4E66/' ~/wii_recomp/3ds/memtest/memtest.rsf; printf '\nRomFs:\n  RootPath: "%s"\n' "$RF"; } > $B/kh2room.rsf
"$MAKEROM" -f cia -o $B/kh2room.cia -elf $B/kh2room.elf -rsf $B/kh2room.rsf -icon $B/kh2room.smdh -exefslogo -target t || exit 1
echo "build $ID"; ls -l $B/kh2room.cia | awk '{print $5, $9}'; python3 ~/wii_recomp/tools/cia_sysmode.py $B/kh2room.cia
