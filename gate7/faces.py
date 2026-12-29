"""the portraits of everybody who can be in the party (obj/P_*.a.fm, part "face") for the lower screen -> build/game/romfs/faces.bin. Contains game pictures: never share them
File: "KHF1", count, then for each: name (20 bytes, as in the game's list of objects), who (12 bytes, for people), 4 bytes: how many faces (1 or 3: well, hurt, weak), then for each face SIZE x SIZE x 2 bytes: red green blue alpha, 4 bits each; columns, each from bottom to top, as the lower screen lies in memory"""
import sys, os, struct, re, numpy as np
sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate3')]; import kh2fs as K
SIZE = 46; OUT = os.path.expanduser('~/kh2-3ds/build/game/')
def imgd(b):
    """a picture of the game: RGBA (alpha 0x80 = 1 -> 255)"""
    pix, npix, pal, npal = struct.unpack_from('<4I', b, 8); 
    w, h = struct.unpack_from('<HH', b, 0x1C); kind = struct.unpack_from('<H', b, 0x26)[0]; swz = b[0x3C]; bpp = 8 if kind == 0x13 else 4 if kind == 0x14 else 32
    return w, h, bpp, swz, b[pix:pix + npix], b[pal:pal + npal]
def unswizzle8(d, w, h):
    y, x = np.mgrid[0:h, 0:w]; at = (y & ~15)*w + (x & ~15)*2 + ((((y & ~3) >> 1) + (y & 1)) & 7)*w*2 + (((x + (((y + 2) >> 2) & 1)*4)*4) & 31) + ((y >> 1) & 1) + ((x >> 2) & 2); return np.frombuffer(d, 'u1')[at]
def picture(b):
    w, h, bpp, swz, d, p = imgd(b); p = np.frombuffer(p, 'u1').reshape(-1, 4).copy()
    if bpp == 8:
        i = np.arange(256); i = (i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1); p = p[i]; q = unswizzle8(d, w, h) if swz & 4 else np.frombuffer(d, 'u1')[:w*h].reshape(h, w)
    elif bpp == 4: q = np.frombuffer(d, 'u1'); q = np.stack([q & 15, q >> 4], 1).reshape(-1)[:w*h].reshape(h, w)
    else: raise ValueError(bpp)
    o = p[q].astype('f4'); o[..., 3] = np.minimum(255, o[..., 3]*255/128); return o.astype('u1')
def all_faces():
    for n in sorted(K.names()):
        if re.fullmatch(r'obj/P_\w+\.a\.fm', n):
            for t, k, x in K.bar(K.read(n)):
                if t == 24 and k == 'face': yield n[4:-5], x
                if t == 25 and k == 'face': yield n[4:-5] + '#', x

WHO = {'P_EX1': 'Sora', 'P_EX02': 'Donald', 'P_EX03': 'Goofy', 'P_AL000': 'Aladdin', 'P_AL01': 'Dschinni', 'P_BB': 'Biest', 'P_CA': 'Jack', 'P_EH': 'Riku', 'P_EX11': 'Roxas', 'P_EX2': 'Micky', 'P_HE': 'Auron', 'P_LK0': 'Simba', 'P_LK10': 'Sora', 'P_LK02': 'Donald', 'P_LK03': 'Goofy', 'P_LK1': 'Sora', 'P_LM1': 'Sora', 'P_LM02': 'Donald', 'P_LM03': 'Goofy', 'P_LM2': 'Donald', 'P_LM3': 'Goofy', 'P_MU000': 'Mulan', 'P_MU010': 'Ping', 'P_NM': 'Jack', 'P_TR': 'Tron', 'P_WI02': 'Donald', 'P_WI03': 'Goofy', 'P_PO': 'Sora', 'P_EX33': 'Peter Pan', 'P_EX34': 'Sora', 'P_EX35': 'Chicken Little'}
def who(n): k = [w for w in WHO if n.startswith(w)]; return WHO[max(k, key=len)] if k else ''
def islands(m, n):
    """the three faces beside each other: the widest gaps are between them"""
    on = np.nonzero(m)[0]; a = [[on[0], on[0]]]
    for i in on[1:]:
        if i == a[-1][1] + 1: a[-1][1] = i
        else: a.append([i, i])
    big = [q for q in a if q[1] - q[0] > 12]; a = big if len(big) >= n else a      # single points beside the faces
    while len(a) > n: g = [a[i+1][0] - a[i][1] for i in range(len(a) - 1)]; i = g.index(min(g)); a[i][1] = a[i+1][1]; del a[i+1]
    return a
def fit(a, size):
    """premultiplied, whole picture into size x size, middle of the lower edge"""
    m = a[..., 3] > 30; xs, ys = np.nonzero(m.any(0))[0], np.nonzero(m.any(1))[0]; a = a[ys[0]:ys[-1]+1, xs[0]:xs[-1]+1].astype('f8'); a[..., :3] *= a[..., 3:]/255; h, w = a.shape[:2]; k = min(size/w, size/h, 1.25); o = np.zeros((size, size, 4)); N = 6
    W, H = w*k, h*k; X0, Y0 = (size - W)/2, size - H; q = (np.arange(size*N) + .5)/N; sx, sy = (q - X0)/k, (q - Y0)/k
    def line(t, n): i = np.floor(t - .5).astype(int); f = t - .5 - i; ok = (t >= 0) & (t < n); return np.clip(i, 0, n-1), np.clip(i+1, 0, n-1), f, ok
    x0, x1, fx, okx = line(sx, w); y0, y1, fy, oky = line(sy, h); r = a[y0]*(1-fy)[:, None, None] + a[y1]*fy[:, None, None]; r = r[:, x0]*(1-fx)[None, :, None] + r[:, x1]*fx[None, :, None]; r *= (oky[:, None] & okx[None])[..., None]; o = r.reshape(size, N, size, N, 4).mean((1, 3)); al = np.maximum(o[..., 3:], 1e-6); o[..., :3] = np.minimum(255, o[..., :3]*255/al); return o
if __name__ == '__main__':
    A = []
    for n, x in all_faces():
        if n.endswith('#'): continue
        im = picture(x); h, w = im.shape[:2]; m = im[..., 3] > 30
        if (w, h) == (256, 128): fs = [im[:, a:b+1] for a, b in islands(m.any(0), 3)]
        elif (w, h) == (128, 256): fs = [im[a:b+1] for a, b in islands(m.any(1), 3)]
        else: fs = [im]
        fs = [f[:int(f.shape[1]*1.12)] if len(fs) == 3 else f for f in fs]; fs = [f for f in fs if f.shape[0] > 12 and f.shape[1] > 12]; fs = fs if len(fs) == 3 else fs[:1]; A.append((n, [fit(f, SIZE) for f in fs]))
    with open(OUT + 'romfs/faces.bin', 'wb') as f:
        f.write(struct.pack('<4sI', b'KHF1', len(A)))
        for n, fs in A:
            f.write(n.encode()[:19].ljust(20, b'\0') + who(n).encode()[:11].ljust(12, b'\0') + struct.pack('<I', len(fs)))
            for a in fs: q = np.minimum(15, (a/17 + .5).astype('u2')); v = (q[..., 0] << 12 | q[..., 1] << 8 | q[..., 2] << 4 | q[..., 3]).astype('<u2'); f.write(v[::-1].T.tobytes())
    print(len(A), 'portraits,', sum(len(f) for n, f in A), 'faces,', os.path.getsize(OUT + 'romfs/faces.bin'), 'bytes;', [(n, who(n), len(f)) for n, f in A])
