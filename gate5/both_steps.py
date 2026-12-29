"""Second calculation of the combined result from the single times (steps.bin), apart from the app's own. usage: both_steps.py steps.bin"""
import array, sys
a = array.array('H', open(sys.argv[1], 'rb').read()); n = 2000; W = 7; assert len(a) == 2 * n * W, len(a)
ref = array.array('H', open('build/gate5both/romfs/draws.bin', 'rb').read()); number = 0; ok = 100
def p(v, q): v = sorted(v); return v[min(len(v) - 1, int(q * len(v)))]
for no, name in enumerate(('walk', 'fight')):
    s = [a[W * (no * n + k):W * (no * n + k) + W] for k in range(n)]; cols = {'game': [x[0] / 100 for x in s], 'drawing': [x[2] / 100 for x in s], 'chip': [x[3] / 100 for x in s], 'largest': [max(x[0], x[2], x[3]) / 100 for x in s]}
    print(name); [print(f'  {k:8} mean {sum(v)/n:5.1f}  95% {p(v,.95):5.1f}  99% {p(v,.99):5.1f}  worst {max(v):5.1f}') for k, v in cols.items()]
    gap = [s[k + 1][4] if k + 1 < n else 2 for k in range(n)]; files = [x[1] > 0 for x in s]; late = [k for k in range(n) if (gap[k] > 2 or s[k][6] > 3) and not files[k]]; use = n - sum(files); t = 100 * (use - len(late)) / use
    print(f'  on time {t:.1f} % ({len(late)} late, steps with file reads {sum(files)}, of these late {sum(g > 2 and f for g, f in zip(gap, files))}); gaps {dict(sorted((g, gap.count(g)) for g in set(gap)))}; ready after {dict(sorted((g, [x[6] for x in s].count(g)) for g in set(x[6] for x in s)))} refreshes; over 33.4 ms: {sum(v > 2000 / 59.83 for v in cols['largest'])}')
    print('  who made it late:', {w: sum(1 for k in late if max(cols[c][k] for c in ('game', 'drawing', 'chip')) == cols[w][k]) for w in ('game', 'drawing', 'chip')}, 'steps under 33.4 ms but late:', sum(1 for k in late if cols['largest'][k] < 33.4))
    if not no: print('  draw calls other than in Gate 3:', sum(s[k][5] != ref[k % 1440] for k in range(n)))
    number = max(number, p(cols['largest'], .95)); ok = min(ok, t)
v = 0 if number <= 28 else 1 if number <= 33.3 else 2 if number <= 40 else 3; v = min(3, v + (ok < 95)); print(f'{number:.1f} ms, {ok:.1f} % on time:', ('GO', 'GO for rooms, fights too tight', 'REWORK', 'TOO SLOW')[v])
