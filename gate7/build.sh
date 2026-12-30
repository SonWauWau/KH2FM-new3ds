#!/bin/bash
# The whole game -> build/game/kh2.cia (program only; the disc and the models go on the SD card, gate7/card.sh). First FAST=1 python3 gate4/build.py. Contains game code: never share it
cd ~/kh2-3ds || exit 1; export DEVKITPRO="${DEVKITPRO:-$HOME/devkitpro}" DEVKITARM="${DEVKITPRO:-$HOME/devkitpro}/devkitARM"; export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH" MAKEROM="${MAKEROM:-$(command -v makerom || echo "$HOME/ctrtools/makerom-v0.19.0/makerom")}"; B=build/game; RF=$PWD/$B/romfs; X=$DEVKITARM/bin/arm-none-eabi-; T=$DEVKITPRO/tools/bin; A="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"; mkdir -p $B
mkdir -p $RF/ovl; cp assets/SLPM_666.75 $RF/; for o in assets/ovl/*.x; do head -c 64 $o > $RF/ovl/$(basename $o); done; cp build/snd/ssl.img build/snd/echo.bin $RF/ || exit 1; rm -f $RF/start.pcm; [ ! -f banner/start.pcm ] || cp banner/start.pcm $RF/
python3 gate7/panel.py > /dev/null && python3 gate7/faces.py > /dev/null || { echo 'no pictures for the lower screen'; exit 1; }
S=gate7/sh; L="list bone soft shade flat mirror mirrorsoft lit litsoft glow"      # the order of the numbers in stage.cpp
mkdir -p $B/sh; for s in $L; do $T/picasso -o $B/sh/$s.shbin $S/$s.v.pica || exit 1; done; $T/picasso -o $B/all.shbin $(for s in $L; do echo $S/$s.v.pica; done) && $T/bin2s -H $B/all_shbin.h $B/all.shbin > $B/all.s && ${X}gcc -march=armv6k -mfloat-abi=hard -mtp=soft -c $B/all.s -o $B/all.o || exit 1
[ ! -x build/gate3/app/hwcheck ] || build/gate3/app/hwcheck $(for s in $L; do echo $B/sh/$s.shbin; done) || { echo 'the real chip would not take this'; exit 1; }
python3 gate5/build.py > $B/build.log 2>&1 || { grep "error\|undefined" $B/build.log | head; echo "NOT BUILT"; exit 1; }
python3 gate7/order.py || exit 1      # the most used functions side by side
ID=$(cat $B/order.ld build/gate5/id.txt gate6/*.h gate7/*.cpp gate7/*.h gate7/sh/*.pica $B/all.shbin $RF/*.* | sha256sum | cut -c1-8); echo -n $ID > $B/id.txt; I="-I$B -I$DEVKITPRO/libctru/include"; F="$A -O2 -std=gnu++20 -Wall -Wno-misleading-indentation -Wno-missing-field-initializers -Wno-format-truncation -fno-exceptions -fno-rtti -ffunction-sections -mword-relocations -D__3DS__"
${X}g++ $F -DBUILD_ID="\"$ID\"" $I -c gate7/game.cpp -o $B/host.o || exit 1
${X}g++ $F $EXTRA $I -c gate7/stage.cpp -o $B/stage.o || exit 1
${X}g++ $F $I -c gate7/audio.cpp -o $B/audio.o || exit 1
O=$(sed -n 's/^build .*kh2gate5.elf: ln //p' build/gate5/build.ninja | sed "s#[^ ]*/build/gate5/host.o#$PWD/$B/host.o#"); case "$O" in *$B/host.o*) ;; *) echo "no list of parts"; exit 1;; esac
${X}g++ -specs=3dsx.specs -g $A -Wl,-Map,$B/kh2game.map -Wl,--section-ordering-file=$PWD/$B/order.ld $O $B/stage.o $B/audio.o $B/all.o -L$DEVKITPRO/libctru/lib -lcitro3d -lctru -lm -o $B/kh2game.elf || exit 1
# the 3DS starts an app at its first byte, whatever the file says: another function there = undefined instruction at once (build d88cd43c)
[ "$(${X}nm $B/kh2game.elf | grep ' T _start$' | cut -d' ' -f1)" = 00100000 ] || { echo 'NOT BUILT: the start of the app is not at its beginning'; exit 1; }
smdhtool --create "Kingdom Hearts II" "Final Mix, from your own disc" "fan project" $([ -f banner/icon.png ] && echo banner/icon.png || echo $DEVKITPRO/libctru/default_icon.png) $B/kh2game.smdh || exit 1      # banner/: icon and 3D picture for the home menu, only if they are there (not in the public repo)
# MaxCpu 0xD0: at most 80 % of core 1, and bit 7 = the mode in short turns ("multi"); without that bit the kernel uses the mode Luma calls half broken
# IORegisterMapping: the memory of the sound chip. Without it ndspInit crashes on the 2DS (build 8cfa154d); the emulator does not notice
sed "s#@ROMFS@#$RF#" gate7/kh2game.rsf > $B/kh2game.rsf
"$MAKEROM" -f cia -o $B/kh2game.cia -elf $B/kh2game.elf -rsf $B/kh2game.rsf -icon $B/kh2game.smdh $([ -f banner/kh2.bnr ] && echo -banner banner/kh2.bnr) -exefslogo -target t || exit 1
echo "build $ID"; ls -l $B/kh2game.cia | awk '{print $5, $9}'; python3 tools/cia_sysmode.py $B/kh2game.cia
python3 gate7/rights.py $B/kh2game.cia || { echo "NOT GOOD FOR THE 2DS"; exit 1; }
