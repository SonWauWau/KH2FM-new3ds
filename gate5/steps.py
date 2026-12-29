#!/usr/bin/env python3
"""PC time of the steps from build/gate4/pictures.txt (or FILE), for every N pictures. steps.py FROM TO N [FILE]"""
import sys, os
a, b, n = map(int, sys.argv[1:4]); P = [int(l.split()[1]) / 1e6 for l in open(sys.argv[4] if len(sys.argv) > 4 else os.path.expanduser('~/kh2-3ds/build/gate4/pictures.txt'))]
P = [0] + P
for x in range(a, min(b, len(P) - 1), n):
    q = sorted(P[i] + P[i + 1] for i in range(x, min(x + n, b, len(P)) - 1, 2)); print(f'{x}: middle {q[len(q)//2]:.2f}, 95 % {q[len(q)*95//100]:.2f}, worst {q[-1]:.2f}')
