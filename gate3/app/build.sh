#!/bin/bash
# builds kh2gate3.3dsx and kh2gate3.cia from main.cpp, the shaders and build/gate3/romfs (make_data.py makes that)
cd "$(dirname "$0")" || exit 1; . ~/wii_recomp/devkit_env.sh; B=../../build/gate3/app; mkdir -p $B; X=$DEVKITARM/bin/arm-none-eabi-; RF=$(cd ../../build/gate3/romfs && pwd); T=$DEVKITPRO/tools/bin
for s in room skin recv; do $T/picasso -o $B/$s.shbin $s.v.pica && $T/bin2s -H $B/${s}_shbin.h $B/$s.shbin > $B/$s.s && ${X}gcc -march=armv6k -mfloat-abi=hard -mtp=soft -c $B/$s.s -o $B/$s.o || exit 1; done
gcc -O1 -w -I ~/wii_recomp ../hwcheck.c ~/wii_recomp/wii_pica_vsh.c -lm -o $B/hwcheck && $B/hwcheck $B/room.shbin $B/skin.shbin $B/recv.shbin && python3 ../hwcheck.py || { echo 'the real chip would not take this'; exit 1; }
ID=$(cat main.cpp *.pica $RF/* | sha256sum | cut -c1-8); A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
${X}g++ $A -O2 -std=gnu++20 -Wall -Wno-missing-field-initializers -Wno-format-truncation -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -ffast-math -D__3DS__ $EXTRA -DBUILD_ID="\"$ID\"" -I$B -I$DEVKITPRO/libctru/include -c main.cpp -o $B/main.o || exit 1
${X}g++ -specs=3dsx.specs -g $A -Wl,--gc-sections $B/main.o $B/room.o $B/skin.o $B/recv.o -L$DEVKITPRO/libctru/lib -lcitro3d -lctru -lm -o $B/kh2gate3.elf || exit 1
smdhtool --create "KH2 Gate 3" "Drawing test: KH2 rooms and characters" "YOU" $DEVKITPRO/libctru/default_icon.png $B/kh2gate3.smdh && 3dsxtool $B/kh2gate3.elf $B/kh2gate3.3dsx --smdh=$B/kh2gate3.smdh --romfs=$RF || exit 1
{ sed 's/"memtest"/"kh2gate3"/; s/CTR-P-NSMT/CTR-P-KHG3/; s/0xF4E57/0xF4E63/' ~/wii_recomp/3ds/memtest/memtest.rsf; printf '\nRomFs:\n  RootPath: "%s"\n' "$RF"; } > $B/kh2gate3.rsf
"$MAKEROM" -f cia -o $B/kh2gate3.cia -elf $B/kh2gate3.elf -rsf $B/kh2gate3.rsf -icon $B/kh2gate3.smdh -exefslogo -target t || exit 1
echo "build $ID"; ls -l $B/kh2gate3.3dsx $B/kh2gate3.cia | awk '{print $5, $9}'; python3 ~/wii_recomp/tools/cia_sysmode.py $B/kh2gate3.cia
