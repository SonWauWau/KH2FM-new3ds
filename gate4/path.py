"""Where the player was: from a run with PEEK="341708+70:3". path.py [OUTPUT]"""
import re, struct, sys, os
f = lambda x: struct.unpack('<f', struct.pack('<I', int(x, 16)))[0]; P = []; room = '?'; R = {}
for l in open(sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser('~/kh2-3ds/build/gate4/out.txt'), errors='replace'):
    if q := re.search(r' file (ard/\w+)\.ard', l): room = q[1]
    if q := re.match(r'\[ *([\d.]+)\] picture (\d+), 341708: (\w+) (\w+) (\w+)', l): P.append((int(q[2]), room, f(q[3]), f(q[4]), f(q[5])))
jumps = []; walk = 0
for a, b in zip(P, P[1:]):
    d = ((a[2] - b[2]) ** 2 + (a[4] - b[4]) ** 2) ** .5
    if b[0] - a[0] <= 2 and 0 < d < 60: walk += b[0] - a[0]
    if d >= 60: jumps.append((b[0], round(d)))
for p, r, x, y, z in P: q = R.setdefault(r, [9e9, -9e9, 9e9, -9e9, 9e9, -9e9, 0]); q[0] = min(q[0], x); q[1] = max(q[1], x); q[2] = min(q[2], y); q[3] = max(q[3], y); q[4] = min(q[4], z); q[5] = max(q[5], z); q[6] += 1
for r, q in R.items(): print(f'{r}: x {q[0]:.0f}..{q[1]:.0f}, height {q[2]:.0f}..{q[3]:.0f}, z {q[4]:.0f}..{q[5]:.0f}, {q[6]} pictures with a new place')
print(f'moving in {walk} pictures (= {walk / 59.94:.0f} s); put somewhere else {len(jumps)} times:', jumps[:12])
