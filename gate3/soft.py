"""a plain software renderer, only to look at converted data on the PC"""
import numpy as np
def look(eye, at, up): f = at - eye; f = f/np.linalg.norm(f); r = np.cross(f, up); r /= np.linalg.norm(r); u = np.cross(r, f); return np.stack([r, u, -f]), eye
def draw(tris, imgs, eye, at, up, w=480, h=288, fov=0.9, near=20., bg=(40, 60, 90), stats=None):
    R, e = look(np.array(eye, float), np.array(at, float), np.array(up, float)); s = h/2/np.tan(fov/2); col = np.zeros((h, w, 3)); col[:] = bg; zb = np.full((h, w), 1e30); n = 0
    for kd, pas, t, uvx, P, U, C, dbl in sorted(tris, key=lambda q: (q[0] != 1, q[1])):
        im = imgs[t][0]; H, W = im.shape[:2]; ru, rv = imgs[t][1:3]; V = ((P - (e if kd != 1 else 0)) @ R.T).astype(float)
        for tr in range(len(V)):
            v = V[tr]; z = -v[:, 2]
            if z.min() < near:
                if z.max() < near: continue
                # cut at the near plane
                poly = []; 
                for a in range(3):
                    b = (a+1) % 3; A = (v[a], U[tr, a], C[tr, a]); B_ = (v[b], U[tr, b], C[tr, b])
                    if z[a] >= near: poly.append(A)
                    if (z[a] >= near) != (z[b] >= near): k = (near - z[a])/(z[b] - z[a]); poly.append(tuple(A[i] + (B_[i] - A[i])*k for i in range(3)))
                fan = [(poly[0], poly[i], poly[i+1]) for i in range(1, len(poly) - 1)]
            else: fan = [tuple((v[i], U[tr, i], C[tr, i]) for i in range(3))]
            for f in fan:
                p = np.array([q[0] for q in f]); z_ = -p[:, 2]; x = w/2 + s*p[:, 0]/z_; y = h/2 - s*p[:, 1]/z_; ar = (x[1]-x[0])*(y[2]-y[0]) - (x[2]-x[0])*(y[1]-y[0])
                if abs(ar) < 1e-6 or (not dbl and ar > 0): continue
                x0, x1, y0, y1 = max(int(x.min()), 0), min(int(x.max()) + 2, w), max(int(y.min()), 0), min(int(y.max()) + 2, h)
                if x0 >= x1 or y0 >= y1: continue
                n += 1; yy, xx = np.mgrid[y0:y1, x0:x1]; yy = yy + .5; xx = xx + .5; a = ((x[1]-xx)*(y[2]-yy) - (x[2]-xx)*(y[1]-yy))/ar; b = ((x[2]-xx)*(y[0]-yy) - (x[0]-xx)*(y[2]-yy))/ar; c = 1 - a - b; m = (a >= 0) & (b >= 0) & (c >= 0)
                if not m.any(): continue
                iz = a/z_[0] + b/z_[1] + c/z_[2]; zz = 1/np.where(m, iz, 1); m &= zz < zb[y0:y1, x0:x1]
                if not m.any(): continue
                q = [(a*f[0][i][k]/z_[0] + b*f[1][i][k]/z_[1] + c*f[2][i][k]/z_[2])*zz for i, k in ((1, 0), (1, 1), (2, 0), (2, 1), (2, 2), (2, 3))]; u = q[0]*uvx[0] + uvx[2]; vv = q[1]*uvx[1] + uvx[3]
                iu = np.floor(u*W).astype(int); iv = np.floor(vv*H).astype(int); iu = iu % W if ru else np.clip(iu, 0, W-1); iv = iv % H if rv else np.clip(iv, 0, H-1); tx = im[iv, iu].astype(float); al = tx[..., 3]/255*np.clip(q[5]/128, 0, 1); rgb = np.clip(tx[..., :3]*np.stack(q[2:5], -1)/128, 0, 255)
                if pas == 1: m &= tx[..., 3] > 64
                d = col[y0:y1, x0:x1]
                if pas < 2: d[m] = rgb[m]; zb[y0:y1, x0:x1][m] = zz[m]
                elif pas == 2: d[m] = (rgb*al[..., None] + d*(1-al[..., None]))[m]
                elif pas == 3: d[m] = np.minimum(rgb*al[..., None] + d, 255)[m]
                else: d[m] = np.maximum(d - rgb*al[..., None], 0)[m]
    if stats is not None: stats['drawn'] = n
    return col.astype('u1')
