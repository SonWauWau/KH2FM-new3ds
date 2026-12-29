"""Every instruction the game uses, with one place for each distinct pattern of registers. ops.py -> build/ops.json and a list"""
import re, glob, os, json, collections
R = os.path.expanduser('~/kh2-3ds/'); C = collections.Counter(); P = {}
for m in ('main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title'):
    for f in glob.glob(f'{R}generated/{m}/*_0x*.cpp'):
        if 'gap_00367080' in f: continue
        for l in open(f):
            q = re.match(r'\s*// (0x\w+): (0x\w+)  (\S+)\s*(.*?)(\(Delay Slot\))?$', l)
            if q: C[q[3]] += 1; P.setdefault(q[3], []).append((m, os.path.basename(f), q[1], q[2], q[4].strip()))
json.dump({k: v[:400] for k, v in P.items()}, open(R + 'build/ops.json', 'w'))
B = collections.Counter(); [B.update({k.split('.')[0] if k[0] == 'v' else k: n}) for k, n in C.items()]
print(len(C), 'forms,', len(B), 'instructions'); print(' '.join(f'{k}:{n}' for k, n in B.most_common()))
