"""tris.py REFERENCE.tri OURS.tri: does every triangle of the original program have a partner in ours at the same place, and the other way round? Only triangles that lie inside the picture and are larger than 1 point"""
import sys, numpy as np
def load(f):
    a = np.fromfile(f, '<i4').reshape(-1, 8); a = a[(a[:, 7] == 0xd8) & ((a[:, 6] < 0x2800) | (a[:, 6] >= 0x2c00))]; p = a[:, :6].reshape(-1, 3, 2)/16. - [1792, 1840]; e = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])/2; inside = ((p >= 0) & (p < [512, 416])).all((1, 2)); return p[inside & (abs(e) > 1)]
def far(a, b):
    """for every triangle of a: distance (largest corner error, in points) to the closest triangle of b"""
    cell = {}; cb = b.mean(1); [cell.setdefault((int(x)//4, int(y)//4), []).append(i) for i, (x, y) in enumerate(cb)]; out = np.full(len(a), 99.); PERM = [[0, 1, 2], [1, 2, 0], [2, 0, 1], [0, 2, 1], [2, 1, 0], [1, 0, 2]]
    for i, t in enumerate(a):
        x, y = t.mean(0); c = [k for dx in (-1, 0, 1) for dy in (-1, 0, 1) for k in cell.get((int(x)//4 + dx, int(y)//4 + dy), ())]
        if c: q = b[c]; out[i] = min(np.abs(q[:, p] - t).max((1, 2)).min() for p in PERM)
    return out
if __name__ == '__main__':
    r, o = load(sys.argv[1]), load(sys.argv[2])
    for n, a, b in (('original without a partner in ours', r, o), ('ours without a partner in the original', o, r)):
        d = far(a, b); print(f'   {n}: {(d > 2).sum()} of {len(a)}; corners at most 1/8 point apart {(d <= .125).mean()*100:.1f} %, 1/2 point {(d <= .5).mean()*100:.1f} %, 1 point {(d <= 1).mean()*100:.1f} %, 2 points {(d <= 2).mean()*100:.1f} %')
        if '-v' in sys.argv: print('     ', [(tuple(t.mean(0).round().astype(int).tolist()), round(float(e), 1)) for t, e in zip(a[d > 2], d[d > 2])][:20])
