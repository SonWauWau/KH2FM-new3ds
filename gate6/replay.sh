#!/bin/bash
# replays inputs on the PC. usage: replay.sh REC LAST_PICTURE   (GFX="from to", DUMP="pictures", LIVE=... go through; -> build/steer/replay.txt)
cd ~/kh2-3ds; D=build/steer/card_$$; mkdir -p $D; KEYS=gate4/steer.keys REPLAY=$1 CARD=$PWD/$D ${BIN:-build/gate4/kh2pc} -n $2 -v > ${OUT:-build/steer/replay.txt} 2>&1; echo "exit $?"; find $D -type f -delete; rmdir $D 2>/dev/null
