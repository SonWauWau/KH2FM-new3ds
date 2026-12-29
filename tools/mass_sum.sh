#!/bin/bash
# what the last mass_test.py found, by kind, with the smallest functions of each kind
cd ~/kh2-3ds; grep -v seed build/mass.log | cut -c1-400
python3 -I - <<'P'
import re,glob,os,collections
R=os.path.expanduser('~/kh2-3ds'); size={int(p.rsplit('_0x',1)[1][:-4],16):os.path.getsize(p) for p in glob.glob(R+'/generated/main/*_0x*.cpp')}
k=collections.defaultdict(dict)
for l in open(R+'/build/mass.log'):
    m=re.match(r'(\w+) seed \d+: ([\w ]+): (.*)',l)
    if m:
        t=re.sub(r'\b[0-9a-f]{6,16}\b','X',m[3]); t=re.sub(r'(register|memory) \w+',r'\1',t); k[m[2]+' '+t[:22]].setdefault(int(m[1],16),l.strip()[:150])
for t,v in sorted(k.items(),key=lambda x:-len(x[1])): print(len(v),t,[f'{a:x}:{size[a]}' for a in sorted(v,key=size.get)[:8]])
P
