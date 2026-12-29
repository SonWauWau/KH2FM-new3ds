"""sun.py RUN REFERENCE PICTURES...: the depths the app read around the sun (build/walk/run/RUN/sun_PICTURE.bin) against the depth of the PC's reference (build/steer/pic/REFERENCE/PICTURE_scene.raw), at the same points"""
import os, sys, numpy as np
R = os.path.expanduser('~/kh2-3ds/build/')
for p in map(int, sys.argv[3:]):
    w = np.fromfile(R + f'walk/run/{sys.argv[1]}/sun_{p}.bin', '<u4'); x, y, dx, dy, q = map(int, w[:5]); a = w[5:5 + dx * dy].reshape(dy, dx).astype(float)
    s = np.fromfile(R + f'steer/pic/{sys.argv[2]}/{p}_scene.raw', '<u4').reshape(2, 416, 512)[1]; r = s[np.minimum(415, np.arange(y, y + dy))][:, np.minimum(511, np.arange(x, x + dx))].astype(float); d = np.abs(a - r) / np.maximum(1, r)
    print(f'{p}: question of {q}, {dx} x {dy} at {x},{y}: app {a.min():.0f}..{a.max():.0f}, reference {r.min():.0f}..{r.max():.0f}, middle difference {100 * np.median(d):.2f} %, more than 5 %: {int((d > .05).sum())} of {d.size}; nearest to the sky in the whole picture {int(s.min())}')
