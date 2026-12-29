#!/bin/bash
# mass_show.sh ADDR: PS2Recomp's text of a function and ours, side by side as two blocks, plus what mass_test.py said about it
cd ~/kh2-3ds; grep "^$1 seed" build/mass.log | cut -c1-200
f=$(ls generated/main/*0x$1.cpp); n=$(basename $f .cpp); wc -l $f
echo "--- PS2Recomp"; grep -v "^ *//\|^#\|^$\|ctx->pc\|checkpoint" $f | grep -n "" | sed -n "2,${2:-70}p" | cut -c1-210
echo "--- lean ${V:=f}"; python3 -I -c "
import glob,re,sys
for f in glob.glob('build/mass/$V*.cpp'):
    m=re.search(r'\n(\w+ $n\([^;\n]*\)\n\{.*?\n\})\n\n',open(f).read()+'\n\n',re.S)
    if m: print('\n'.join(l[:230] for l in m[1].split('\n')[:${2:-70}])); break
"
