"""screen.py OUT.png SCREEN.bmp PC.ppm: the 3DS screen (400 x 240, the picture is the middle 320) against the PC's picture of the same step (320 x 240 with SMALL=1; 512 x 416 is made smaller by averaging). Prints how much differs and the best shift"""
import sys, struct, numpy as np; sys.path.insert(0, __file__.rsplit('/', 1)[0]); import png
def bmp(f): b = open(f, 'rb').read(); w, h = struct.unpack_from('<ii', b, 18); r = (3*w + 3) & ~3; return np.frombuffer(b, 'u1', r*h, 54).reshape(h, r)[::-1, :3*w].reshape(h, w, 3)[:, :, ::-1].astype(float)
def small(a, W=320, H=240):
    def ax(a, n, k):      # exact average over the area of every new point
        m = a.shape[k]; c = np.concatenate([np.zeros_like(np.take(a, [0], k)), np.cumsum(a, k)], k); e = np.arange(n + 1)*m/n; i = np.minimum(e.astype(int), m - 1); s = [1]*3; s[k] = -1; v = np.take(c, i, k) + (e - i).reshape(s)*np.take(a, i, k); return np.diff(v, axis=k)*n/m
    return ax(ax(a, H, 0), W, 1)
def compare(s, p):
    d = np.abs(s - p).max(2); g = (d > 32).astype(float); c = np.cumsum(np.cumsum(np.pad(g, ((1, 0), (1, 0))), 0), 1); w = c[16:, 16:] - c[:-16, 16:] - c[16:, :-16] + c[:-16, :-16]; y, x = np.unravel_index(w.argmax(), w.shape); return np.abs(s - p).mean(), [(d > k).mean()*100 for k in (16, 32, 64)], int(w.max()), int(x), int(y)
if __name__ == '__main__':
    full = bmp(sys.argv[2]); s = full[:, 40:360]; w, h, d = png.read(sys.argv[3]); p = np.frombuffer(d, 'u1').reshape(h, w, 3).astype(float) if (w, h) == (320, 240) else small(np.frombuffer(d, 'u1')[:3*w*416].reshape(416, w, 3).astype(float)); m, q, n, x, y = compare(s, p)
    sh = {(a, b): np.abs(s[8+b:232+b, 8+a:312+a] - p[8:232, 8:312]).mean() for a in range(-2, 3) for b in range(-2, 3)}; best = min(sh, key=sh.get)
    print(f'mean difference {m:.2f} | more than 16: {q[0]:.2f} %  32: {q[1]:.2f} %  64: {q[2]:.2f} % | worst 16 x 16 spot {n} of 256 points at {x},{y} | best shift {best} | brightness {s.mean():.1f} / {p.mean():.1f} | bars black: {full[:, :40].max() == 0 and full[:, 360:].max() == 0}')
    im = np.concatenate([s, p, np.repeat(np.clip(np.abs(s - p).max(2)*4, 0, 255)[:, :, None], 3, 2)], 1).round().clip(0, 255).astype('u1'); png.write(sys.argv[1], im.shape[1], im.shape[0], im.tobytes())
