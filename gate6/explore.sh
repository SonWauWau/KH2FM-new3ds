#!/bin/bash
# explorers through Tram Common on the PC. usage: explore.sh LAST_PICTURE SEED...   -> build/steer/SEED.txt (log), .rec (inputs), .sec (sectors), .places, .lists
cd ~/kh2-3ds; L=$1; shift
for s in "$@"; do mkdir -p build/steer/card$s; ( [ -z "$(ls build/steer/card$s)" ] || { echo "$s: card not empty"; exit 1; }
  KEYS=gate4/steer.keys EXPLORE="$s ${FROM:-18600}" GOALS=build/gate6/goals.txt REC=build/steer/$s.rec SECTORS=build/steer/$s.sec PLACES=build/steer/$s.places LIVE="17600 $((L - 6))" LISTS=build/steer/$s.lists CARD=$PWD/build/steer/card$s timeout ${T:-3000} build/gate4fast/kh2pc -n $L -v > build/steer/$s.txt 2>&1; echo "$s: exit $?, $(grep -c 'LIST ' build/steer/$s.txt) lists; $(grep '^LIVE' build/steer/$s.txt | tail -1 | cut -c1-260)"
  python3 gate6/walked.py $s ) & done; wait
