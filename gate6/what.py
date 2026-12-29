"""what does a recorded picture consist of? what.py GFX PICTURE: every transfer with the programs it starts, its kinds of data and its direct packets"""
import sys, os, collections; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gfx, vif
def run(l):      # joins equal neighbours
    o = []
    for x in l:
        if o and o[-1][0] == x: o[-1][1] += 1
        else: o.append([x, 1])
    return ' '.join(a if n == 1 else f'{a}*{n}' for a, n in o)
for t in gfx.load(sys.argv[1]):
    if t['picture'] != int(sys.argv[2]): continue
    n = sum(len(p[2]) for p in t['pieces']); print(f"== channel {t['ch']} control {t['chcr']:x} tag {t['tadr']:x}: {len(t['pieces'])} pieces, {n} bytes")
    if t['ch'] == 1:
        c = [x for x in vif.commands(t)]; print('   ', run([x[0] + (f'({x[1]:x})' if x[0] in ('MSCAL', 'MSCALF', 'MSCNT', 'DIRECT', 'DIRECTHL', 'MPG', 'BASE', 'OFFSET', 'ITOP') else '') for x in c if x[0] not in ('NOP', 'UNPACK', 'STCYCL')])[:int(sys.argv[3]) if len(sys.argv) > 3 else 1500])
