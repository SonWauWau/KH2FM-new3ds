#!/usr/bin/env python3
"""Roxas' places in our version and in the emulator. walkcmp.py OURS EMULATOR [SHIFT]: both files hold lines "picture N, 341708: x h z" (hex floats, printed when they change).
Each stick push is compared by itself, from its own first moving picture on, because the two may answer the stick a picture or two apart."""
import re, struct, sys
SHIFT = int(sys.argv[3]) if len(sys.argv) > 3 else 42141 - 18117
f = lambda h: struct.unpack('>f', bytes.fromhex(h.zfill(8)))[0]
def read(p):
    r = {}
    for l in open(p, errors='replace'):
        m = re.search(r'picture (\d+), 341708: (\w+) (\w+) (\w+)', l)
        if m: r[int(m[1])] = tuple(f(h) for h in m.groups()[1:]) + (tuple(h.zfill(8) for h in m.groups()[1:]),)
    return r
def at(r, n): k = [q for q in r if q <= n]; return r[max(k)] if k else None
A, B = read(sys.argv[1]), read(sys.argv[2]); print(len(A), 'places in ours,', len(B), 'in the emulator')
for s in (21000, 21400, 21800, 22200):
    a = sorted(q for q in A if s <= q < s + 190); b = sorted(q - SHIFT for q in B if s <= q - SHIFT < s + 190)
    if not a or not b: print(f'push at {s}: ours {len(a)}, emulator {len(b)} moving pictures'); continue
    pa, pb = at(A, s - 1), at(B, s - 1 + SHIFT); same = 0; worst = 0
    for i in range(min(len(a), len(b))):
        x, y = A[a[i]], B[b[i] + SHIFT]; d = max(abs((x[j] - pa[j]) - (y[j] - pb[j])) for j in range(3)); worst = max(worst, d); same += x[3] == y[3]
    ea, eb = A[a[-1]], B[b[-1] + SHIFT]; dist = lambda p, q: ((p[0] - q[0]) ** 2 + (p[2] - q[2]) ** 2) ** .5
    step = lambda r, k, o: sorted(dist(r[k[i] + o], r[k[i - 1] + o]) for i in range(1, len(k)))[len(k) // 2] if len(k) > 2 else 0
    print(f'push at {s}: start {"same to the bit" if pa[3] == pb[3] else "differs by %.3f" % dist(pa, pb)}; first moving picture {a[0] - s} / {b[0] - s}; moving pictures {len(a)} / {len(b)}; '
          f'way {dist(pa, ea):.2f} / {dist(pb, eb):.2f}; usual step {step(A, a, 0):.3f} / {step(B, b, SHIFT):.3f}; same to the bit {same} of {min(len(a), len(b))}; largest difference of the way {worst:.4f}')
    print('    end ours %.3f %.3f %.3f, emulator %.3f %.3f %.3f' % (ea[:3] + eb[:3]))
