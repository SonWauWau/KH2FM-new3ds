"""pictures side by side: side.py OUT.png A.ppm B.ppm ... (DIFF=1 adds the difference of the first two times 4; COLS=n; CUT=x0,y0,x1,y1; ZOOM=n)"""
import sys, os, struct, zlib, numpy as np
def ppm(f): b = open(f, 'rb').read(); h = b.split(None, 4); w, k = int(h[1]), int(h[2]); return np.frombuffer(b[-3 * w * k:], 'u1').reshape(k, w, 3)[:416]
def bmp(f): b = open(f, 'rb').read(); at, = struct.unpack_from('<I', b, 10); w, h = struct.unpack_from('<ii', b, 18); row = (3 * w + 3) & ~3; return np.frombuffer(b, 'u1', row * h, at).reshape(h, row)[::-1, :3 * w].reshape(h, w, 3)[..., ::-1]
def png(f, a): h, w = a.shape[:2]; raw = b''.join(b'\0' + a[y].tobytes() for y in range(h)); c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d)); open(f, 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw, 6)) + c(b'IEND', b''))
if __name__ == '__main__':
    P = [bmp(f) if f.endswith('.bmp') else ppm(f) for f in sys.argv[2:]]
    if os.environ.get('CUT'): x0, y0, x1, y1 = map(int, os.environ['CUT'].split(',')); P = [p[y0:y1, x0:x1] for p in P]
    if os.environ.get('DIFF'): P.append(np.minimum(255, np.abs(P[0].astype(int) - P[1].astype(int)) * 4).astype('u1'))
    z = int(os.environ.get('ZOOM', 1)); P = [np.repeat(np.repeat(p, z, 0), z, 1) for p in P]; n = int(os.environ.get('COLS', 3)); h = max(p.shape[0] for p in P); w = max(p.shape[1] for p in P); F = []
    for p in P: q = np.zeros((h, w, 3), 'u1'); q[:p.shape[0], :p.shape[1]] = p; F.append(q)
    while len(F) % n: F.append(np.zeros_like(F[0]))
    png(sys.argv[1], np.concatenate([np.concatenate(F[i:i + n], 1) for i in range(0, len(F), n)], 0))
