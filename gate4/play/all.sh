#!/bin/bash
# the comparison with the emulator over the main program and all overlays. all.sh [seeds]. What it cannot count as equal is explained in GATES.md. PLAYBUG: the emulator's own mistake in pmfhl.sh is allowed for
cd ~/kh2-3ds; for m in ${MODS:-ovl_gumibattle ovl_gumimenu ovl_movie ovl_shop ovl_title main}; do echo "== $m"; PLAYBUG=1 MOD=$m gate4/play/func.sh ${1:-60} | tail -2; grep -v "^FAR\|^CMP\|^BAD\|beyond the PC\|functions," build/play/func_$m.txt | cut -c1-150 | head -12; done
