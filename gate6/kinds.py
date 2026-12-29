"""which lists come where? kinds.py LOG..."""
import re, sys, collections
for fn in sys.argv[1:]:
    K = collections.defaultdict(lambda: [0, 0, 0, 0, 10**9, 0]); C = collections.Counter(); pos = collections.Counter(); lastp = -1; k = 0; gaps = collections.Counter(); lm = None
    for l in open(fn, errors='replace'):
        m = re.match(r'LIST (\d+) \w+: (\w+) (\d+) parts, (\d+) draws, (\d+) unknown', l)
        if m:
            p, a, pa, dr, un = int(m[1]), m[2], int(m[3]), int(m[4]), int(m[5]); k = k + 1 if p == lastp else 0; lastp = p; big = int(a, 16) > 0x1000000; q = K['main' if big else a]; q[0] += 1; q[1] += pa; q[2] += dr; q[3] += un > 0; q[4] = min(q[4], pa); q[5] = max(q[5], pa); pos['main' if big else 'other', min(k, 3)] += 1
            if big:
                if lm is not None: gaps[p - lm] += 1
                lm = p
        m = re.match(r'CHANGED (\d+) (\w+) at (\d+) by a list at (\w+)', l)
        if m: C['main' if int(m[2], 16) > 0x1000000 else 'other', 'main' if int(m[4], 16) > 0x1000000 else 'other'] += 1
    print(fn); [print(f'  list at {a}: {q[0]} times, {q[1] / q[0]:.0f} parts ({q[4]} to {q[5]}), {q[2] / q[0]:.0f} draws, {q[3]} with unknown') for a, q in sorted(K.items(), key=lambda x: -x[1][0])[:12]]; print('  place within the picture:', dict(pos)); print('  overwritten (list, by):', dict(C), ' pictures between main lists:', dict(gaps.most_common(8)))
