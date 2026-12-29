#!/bin/bash
# a run in the emulator and its sound against the exact sound of the PC (build/snd/ux.wav). usage: listen.sh NAME LAST [PICTURES]
cd ~/kh2-3ds; S=/mnt/c/Users/YOU/kh2_test/azahar/user/sdmc/kh2; KEYS=gate4/steer.keys SAVE=empty LIMIT=$(($2 / 60 + 60)) RUN=$1 gate7/run.sh build/steer/308.rec $2 "${3:-9000}" > build/x_$1.txt 2>&1; grep "Finished\|STOPPED\|RAN\|NOT GOOD\|on time\|sound:\|waited" build/x_$1.txt; D=build/game/run/$1; cp $S/heap.txt $D/; mv $S/sound.raw $D/
awk 'NR%8==3' $D/heap.txt | sed 's/heap.*for each/each/' | cut -c1-230; python3 build/x_wave.py $D/sound.raw build/snd/ux.wav
