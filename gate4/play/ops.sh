#!/bin/bash
# every form of instruction the game uses, in the emulator Play! and in my description of the processor. ops.sh [runs per instruction]
cd ~/kh2-3ds; B=build/play; python3 -I - <<'P'
import re, os, glob, collections, random
R = os.path.expanduser('~/kh2-3ds/'); T = collections.defaultdict(set); rnd = random.Random(3)
for m in ('main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title'):
    for f in glob.glob(f'{R}generated/{m}/*_0x*.cpp'):
        if 'gap_00367080' in f: continue
        for w, k, r in re.findall(r'^\s*// 0x\w+: (0x\w+)  (\S+)(.*)$', open(f).read(), re.M):
            if k in ('.word', 'c1'): z = re.search(r'# (\S+) ', r); k = z[1] if z else k
            T[k].add(int(w, 16))
with open(R + 'build/play/ops.txt', 'w') as o:
    for k in sorted(T): v = sorted(T[k]); rnd.shuffle(v); o.write(''.join(f'{k} {w:x}\n' for w in v[:60]))
print(len(T), 'forms')
P
touch gate4/play/CMakeLists.txt; cmake -S gate4/play -B $B > $B/cmake.log 2>&1; ninja -C $B kh2ops > $B/ops_build.log 2>&1 || { grep -m8 "rror" $B/ops_build.log | cut -c1-250; echo NOT BUILT; exit 1; }
$B/kh2ops $B/ops.txt ${1:-300}
