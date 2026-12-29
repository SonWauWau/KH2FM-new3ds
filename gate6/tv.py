"""tv.py OUT.png IN.ppm [H]: a frame buffer as a television shows it: stretched to 4:3 (640x480)"""
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0]); import png, numpy as np
w, h, d = png.read(sys.argv[2]); H = int(sys.argv[3]) if len(sys.argv) > 3 else 416; a = np.frombuffer(d, 'u1')[:3*w*H].reshape(H, w, 3).astype(float); W2, H2 = 640, 480
def res(a, n, ax):
    m = a.shape[ax]; x = np.clip((np.arange(n) + .5) * m / n - .5, 0, m - 1); i = np.floor(x).astype(int); j = np.minimum(i + 1, m - 1); f = (x - i).reshape([-1 if k == ax else 1 for k in range(3)]); return np.take(a, i, ax) * (1 - f) + np.take(a, j, ax) * f
b = res(res(a, H2, 0), W2, 1).round().astype('u1'); png.write(sys.argv[1], W2, H2, b.tobytes())
