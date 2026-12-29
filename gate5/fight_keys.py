#!/usr/bin/env python3
"""Buttons for Scene B: after the walk (gate4/walk.keys) Roxas moves about and strikes. fight_keys.py SEED FROM TO"""
import random, sys, os
r = random.Random(int(sys.argv[1])); p, end = int(sys.argv[2]), int(sys.argv[3])
sys.stdout.write(''.join(l for l in open(os.path.expanduser('~/kh2-3ds/gate4/walk.keys')) if len(l.split()) == 5))
while p < end:
    lx, ly = r.choice([(128, 0), (128, 0), (0, 128), (255, 128), (30, 30), (225, 30), (128, 255), (128, 128)])
    b = r.choice([0x2000, 0x2000, 0x2000, 0x2000, 0x2000, 0x4000, 0x1000]); n = r.randrange(6, 26); print(p, f'{b:04x}', lx, ly, 6); print(p + 6, '0000', lx, ly, n); p += 6 + n
