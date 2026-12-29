"""shots.py OUT.png RUN PICTURE:REFERENCE...: screens of the app (build/walk/run/RUN/pic_PICTURE.bmp) next to the PC's picture (build/steer/pic/REFERENCE/PICTURE_d8.ppm) and the difference x 4, one row each"""
import sys, os, subprocess, numpy as np; sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate6')); import png, screen
R = os.path.expanduser('~/kh2-3ds/build/'); rows = []
for a in sys.argv[3:]:
    p, r = a.split(':'); full = screen.bmp(R + f'walk/run/{sys.argv[2]}/pic_{p}.bmp'); s = full[:, 40:360]; w, h, d = png.read(R + f'steer/pic/{r}/{p}_d8.ppm'); q = screen.small(np.frombuffer(d, 'u1')[:3*w*416].reshape(416, w, 3).astype(float)); m, o, n, x, y = screen.compare(s, q)
    print(f'{p}: mean {m:.2f}, more than 16: {o[0]:.2f} %, 32: {o[1]:.2f} %, 64: {o[2]:.2f} %, worst spot {n} of 256 at {x},{y}, brightness {s.mean():.1f} / {q.mean():.1f}'); rows.append(np.concatenate([s, q, np.repeat(np.clip(np.abs(s - q).max(2)*4, 0, 255)[:, :, None], 3, 2)], 1))
im = np.concatenate(rows, 0).round().clip(0, 255).astype('u1'); png.write(sys.argv[1], im.shape[1], im.shape[0], im.tobytes())
