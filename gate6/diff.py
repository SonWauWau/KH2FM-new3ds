"""diff.py OUT.png A.ppm B.ppm: both pictures and where they differ (brightness x4); prints how many points differ, and the worst small spot (so that a fault in a small figure is noticed)"""
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0]); import png, numpy as np
rd = lambda f: (lambda q: np.frombuffer(q[2], 'u1').reshape(q[1], q[0], 3)[:416].astype(int))(png.read(f)); a, b = rd(sys.argv[2]), rd(sys.argv[3]); d = np.abs(a - b).max(2)
print('points', d.size, 'mean difference %.2f' % np.abs(a - b).mean(), '| more than 8: %.2f %%  16: %.2f %%  32: %.2f %%  64: %.2f %%' % tuple((d > k).mean()*100 for k in (8, 16, 32, 64)))
g = (d > 16).astype(float); c = np.cumsum(np.cumsum(np.pad(g, ((1, 0), (1, 0))), 0), 1); s = c[24:, 24:] - c[:-24, 24:] - c[24:, :-24] + c[:-24, :-24]; y, x = np.unravel_index(s.argmax(), s.shape); print('   worst 24 x 24 spot: %d of 576 points more than 16 apart, at %d,%d' % (s.max(), x, y))
im = np.concatenate([a, b, np.repeat(np.clip(d*4, 0, 255)[:, :, None], 3, 2)], 1).astype('u1'); png.write(sys.argv[1], im.shape[1], im.shape[0], im.tobytes())
