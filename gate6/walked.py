"""did this play really go anywhere? walked.py SEED..."""
import numpy as np, os, sys
D = os.path.expanduser('~/kh2-3ds/build/steer/')
for s in sys.argv[1:]:
    if not os.path.exists(D + s + '.rec'): print(f'{s}: NOTHING RECORDED'); continue
    a = np.fromfile(D + s + '.places', dtype=[('f', '<u4'), ('p', '<f4', 3)]); r = np.fromfile(D + s + '.rec', dtype=[('f', '<u4'), ('b', '<u2'), ('s', 'u1', 4), ('z', '<u2')]); a = a[a['f'] > 18600]; b = 0
    for x in r['b']: b |= int(x)
    if len(a) < 100: print(f'{s}: DID NOT WALK ({len(a)} places)'); continue
    d = np.linalg.norm(np.diff(a['p'][:, [0, 2]], axis=0), axis=1); cells = {(int(x // 300), int(z // 300)) for x, _, z in a['p']}
    print(f"{s}: {len(a)} places, last at {a['f'][-1]}, {d[d < 300].sum():.0f} units on foot, {len(cells)} squares of 300, x {a['p'][:,0].min():.0f}..{a['p'][:,0].max():.0f} h {a['p'][:,1].min():.0f}..{a['p'][:,1].max():.0f} z {a['p'][:,2].min():.0f}..{a['p'][:,2].max():.0f}, {len(r)} inputs, buttons {b:04x}, {(d >= 300).sum()} jumps of place")
