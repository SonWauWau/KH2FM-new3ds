#!/bin/bash
# installs build/walk/kh2walk.cia in our Azahar copy and runs a recorded walk in it. usage: run.sh REC LAST_PICTURE ["PICTURES to photograph"]    (RUN=name of the result folder, REC=- : no recording, MOVIE=file.ctm: through the emulator's controller)
# Stops only the Azahar it started. Results -> build/walk/run
cd ~/kh2-3ds; B=build/walk; T=/mnt/c/Users/YOU/kh2_test; U=$T/azahar/user; S=$U/sdmc/kh2walk; R=$S/result.txt; mkdir -p $S $B/run
run() { printf '(Start-Process -PassThru "C:\\Users\\YOU\\kh2_test\\azahar\\azahar.exe" -ArgumentList %s).Id\n' "$1" > $T/run8.ps1; powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'C:\Users\YOU\kh2_test\run8.ps1' | tr -d '\r'; }
end() { powershell.exe -NoProfile -Command "Stop-Process -Id $1 -Force"; }
if ! cmp -s $B/kh2walk.cia $T/kh2walk.cia; then cp $B/kh2walk.cia $T/kh2walk.cia; [ -d "$U/sdmc/Nintendo 3DS" ] && find "$U/sdmc/Nintendo 3DS" -path "*0f4e6700*" -name "*.app" -delete
  ID=$(run "'-i','C:\\Users\\YOU\\kh2_test\\kh2walk.cia'"); n=0; o=-1; for i in $(seq 1 60); do sleep 2; A=$(find "$U/sdmc/Nintendo 3DS" -path "*0f4e6700*" -name "*.app"); n=$([ -n "$A" ] && stat -c %s "$A" || echo 0); [ $n -gt 0 ] && [ $n = $o ] && break; o=$n; done; end $ID; [ $n -gt 0 ] || { echo "NOT INSTALLED"; exit 1; }; fi
A=$(find "$U/sdmc/Nintendo 3DS" -path "*0f4e6700*" -name "*.app"); rm -f $R $S/ram_end.bin $S/steps.bin $S/play.bin $S/sun.bin $S/test.bin $S/*.bmp $S/cmd_*.bin $S/flat_*.bin $S/sun_*.bin $U/log/*.txt; [ "$1" = - ] || cp $1 $S/test.bin; echo $2 > $S/test_end.txt; echo $3 > $S/shots.txt; rm -f $S/sixty.txt; [ -n "$SIXTY" ] && echo $SIXTY > $S/sixty.txt
if [ -n "$MOVIE" ]; then cp $MOVIE $T/walk.ctm; ID=$(run "'-p','C:\\Users\\YOU\\kh2_test\\walk.ctm','\"$(wslpath -w "$A")\"'"); else ID=$(run "'\"$(wslpath -w "$A")\"'"); fi; echo "Azahar $ID"
for i in $(seq 1 ${LIMIT:-270}); do sleep 2; grep -q '^Finished\|^NOT VALID\|STOPPED' $R 2>/dev/null && break; done; sleep 4; end $ID; cat $R; bad=0
k=$(cat $U/log/*.txt | grep -ci 'unmapped\|invalid mem\|unhandled'); echo "bad memory accesses in the log: $k"; [ $k = 0 ] || { grep -hi 'unmapped\|invalid mem\|unhandled' $U/log/*.txt | cut -c1-160 | head -5; bad=1; }; echo "longest line: $(awk '{ if (length > m) m = length } END { print m }' $R)"
for f in $S/cmd_*.bin; do [ -f $f ] || continue; echo "$(basename $f): $(python3 gate3/cmdcheck.py $f | sed -n '1p;$p' | tr '\n' ' ')"; python3 gate3/cmdcheck.py $f > /dev/null || bad=1; done; D=$B/run/${RUN:-last}; mkdir -p $D; cp $S/*.bmp $S/flat_*.bin $S/sun_*.bin $S/ram_end.bin $S/steps.bin $S/play.bin $S/sun.bin $R $D/ 2>/dev/null; ls $D | tr '\n' ' '; echo
grep -q '^Finished\.' $R || bad=1; [ $bad = 0 ] && echo "RAN TO THE END, nothing against the rules of the chip" || echo "NOT GOOD"; exit $bad
