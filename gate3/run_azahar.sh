#!/bin/bash
# one run in our Azahar copy, then everything the real console would not forgive: bad memory accesses in the log, recorded commands. usage: run_azahar.sh
U=/mnt/c/Users/YOU/kh2_test/azahar/user; S=$U/sdmc/kh2gate3; cd ~/kh2-3ds || exit 1; [ -n "$KEEP" ] || rm -f $S/steps.txt $S/pic_*.bmp $S/cmd*.bin; rm -f $U/log/*.txt
LIMIT=500 tools/azahar_test.sh build/gate3/app/kh2gate3.3dsx kh2gate3/result.txt > build/gate3/azahar_result.txt; bad=0
grep -q '^Finished' build/gate3/azahar_result.txt || { echo "BAD: did not finish"; bad=1; }
n=$(cat $U/log/*.txt | grep -ci 'unmapped\|invalid mem\|unhandled'); echo "bad memory accesses in the log: $n"; [ "$n" = 0 ] || { cat $U/log/*.txt | grep -i 'unmapped\|invalid mem\|unhandled' | cut -c1-160 | head -5; bad=1; }
for f in $S/cmd*.bin; do echo "$(basename $f): $(python3 gate3/cmdcheck.py $f | sed -n '1p;$p' | tr '\n' ' ')"; python3 gate3/cmdcheck.py $f > /dev/null || bad=1; done
[ $bad = 0 ] && echo "ALL GOOD for the real chip, as far as we know its rules" || echo "NOT GOOD"; exit $bad
