#!/bin/bash
# shapes and pixels of the main picture for some pictures of our game. usage: counts.sh "from to [from to ...]" LAST -> lines "picture shapes pixels"
cd ~/kh2-3ds; GFX="0 40 $1" KEYS=${KEYS:-gate4/walk.keys} gate4/run.sh $2 > /dev/null; mkdir -p build/gfx/cmp; build/play/kh2gfx build/gate4/gfx.bin build/gfx/cmp | sed -n 's/^picture \([0-9]*\): frame buffer d8 width 512 format 0: \([0-9]*\) primitives, \([0-9]*\) pixels/\1 \2 \3/p' | awk '$1+0>40'
