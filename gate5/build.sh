#!/bin/bash
# the app of Gate 5: kh2gate5.3dsx (for Azahar) and kh2gate5.cia (for the 2DS). First gate5/pack.py. Contains game code and game files: never share it
cd ~/kh2-3ds || exit 1; . ~/wii_recomp/devkit_env.sh; B=build/gate5; RF=$PWD/$B/romfs
python3 gate5/build.py "$@" > $B/build.log 2>&1 || { grep "error\|undefined" $B/build.log | head; echo "NOT BUILT"; exit 1; }
smdhtool --create "KH2 Gate 5" "Speed of the game's own code" "YOU" $DEVKITPRO/libctru/default_icon.png $B/kh2gate5.smdh && 3dsxtool $B/kh2gate5.elf $B/kh2gate5.3dsx --smdh=$B/kh2gate5.smdh --romfs=$RF || exit 1
{ sed 's/"memtest"/"kh2gate5"/; s/CTR-P-NSMT/CTR-P-KHG5/; s/0xF4E57/0xF4E64/' ~/wii_recomp/3ds/memtest/memtest.rsf; printf '\nRomFs:\n  RootPath: "%s"\n' "$RF"; } > $B/kh2gate5.rsf
"$MAKEROM" -f cia -o $B/kh2gate5.cia -elf $B/kh2gate5.elf -rsf $B/kh2gate5.rsf -icon $B/kh2gate5.smdh -exefslogo -target t || exit 1
echo "build $(cat $B/id.txt)"; ls -l $B/kh2gate5.3dsx $B/kh2gate5.cia | awk '{print $5, $9}'; python3 ~/wii_recomp/tools/cia_sysmode.py $B/kh2gate5.cia
