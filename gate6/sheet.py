"""several pictures in one: sheet.py OUT.png COLUMNS FILE.ppm...   (each the first 416 lines, shown 4:3, 400 wide)"""
import sys, os, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import png
def fit(a, w, h): y = ((np.arange(h) + .5) * a.shape[0] / h).astype(int); x = ((np.arange(w) + .5) * a.shape[1] / w).astype(int); return a[y][:, x]
L = []
for f in sys.argv[3:]: w, h, d = png.read(f); H = min(416, h); L.append(fit(np.frombuffer(d, 'u1')[:3*w*H].reshape(H, w, 3), 480, 360))
c = int(sys.argv[2]); 
while len(L) % c: L.append(np.zeros((360, 480, 3), 'u1'))
im = np.concatenate([np.concatenate([np.pad(x, ((0, 6), (0, 6), (0, 0)), constant_values=255) for x in L[i:i+c]], 1) for i in range(0, len(L), c)], 0); png.write(sys.argv[1], im.shape[1], im.shape[0], im.tobytes())
