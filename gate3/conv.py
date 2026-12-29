"""KH2 rooms and characters -> packs for the 3DS viewer. usage: conv.py room tt07 | conv.py char ... (see make_data.py)"""
import threading
import kh2fs as K, kh2geo as G, kh2tex as T, struct, os, subprocess, hashlib, numpy as np
from concurrent.futures import ThreadPoolExecutor
O = K.R + 'build/gate3/'; TEX3DS = os.path.expanduser('~/devkitpro/tools/bin/tex3ds'); os.makedirs(O + 'tc', exist_ok=True)
OPAQUE, CUTOUT, BLEND, ADD, SUB = range(5); ROOM, SKY, BODY, SHADOW = range(4)
FMT = {0: 0, 2: 2, 3: 3, 4: 4, 12: 12, 13: 13}      # GPU_TEXCOLOR numbers
def pot(n): return max(8, min(1024, 1 << int(np.ceil(np.log2(max(n, 1))))))
def resize(a, w, h):
    H, W = a.shape[:2]
    if (W, H) == (w, h): return a
    y = np.clip((np.arange(h) + .5)*H/h - .5, 0, H - 1); x = np.clip((np.arange(w) + .5)*W/w - .5, 0, W - 1); y0 = y.astype(int); x0 = x.astype(int); y1 = np.minimum(y0 + 1, H - 1); x1 = np.minimum(x0 + 1, W - 1); fy = (y - y0)[:, None, None]; fx = (x - x0)[None, :, None]
    a = a.astype(float); return np.clip((a[y0][:, x0]*(1-fx) + a[y0][:, x1]*fx)*(1-fy) + (a[y1][:, x0]*(1-fx) + a[y1][:, x1]*fx)*fy + .5, 0, 255).astype('u1')
def cut(t):
    """the part of a texture that the PS2 can reach through its region settings, and how texture places change: (image, su, sv, ou, ov, repeat u, repeat v)"""
    im = t['img']; H, W = im.shape[:2]
    def ax(mode, lo, hi, n):       # GS: 0 repeat, 1 clamp, 2 region clamp (lo..hi), 3 region repeat (mask lo, fixed bits hi)
        if mode == 2: lo = min(lo, n - 1); hi = max(lo, min(hi, n - 1)); return lo, hi - lo + 1, 0
        if mode == 3: return hi, lo + 1, 1
        return 0, n, int(mode == 0)
    u0, uw, ru = ax(t['wu'], t['u0'], t['u1'], W); v0, vh, rv = ax(t['wv'], t['v0'], t['v1'], H); im = im[np.arange(v0, v0+vh) % H][:, np.arange(u0, u0+uw) % W]
    return im, W/uw, H/vh, (0 if ru else -u0/uw), (0 if rv else -v0/vh), ru, rv
def encode(im, blend, fmt='auto-etc1'):
    """one picture -> 3DS texture with all smaller levels (cached by content)"""
    h, w = im.shape[:2]; im = resize(im, pot(w), pot(h)); a = im[..., 3]; has = a.min() < 250
    if not has: im = im.copy(); im[..., 3] = 255
    f = fmt if fmt != 'auto-etc1' else ('etc1a4' if has else 'etc1'); k = hashlib.sha1(im.tobytes() + str(im.shape).encode() + f.encode()).hexdigest()[:20]; fn = O + 'tc/' + k
    if not os.path.exists(fn + '.t3x'): me = f'{fn}.{os.getpid()}.{threading.get_ident()}'; T.png(me + '.png', im); subprocess.run([TEX3DS, '-f', f, '-m', 'box', '-z', 'none', '-q', 'medium', '-o', me + '.tmp', me + '.png'], check=True); os.rename(me + '.tmp', fn + '.t3x'); os.remove(me + '.png')
    b = open(fn + '.t3x', 'rb').read()
    if f == 'etc1a4' and (a == 0).any() and im[a == 0][:, :3].any():      # tex3ds makes every point that cannot be seen at all black; the smoothing between points then draws black dots along all edges. So: the colours once more from the picture without its alpha, the alpha from before (8 bytes each for 4 x 4 points)
        fc = fn + '.rgb.t3x'
        if not os.path.exists(fc):
            full = im.copy(); full[..., 3] = 255; c = t3x(encode(full, blend, 'etc1')[0]); m = t3x(b); assert c[:2] == m[:2] and c[3] == m[3] and len(c[4])*2 == len(m[4]); d = np.frombuffer(m[4], '<u8').copy(); d[1::2] = np.frombuffer(c[4], '<u8'); me = f'{fc}.{os.getpid()}.{threading.get_ident()}'
            with open(me, 'wb') as o: o.write(b[:len(b) - len(m[4])] + d.tobytes())
            os.rename(me, fc)
        b = open(fc, 'rb').read()
    return b, has
def t3x(b):
    """tex3ds file: u16 sub pictures, u8 size code, u8 format, u8 levels, then the sub pictures, a 4 byte compression header, the data"""
    n, sz, fm, lv = struct.unpack_from('<HBBB', b); w = 8 << (sz & 7); h = 8 << (sz >> 3 & 7); o = 5 + 12*n; assert b[o] == 0, b[o]; ln = b[o+1] | b[o+2] << 8 | b[o+3] << 16
    if b[o] & 0x80: raise ValueError
    d = b[o+4:o+4+ln]; assert len(d) == ln; return w, h, fm, lv, d
def split(tri, pos, limit, size):
    """cuts a set of triangles into pieces that lie together: at most `limit` triangles and `size` wide"""
    c = pos[tri].mean(1); st = [np.arange(len(tri))]; out = []
    while st:
        s = st.pop(); ex = np.ptp(c[s], 0) if len(s) > 1 else np.zeros(3)
        if len(s) <= limit and (ex.max() <= size or len(s) < 24): out.append(s); continue
        a = int(ex.argmax()); o = s[np.argsort(c[s, a], kind='stable')]; st += [o[len(o)//2:], o[:len(o)//2]]
    return out
def order(tri):
    """triangles in an order that lets the GPU reuse the corners it has just computed"""
    n = int(tri.max()) + 1; use = [[] for _ in range(n)]
    for i, t in enumerate(tri):
        for v in t: use[v].append(i)
    done = np.zeros(len(tri), bool); fifo = []; out = []; nxt = 0
    while len(out) < len(tri):
        best, bs = -1, -1
        for v in fifo:
            for i in use[v]:
                if not done[i]:
                    s = sum((4 if w in fifo[-3:] else 2) for w in tri[i] if w in fifo)
                    if s > bs: best, bs = i, s
        if best < 0:
            while done[nxt]: nxt += 1
            best = nxt
        done[best] = True; out.append(best)
        for v in tri[best]:
            if v in fifo: fifo.remove(v)
            fifo.append(int(v))
        fifo = fifo[-12:]
    return tri[out]
class Pack:
    def __init__(s): s.tex = []; s.key = {}; s.draws = []; s.vb = bytearray(); s.ib = bytearray(); s.img = []
    def texture(s, im, ru, rv, blend, fmt='auto-etc1'):
        k = (im.tobytes(), im.shape, ru, rv, fmt)
        if k not in s.key: s.key[k] = len(s.img); s.img.append((im, ru, rv, fmt))
        return s.key[k]
    def add(s, kind, pas, tex, cull, prio, tri, vert, dtype_bytes, box, uvx, scroll=(0, 0), bones=(), grid=(0, 0, 0, 1)):
        while len(s.vb) % 16: s.vb.append(0)
        vo = len(s.vb); s.vb += dtype_bytes; io = len(s.ib)//2; s.ib += tri.astype('<u2').tobytes(); s.draws.append((kind, pas, tex, cull, prio, vo, vert, io, tri.size, box, uvx, scroll, bones, grid))
    def write(s, fn, magic, extra):
        with ThreadPoolExecutor(14) as ex: enc = list(ex.map(lambda q: encode(q[0], 0, q[3]), s.img))
        td = b''; tb = b''; rows = []
        for (im, ru, rv, fm), (b, has) in zip(s.img, enc):
            w, h, f, lv, d = t3x(b)
            while len(td) % 128: td += b'\0'
            rows.append((w, h, f, lv, has)); tb += struct.pack('<HHBBBBII', w, h, f, lv, ru, rv, len(td), len(d)); td += d
        db = b''
        for kind, pas, tex, cull, prio, vo, nv, io, ni, box, uvx, sc, bones, grid in s.draws: db += struct.pack('<BBHBBHIIII4f4f2f6f24H', kind, pas, tex & 0xffff, cull, prio, len(bones), vo, nv, io, ni, *grid, *uvx, *sc, *box, *(list(bones) + [0]*(24 - len(bones))))
        head = [struct.unpack('<I', magic)[0], len(s.tex) or len(s.img), 0, len(s.draws), 0, len(s.vb), 0, len(s.ib), 0, len(td), 0]; secs = [(2, tb), (4, db), (6, bytes(s.vb)), (8, bytes(s.ib)), (10, td)] + extra; n = 32*4; body = b''
        head += [0]*(32 - len(head))
        for slot, d in secs:
            while (n + len(body)) % 128: body += b'\0'
            head[slot] = n + len(body); body += d
        for slot, v in getattr(s, 'meta', {}).items(): head[slot] = v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]
        open(fn, 'wb').write(struct.pack('<32I', *head) + body); return rows
def rot3(r): return G.euler(np.array(r))
def load_room(name):
    B = K.bar(K.read(name)); ms = []; bobs = []; place = []
    for k, (t, nm, d) in enumerate(B):
        if t == 4 and len(d) > 0x90 and struct.unpack_from('<I', d, 0x90)[0] == 2:
            tx = next(x for tt, a, x in B[k+1:] if tt == 7); m = (G.room(d)[0], *T.textures(tx))
            if nm == 'BOB': bobs.append(m)
            else: ms.append((nm, m))
        elif t == 4 and nm == 'BOB': bobs.append((G.character(d), *T.textures(next(x for tt, a, x in B[k+1:] if tt == 7))))
        elif t == 21: place += [struct.unpack_from('<9fI', d, 8 + 0x68*q) for q in range(struct.unpack_from('<I', d, 4)[0]//0x68)]
    return ms, bobs, place, B
def parts_of(m, M=None):
    """a model as flat parts; characters used as scenery stand in their first pose"""
    if isinstance(m[0], list) and m[0] and 'bones' in m[0][0]:
        s = m[0][0]; W = G.pose([b[0] for b in s['bones']], *[np.array([b[i] for b in s['bones']]) for i in (1, 2, 3)]) if s['bones'] else np.eye(4)[None]; out = []
        for p in s['parts']: out.append(dict(tex=p['tex'], pos=np.array([G.corner_pos(c[0], W) for c in p['corners']], np.float32), uv=np.array([c[1] for c in p['corners']], np.float32), col=np.array([c[2] for c in p['corners']]), tri=p['tri'], dbl=p['dbl'], alpha=p['flags'] & 1, trans=0, add=0, sub=0, uvsc=0, dprio=0))
    else: out = m[0]
    if M is None: return out
    mirror = np.linalg.det(M[:3, :3]) < 0; return [dict(p, pos=(p['pos'] @ M[:3, :3] + M[3, :3]).astype(np.float32), tri=p['tri'][:, ::-1] if mirror and len(p['tri']) else p['tri']) for p in out if len(p['pos'])]
def room(name, limit=220, size=1800., texfmt='auto-etc1'):
    ms, bobs, place, B = load_room(name); pk = Pack(); groups = {}; stat = dict(tris=0)
    src = [(ROOM if nm == 'MAP' else SKY, m, parts_of(m)) for nm, m in ms]
    for q in place:
        if q[9] >= len(bobs): continue
        M = np.eye(4); M[:3, :3] = rot3(q[3:6]) @ np.diag(q[6:9]); M[3, :3] = (q[0], -q[1], -q[2])       # placement files count y and z the other way round
        src.append((ROOM, bobs[q[9]], parts_of(bobs[q[9]], M)))
    for kd, m, ps in src:
        tx = [cut(t) for t in m[1]]; has = [t[0][..., 3].min() < 250 for t in tx]
        for p in ps:
            if not len(p['tri']) or p['tex'] >= len(tx) or p['tex'] < 0: continue
            im, su, sv, ou, ov, ru, rv = tx[p['tex']]; b = p['alpha'] or p['trans'] or p['add'] or p['sub']; pas = SUB if p['sub'] else ADD if p['add'] else BLEND if b else CUTOUT if has[p['tex']] else OPAQUE
            sc = m[2].get(p['uvsc'] >> 1, (0, 0)) if p['uvsc'] & 1 else (0, 0); t = pk.texture(im, ru, rv, pas > CUTOUT, texfmt); sc = (sc[0]/200000./im.shape[1], sc[1]/200000./im.shape[0])
            for d in (0, 1):
                z = p['tri'][p['dbl'] == bool(d)]
                if d: z = z[:len(z)//2]              # both sides: once, without culling
                if len(z): groups.setdefault((kd, pas, p['dprio'] if pas > CUTOUT else 0, t, d, (su, sv, ou, ov), sc), []).append((p['pos'][z], p['uv'][z], p['col'][z])); stat['tris'] += len(z)
    soup = []
    for (kd, pas, pr, t, d, uvx, sc), L in sorted(groups.items(), key=lambda x: x[0]):
        P, U, C = (np.concatenate([q[i] for q in L]).reshape(-1, w) for i, w in ((0, 3), (1, 2), (2, 4)))
        q = np.concatenate([np.round(P*16), np.round(U*4096), np.clip(C, 0, 255)], 1).astype(int); uq, inv = np.unique(q, axis=0, return_inverse=True); tri = inv.reshape(-1, 3); ok = (tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2]); tri = tri[ok]; ps = uq[:, :3]/16.
        for s in split(tri, ps, limit, size if kd == ROOM else 1e9):
            z = tri[s]; vu, z = np.unique(z, return_inverse=True); z = order(z.reshape(-1, 3)); first = {}; 
            for v in z.ravel(): first.setdefault(int(v), len(first))
            z = np.array([first[int(v)] for v in z.ravel()]).reshape(-1, 3); vv = uq[vu][np.argsort([first[k] for k in range(len(vu))])]; vb = np.zeros(len(vv), dtype=[('p', '<i2', 4), ('u', '<i2', 2), ('c', 'u1', 4)]); ps_ = vv[:, :3]/16.; mid = np.round((ps_.min(0) + ps_.max(0))/32)*16; k = 1/16.
            while np.abs(ps_ - mid).max()/k > 32700: k *= 2
            vb['p'][:, :3] = np.round((ps_ - mid)/k); vb['p'][:, 3] = 1; vb['u'] = vv[:, 3:5]; vb['c'] = vv[:, 5:9]; bx = vb['p'][:, :3]*k + mid
            pk.add(kd, pas, t, 0 if d else 1, pr, z, len(vv), vb.tobytes(), [*bx.min(0), *bx.max(0)], uvx, sc, (), (*mid, k)); soup.append((kd, pas, t, uvx, bx[z], vv[:, 3:5][z]/4096., vv[:, 5:9][z], d))
    pk.meta = {}; return pk, soup, B, stat
