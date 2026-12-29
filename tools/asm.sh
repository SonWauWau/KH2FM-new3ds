#!/bin/bash
# ARM code of a test function in the last 3DS build. usage: asm.sh ADDR [object]
~/devkitpro/devkitARM/bin/arm-none-eabi-objdump -d --no-show-raw-insn ~/kh2-3ds/build/gate2/${2:-a_lean_fast}.o | awk -v f="^[0-9a-f]+ <.*$1.*>:" '$0~f{p=1} p{print} /^$/{if(p)exit}' | cut -f1- | sed 's/<_Z[^+>]*/</; s/@ 0x.*//'
