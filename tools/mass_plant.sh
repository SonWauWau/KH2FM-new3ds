#!/bin/bash
# plants one fault in each of thousands of functions (tools/mass_test.py, PLANT) and lists the ones the test did not notice. mass_plant.sh [number] [seeds]
cd ~/kh2-3ds; PLANT=${1:-1} python3 -I tools/mass_test.py ${2:-60} > build/plant.log 2>&1; tail -4 build/plant.log
python3 -I - <<'P'
import re,os,collections
R=os.path.expanduser('~/kh2-3ds'); pl={l.split()[0]:l.rstrip() for l in open(R+'/build/mass/planted.txt')}
hit={l.split()[0] for l in open(R+'/build/plant.log') if ' seed ' in l}; ran={l.split()[0] for l in open(R+'/build/mass/ran.txt') if l.split()[1]=='hit'}
left=[l for a,l in pl.items() if a in ran and a not in hit]; k=collections.Counter(re.sub(r'\(.*','',l.split()[1]) for l in left); al=collections.Counter(re.sub(r'\(.*','',l.split()[1]) for a,l in pl.items() if a in ran)
print(len(pl),'planted,',sum(a in ran for a in pl),'changed something,',len(left),'not noticed;',{x:f'{k[x]} of {al[x]}' for x in al}); open(R+'/build/survived.txt','w').write('\n'.join(left)+'\n')
P
