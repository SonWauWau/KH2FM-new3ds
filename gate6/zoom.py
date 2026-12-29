"""zoom.py OUT.png SCREEN.bmp PC.ppm X Y [X Y ...]: 64 x 48 points around X,Y eight times larger, 3DS left, PC right"""
import sys; sys.path.insert(0, __file__.rsplit('/', 1)[0]); import png, screen, numpy as np
s = screen.bmp(sys.argv[2])[:, 40:360].astype('u1'); w, h, d = png.read(sys.argv[3]); p = np.frombuffer(d, 'u1').reshape(h, w, 3); L = []
for x, y in zip(sys.argv[4::2], sys.argv[5::2]):
    x = min(max(int(x) - 32, 0), 256); y = min(max(int(y) - 24, 0), 192); L.append(np.concatenate([np.repeat(np.repeat(a[y:y+48, x:x+64], 8, 0), 8, 1) for a in (s, p)], 1))
im = np.concatenate(L, 0); png.write(sys.argv[1], im.shape[1], im.shape[0], im.tobytes())
