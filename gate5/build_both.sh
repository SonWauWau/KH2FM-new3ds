#!/bin/bash
# the app of Gate 5, second part: the game's code and the drawing of Gate 3 side by side -> build/gate5both/kh2both.cia. First gate5/build.sh and gate3/app/build.sh. Contains game code and game files: never share it
cd ~/kh2-3ds || exit 1; . ~/wii_recomp/devkit_env.sh; B=build/${OUT:-gate5both}; G=build/gate3/app; RF=$PWD/$B/romfs; X=$DEVKITARM/bin/arm-none-eabi-; A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"; mkdir -p $B/romfs
if [ "$1" != -q ]; then ROMFS=$B/romfs python3 gate5/pack.py gate5/scenes.keys 26850 "2000 9000 18390 22410 22790 26810" gate5/scenes.warp || exit 1
cp build/gate3/romfs/{tt07,hud,P_EX100,P_EX020,P_EX030,M_EX990,M_EX420,M_EX710,M_EX020,M_EX520,M_EX010}.pk $RF/ || exit 1
python3 - <<P || exit 1
# the draw calls Gate 3 had on the 2DS, once around at the six places
import array; a = array.array('H', open('results/gate3_2ds_f267cd6e_frames.bin', 'rb').read()); d = array.array('H', (a[4*i + 3] for i in range(1440))); assert all(a[4*i] == (i // 240 << 8 | i % 240) for i in range(1440)) and d == array.array('H', (a[4*i + 3] for i in range(1440, 2880)))
open('$B/romfs/draws.bin', 'wb').write(d.tobytes())
P
fi
$G/hwcheck $G/room.shbin $G/skin.shbin $G/recv.shbin && python3 gate3/hwcheck.py || { echo 'the real chip would not take this'; exit 1; }
python3 gate5/build.py > $B/build.log 2>&1 || { grep "error\|undefined" $B/build.log | head; echo "NOT BUILT"; exit 1; }
ID=$(cat build/gate5/id.txt gate5/*.cpp gate5/*.h gate3/app/main.cpp $G/*.shbin $RF/*.* | sha256sum | cut -c1-8); echo -n $ID > $B/id.txt
${X}g++ $A -O2 -std=gnu++20 -Wall -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -D__3DS__ -DDRAW -DBUILD_ID="\"$ID\"" -Igate5 -I$DEVKITPRO/libctru/include -c gate5/host.cpp -o $B/host.o || exit 1
${X}g++ $A -O2 -std=gnu++20 -Wall -Wno-missing-field-initializers -Wno-format-truncation -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -ffast-math -D__3DS__ $EXTRA -DBUILD_ID="\"$ID\"" -I$G -Igate5 -I$DEVKITPRO/libctru/include -c gate5/draw.cpp -o $B/draw.o || exit 1
O=$(sed -n 's/^build .*kh2gate5.elf: ln //p' build/gate5/build.ninja | sed "s#[^ ]*/build/gate5/host.o#$PWD/$B/host.o#"); case "$O" in *$B/host.o*) ;; *) echo "no list of parts"; exit 1;; esac
${X}g++ -specs=3dsx.specs -g $A -Wl,-Map,$B/kh2both.map $O $B/draw.o $G/room.o $G/skin.o $G/recv.o -L$DEVKITPRO/libctru/lib -lcitro3d -lctru -lm -o $B/kh2both.elf || exit 1
smdhtool --create "KH2 Gate 5 both" "The game's code and the drawing side by side" "YOU" $DEVKITPRO/libctru/default_icon.png $B/kh2both.smdh || exit 1
{ sed 's/"memtest"/"kh2both"/; s/CTR-P-NSMT/CTR-P-KHG6/; s/0xF4E57/0xF4E65/' ~/wii_recomp/3ds/memtest/memtest.rsf; printf '\nRomFs:\n  RootPath: "%s"\n' "$RF"; } > $B/kh2both.rsf
"$MAKEROM" -f cia -o $B/kh2both.cia -elf $B/kh2both.elf -rsf $B/kh2both.rsf -icon $B/kh2both.smdh -exefslogo -target t || exit 1
echo "build $ID"; ls -l $B/kh2both.cia | awk '{print $5, $9}'; python3 ~/wii_recomp/tools/cia_sysmode.py $B/kh2both.cia
