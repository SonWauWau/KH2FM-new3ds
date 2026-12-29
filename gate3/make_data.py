"""builds everything the 3DS viewer shows, from the owner's own disc: build/gate3/romfs/*.pk"""
import conv, chars, kh2fs as K, kh2geo as G, kh2tex as T, kh2anim as A, numpy as np, struct, os, sys, json, pickle, glob
from multiprocessing import Pool
R = conv.O + 'romfs/'; os.makedirs(R, exist_ok=True)
ROOMS = ['tt07', 'tt08', 'hb09', 'hb27', 'al05']; NANG = 240; NPL = 40
CH = {'P_EX100': (0, 7), 'P_EX020': (0, 4), 'P_EX030': (0, 4), 'M_EX020': (0, 3), 'M_EX990': (0, 1), 'M_EX420': (0, 1), 'M_EX710': (0, 1), 'M_EX520': (0, 1), 'M_EX010': (0, 1)}
def spawns(n):
    out = []
    if not K.has(f'ard/{n}.ard'): return out
    for t, nm, d in K.bar(K.read(f'ard/{n}.ard')):
        if t != 12 or len(d) < 60: continue
        ty, nd = struct.unpack_from('<ii', d); p = 8
        for _ in range(nd):
            if p + 44 > len(d): break
            ne, na, nw, rp, ns = struct.unpack_from('<hhhhi', d, p + 4); p += 44
            for e in range(ne):
                if p + 64 > len(d): break
                i, x, y, z = struct.unpack_from('<Ifff', d, p); p += 64; out.append((nm, i, (x, -y, -z)))
            if na or nw or rp or ns: break
    return out
class Rays:
    def __init__(s, tri): s.a = tri[:, 0]; s.e1 = tri[:, 1] - tri[:, 0]; s.e2 = tri[:, 2] - tri[:, 0]; s.up = np.cross(s.e1, s.e2)[:, 1]
    def hit(s, o, d):
        """distance along d to every triangle that is hit"""
        h = np.cross(d, s.e2); a = (s.e1*h).sum(1); ok = np.abs(a) > 1e-6; f = 1/np.where(ok, a, 1); q = o - s.a; u = f*(q*h).sum(1); k = np.cross(q, s.e1); v = f*(k @ d); t = f*(s.e2*k).sum(1); return np.where(ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-3), t, np.inf)
    def ground(s, x, z, y, up=160., down=220.):
        t = s.hit(np.array([x, y + up, z]), np.array([0, -1., 0])); t = np.where(np.abs(s.up) > 0, t, np.inf); m = t.min(); return y + up - m if m < up + down else None
def spots(n, soup, want):
    tri = np.concatenate([s[4] for s in soup if s[0] == conv.ROOM and s[1] < 2]).astype(float); ray = Rays(tri); S = spawns(n); cand = []; sora = [p for nm, i, p in S if i == 0]
    for p in sora + [p for nm, i, p in S]:
        g = ray.ground(p[0], p[2], p[1])
        if g is None or any(np.hypot(p[0] - q[0], p[2] - q[2]) < 1500 for q in cand): continue
        cand.append((p[0], g, p[2]))
    def one(c):
        tgt = np.array([c[0], c[1] + 110, c[2]]); D = []; pl = []; k = 0
        while len(pl) < NPL and k < 900 and not (k > 300 and len(pl) < 6):
            k += 1; r = 130 + 38*np.sqrt(k); an = k*2.399963; x, z = c[0] + r*np.sin(an), c[2] + r*np.cos(an); g = ray.ground(x, z, c[1])
            if g is None or abs(g - c[1]) > 170: continue
            d = np.array([x, c[1] + 60, z]) - tgt; ln = np.linalg.norm(d)
            if ray.hit(tgt, d/ln).min() < ln or any((x - q[0])**2 + (z - q[2])**2 < 85**2 for q in pl): continue
            pl.append((x, g, z, np.arctan2(c[0] - x, c[2] - z)))
        if len(pl) < 24: return None
        for k in range(NANG): an = 2*np.pi*k/NANG; d = np.array([np.sin(an), .28, np.cos(an)]); d /= np.linalg.norm(d); D.append(max(min(480., ray.hit(tgt, d).min()*.92), 60.))
        return (c, D, pl) if np.mean(D) > 280 else None        # in a corner the camera would only see walls
    rng = np.random.default_rng(7); nrm = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]); flat = np.where(nrm[:, 1] > .9*np.linalg.norm(nrm, axis=1))[0]; more = tri[rng.choice(flat, min(len(flat), 500), replace=False, p=nrm[flat, 1]/nrm[flat, 1].sum())].mean(1); good = []; far = lambda c: min([np.hypot(c[0] - q[0][0], c[2] - q[0][2]) for q in good] + [1e9])
    for src in (cand, [tuple(p) for p in more]):       # places where the game puts characters first, then other flat ground
        if len(good) >= want: break
        ok = [q for q in map(one, [c for c in src if far(c) > 1200][:60]) if q]
        while ok and len(good) < want:
            b = ok[0] if not good else max(ok, key=lambda q: far(q[0]))
            if far(b[0]) < 1200: break
            good.append(b)
    out = b''; info = []
    for c, D, pl in good:
        n_ = len(pl); info.append((tuple(round(float(v)) for v in c), n_, round(min(D)), round(float(np.mean(D))))); pl = pl + [(0, 0, 0, 0)]*(NPL - n_); out += struct.pack('<3fI', *c, n_) + np.array(D, '<f4').tobytes() + np.array(pl, '<f4').tobytes()
    return out, len(good), info
def flip(pk): pk.draws = [d[:10] + ((d[10][0]/4096, -d[10][1]/4096, d[10][2], 1 - d[10][3]), (d[11][0], -d[11][1])) + d[12:] for d in pk.draws]      # the 3DS counts texture rows from the bottom
def do_room(n):
    K._f = open(K.ISO, 'rb'); pk, soup, B, st = conv.room(f'map/jp/{n}.map'); sp, ns, info = spots(n, soup, 6 if n == 'tt07' else 4); flip(pk); pickle.dump((soup, pk.img, sp, ns), open(conv.O + n + '.pk', 'wb')); pk.meta = {11: ns, 19: sum(d[8] for d in pk.draws)//3}
    rows = pk.write(R + n + '.pk', b'KR3D', [(12, sp)]); return n, dict(draws=len(pk.draws), tris=pk.meta[19], tex=len(rows), MB=round(os.path.getsize(R + n + '.pk')/2**20, 1), spots=info)
def group(tri, bone, limit=24):
    """triangles into sets that need at most `limit` bones each"""
    todo = list(range(len(tri))); need = [frozenset(bone[t].tolist()) for t in tri]; out = []
    while todo:
        cur = set(need[todo[0]]); mine = []; rest = todo
        while True:
            now = [i for i in rest if need[i] <= cur]; mine += now; s = set(now); rest = [i for i in rest if i not in s]
            fits = [i for i in rest if len(cur | need[i]) <= limit]
            if not fits: break
            cur |= need[min(fits, key=lambda i: len(need[i] - cur))]
        out.append((mine, sorted(cur))); todo = rest
    return out
def do_char(n):
    K._f = open(K.ISO, 'rb'); m = chars.load(n); mo = chars.motions(n); keys = list(mo); sub = m[0]; bones = sub[0]['bones']; bind = G.pose([b[0] for b in bones], *[np.array([b[i] for b in bones]) for i in (1, 2, 3)]); pk = conv.Pack(); parts = [(conv.BODY, p, m[1], 0) for p in sub[0]['parts']] + [(conv.SHADOW, p, m[1], 0) for q in sub[1:] for p in q['parts']]
    if n == 'P_EX100': w = chars.load('W_EX010'); wb = w[0][0]['bones']; WB = G.pose([b[0] for b in wb], *[np.array([b[i] for b in wb]) for i in (1, 2, 3)]); WB = WB @ np.linalg.inv(WB[0]); parts += [(conv.BODY, p, w[1], WB)      # its first bone is the hand
        for p in w[0][0]['parts']]
    used = {}; gr = {}
    for kd, p, tx, W in parts:
        if not len(p['tri']): continue
        t = max(p['tex'], 0); im, su, sv, ou, ov, ru, rv = conv.cut(tx[t]); has = im[..., 3].min() < 250; pas = conv.BLEND if p['flags'] & 1 else conv.CUTOUT if has else conv.OPAQUE
        if kd == conv.SHADOW: tex, pas, uvx = 0xffff, 0, (1, 1, 0, 0)
        else: tex = pk.texture(im, ru, rv, 0); uvx = (su, sv, ou, ov)
        V = []
        for c in p['corners']:
            if isinstance(W, np.ndarray): b, q = 179, G.corner_pos(c[0], W)
            elif len(c[0]) == 1: b, q = c[0][0][0], np.array(c[0][0][2], float)
            else: b = max(c[0], key=lambda x: x[1])[0]; q = (np.array([*G.corner_pos(c[0], bind), 1.]) @ np.linalg.inv(bind[b]))[:3]
            V.append((b, *q, *c[1], *c[2]))
        gr.setdefault((kd, pas, tex, uvx, bool(p['dbl'].any()) if hasattr(p['dbl'], 'any') else False), []).append((np.array(V, float), p['tri'], p['dbl']))
    allv = np.concatenate([v[0][:, 1:4] for L in gr.values() for v in L]); k = float(np.abs(allv).max()/32700); tot = 0
    for (kd, pas, tex, uvx, _), L in sorted(gr.items(), key=lambda x: x[0]):
        for dbl in (False, True):
            vs, ts, o = [], [], 0
            for V, tri, d in L:
                z = tri[d == dbl]; z = z[:len(z)//2] if dbl else z; vs.append(V); ts.append(z + o); o += len(V)
            V = np.concatenate(vs); z = np.concatenate(ts)
            if not len(z): continue
            q = np.concatenate([V[:, :1], np.round(V[:, 1:4]/k), np.round(V[:, 4:6]*4096), np.clip(V[:, 6:10], 0, 255)], 1).astype(int)
            if kd == conv.SHADOW: q[:, 4:] = 0
            uq, inv = np.unique(q, axis=0, return_inverse=True); z = inv[z]; z = z[(z[:, 0] != z[:, 1]) & (z[:, 1] != z[:, 2]) & (z[:, 0] != z[:, 2])]
            for idx, bl in group(z, uq[:, 0]):
                y = conv.order(z[idx]); first = {}
                for v in y.ravel(): first.setdefault(int(v), len(first))
                y = np.array([first[int(v)] for v in y.ravel()]).reshape(-1, 3); vv = uq[list(first)]; slot = {b: i for i, b in enumerate(bl)}; vb = np.zeros(len(vv), dtype=[('p', '<i2', 4), ('u', '<i2', 2), ('c', 'u1', 4)]); vb['p'][:, :3] = vv[:, 1:4]; vb['p'][:, 3] = [slot[b]*3 for b in vv[:, 0]]; vb['u'] = vv[:, 4:6]; vb['c'] = vv[:, 6:10]
                pk.add(kd, pas, tex, 0 if dbl else 1, 0, y, len(vv), vb.tobytes(), [0]*6, uvx, bones=tuple(used.setdefault(b, len(used)) for b in bl), grid=(0, 0, 0, k)); tot += len(y)*(kd == conv.BODY)
    sel = []
    for c in CH[n]: sel.append(mo[keys[c]] if isinstance(c, int) else next(v for q, v in mo.items() if q[1].endswith(c)))
    mats = []; clips = []; fr0 = 0; ub = list(used); pts = []
    for M in sel:
        nf = int(min(max(M.frames, 2), 120)); clips.append((fr0, nf)); fr0 += nf
        for f in range(nf): W = M.world(bones, f*M.frames/nf if M.frames > 120 else f); mats.append(W[ub][:, [3, 2, 1, 0]][:, :, :3].transpose(0, 2, 1)); pts.append(W[ub, 3, :3])
    mats = np.array(mats, '<f4'); assert np.isfinite(mats).all(); pts = np.concatenate(pts); flip(pk); pk.meta = {13: len(ub), 15: len(clips), 17: float(np.abs(pts[:, [0, 2]]).max() + 15), 18: float(pts[:, 1].max() + 20), 19: tot}
    pk.write(R + n + '.pk', b'KC3D', [(14, mats.tobytes()), (16, b''.join(struct.pack('<II', *c) for c in clips))]); pickle.dump((bytes(pk.vb), bytes(pk.ib), pk.draws, pk.img, mats, clips), open(conv.O + n + '.pk', 'wb'))
    return n, dict(tris=tot, draws=sum(d[0] == conv.BODY for d in pk.draws), shadow=(sum(d[8]//3 for d in pk.draws if d[0] == conv.SHADOW), sum(d[0] == conv.SHADOW for d in pk.draws)), bones=len(ub), frames=fr0, MB=round(os.path.getsize(R + n + '.pk')/2**20, 2), radius=round(pk.meta[17]), height=round(pk.meta[18]))
def imgd(b):
    h = struct.unpack_from('<I6i4h', b); w, hh = h[7], h[8]; psm, = struct.unpack_from('<H', b, 0x26); fl, = struct.unpack_from('<i', b, 0x3c); d = np.frombuffer(b, 'u1', h[3], h[2]); pal = np.frombuffer(b, 'u1', h[5], h[4]).reshape(-1, 4).copy(); pal[:, 3] = np.minimum(pal[:, 3].astype(int)*2, 255)
    if psm == 0x13:
        ix = d[:w*hh].reshape(hh, w)
        if fl & 4: mem = np.zeros(4 << 20, 'u1'); mem[:len(d)] = d; m32 = np.zeros(1 << 20, '<u4'); yy, xx = np.mgrid[0:hh//2, 0:w//2]; m32[T.adr32(0, max(w//128, 1), xx, yy).ravel()] = np.frombuffer(d.tobytes(), '<u4')[:w*hh//4]; mem = m32.view('u1'); yy, xx = np.mgrid[0:hh, 0:w]; ix = mem[T.adr8(0, max(w//64, 2), xx, yy)]
        pal = pal[[(i & 0xe7) | (i & 8) << 1 | (i & 16) >> 1 for i in range(256)]]; return pal[ix]
    if psm == 0x14:
        s = np.stack([d & 15, d >> 4], 1).ravel()[:w*hh].reshape(hh, w)
        if fl & 4: m32 = np.zeros(1 << 20, '<u4'); yy, xx = np.mgrid[0:hh//4, 0:w//2]; m32[T.adr32(0, max(w//128, 1), xx, yy).ravel()] = np.frombuffer(d.tobytes(), '<u4')[:w*hh//8]; mem = m32.view('u1'); yy, xx = np.mgrid[0:hh, 0:w]; a = T.adr4(0, max(w//64, 2), xx, yy); s = mem[a >> 1] >> (a & 1)*4 & 15
        return pal[s]
    raise ValueError(psm)
def do_hud():
    pk = conv.Pack(); L = [imgd(d) for t, nm, d in K.bar(K.read('field2d/jp/zz0field.2dd')) if t == 24]; [pk.texture(x, 0, 0, 1, 'rgba4') for x in L]
    s = pickle.load(open(conv.O + 'tt07.pk', 'rb')); yy, xx = np.mgrid[0:128, 0:128]; g = np.clip(1.1 - np.hypot(xx - 63.5, yy - 63.5)/64, 0, 1); glow = np.stack([255*g**.3, 220*g**.5, 160*g, 255*g**1.5], 2).astype('u1')
    pk.texture(glow, 0, 0, 1); pk.texture(np.array(s[1][next(d[2] for d in s[0] if d[0] == conv.SKY)][0]), 1, 1, 1)      # two full-screen effects: a glow and a drifting cloud
    pk.meta = {}; pk.write(R + 'hud.pk', b'KR3D', []); w = np.zeros((256, 256*len(L), 3), int)
    for i, x in enumerate(L): a = x[..., 3:]/255.; w[:x.shape[0], i*256:i*256 + x.shape[1]] = x[..., :3]*a + 60*(1 - a)
    T.png(conv.O + 'hud.png', w); return [x.shape for x in L]
if __name__ == '__main__':
    with Pool(5) as P:
        for r in P.imap_unordered(do_room, ROOMS): print(r)
    with Pool(9) as P:
        for r in P.imap_unordered(do_char, list(CH)): print(r)
    print(do_hud()); print('total', round(sum(os.path.getsize(f) for f in glob.glob(R + '*'))/2**20, 1), 'MB')
