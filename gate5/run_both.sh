#!/bin/bash
# installs build/gate5both/kh2both.cia in our Azahar copy and runs it there as the 2DS would. Then: result, bad memory accesses in the log, pictures. Stops only the Azahar it started
T=/mnt/c/Users/YOU/kh2_test; U=$T/azahar/user; S=$U/sdmc/kh2both; R=$S/result.txt; cp ~/kh2-3ds/build/${OUT:-gate5both}/kh2both.cia $T/kh2both.cia; mkdir -p $U/sdmc/kh2gate3; find "$U/sdmc/Nintendo 3DS" -path "*0f4e6500*" -name "*.app" -delete
run() { printf '(Start-Process -PassThru "C:\\Users\\YOU\\kh2_test\\azahar\\azahar.exe" -ArgumentList %s).Id\n' "$1" > $T/run6.ps1; powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'C:\Users\YOU\kh2_test\run6.ps1' | tr -d '\r'; }
end() { powershell.exe -NoProfile -Command "Stop-Process -Id $1 -Force"; }
ID=$(run "'-i','C:\\Users\\YOU\\kh2_test\\kh2both.cia'"); n=0; o=-1; for i in $(seq 1 60); do sleep 2; A=$(find "$U/sdmc/Nintendo 3DS" -path "*0f4e6500*" -name "*.app"); n=$([ -n "$A" ] && stat -c %s "$A" || echo 0); [ $n -gt 0 ] && [ $n = $o ] && break; o=$n; done; end $ID
rm -f $R $S/steps.bin $U/sdmc/kh2gate3/pic_both_*.bmp $U/log/*.txt; ID=$(run "'\"$(wslpath -w "$A")\"'"); for i in $(seq 1 ${LIMIT:-290}); do sleep 2; grep -q '^Finished\|^NOT VALID\|STOPPED' $R 2>/dev/null && break; done; sleep 5; end $ID; cat $R
k=$(cat $U/log/*.txt | grep -ci 'unmapped\|invalid mem\|unhandled'); echo "bad memory accesses in the log: $k"; echo "longest line: $(awk '{ if (length > m) m = length } END { print m }' $R) (lower screen: 40)"; ls -l $S/steps.bin $U/sdmc/kh2gate3/pic_both_*.bmp | awk '{print $5, $9}'; [ $k = 0 ] && grep -q '^Finished\.' $R
