"""Models for the translator: Gate 3's conversion (same textures, corners, bones), but every draw knows which part of the game's model its triangles belong to, and the pack knows how to recognise the parts in the game's memory.
usage: pack6.py room tt07 | pack6.py char P_EX110 ...   -> build/gate6/NAME.k6"""
import sys, os; sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3'))
import conv, chars, kh2fs as K, kh2geo as G, kh2tex as T, make_data as D, numpy as np, struct
from concurrent.futures import ThreadPoolExecutor
O = os.path.expanduser('~/kh2-3ds/build/gate6/')
def fnv(b):
    h = 0xcbf29ce484222325
    for x in b: h = (h ^ x) * 0x100000001b3 & 0xffffffffffffffff
    return h
def ident(d):
    """(place in the file, size, hash, part, packet, bones) for every piece of the model that the game's list can point to"""
    out = []; base = 0x90; ty, = struct.unpack_from('<i', d, base)
    if ty == 2:
        for k in range(struct.unpack_from('<H', d, base + 16)[0]): off, = struct.unpack_from('<I', d, base + 32 + 16*k); o = base + off; q, = struct.unpack_from('<H', d, o); out.append((o + 16, q, fnv(d[o+16:o+16+min(64, 16*q)]), k, 0, []))
        return out
    nc, = struct.unpack_from('<i', d, base + 0x1c)
    for k in range(nc):
        fl, tex, x8, _, do, co, dl, _ = struct.unpack_from('<8i', d, base + 32 + 32*k); n, = struct.unpack_from('<i', d, base + co); al = struct.unpack_from(f'<{n}i', d, base + co + 4); o = do + 16; offs = [do]; L = [[]]
        for a in al:
            if a == -1: offs.append(o + 16); o += 32; L.append([])
            else: o += 16; L[-1].append(a)
        for j, (off, mats) in enumerate(zip(offs, L)): q, ctl, adr = struct.unpack_from('<HHI', d, base + off); a = base + (adr & 0x7fffffff); out.append((a, q, fnv(d[a:a+min(64, 16*q)]), k, j, mats))
    return out
class Pack6(conv.Pack):
    def draw(s, alpha, tex, cull, prio, tris, vb, nv, grid, uvx, bones, scroll):
        """tris: list of (part, triangles)"""
        while len(s.vb) % 16: s.vb.append(0)
        r0 = len(s.ranges); vo = len(s.vb); s.vb += vb
        for p, t in tris: s.ranges.append((p, len(s.ib)//2, t.size)); s.ib += t.astype('<u2').tobytes()
        s.draws.append((alpha, tex, cull, prio, vo, nv, r0, len(tris), grid, uvx, bones, scroll))
    def save(s, fn, kind, nbones, npart, ids, mdl_head):
        with ThreadPoolExecutor(14) as ex: enc = list(ex.map(lambda q: conv.encode(q[0], 0, q[3]), s.img))
        td = b''; tb = b''; db = b''; ii = b''; bl = b''
        for (im, ru, rv, fm), (b, has) in zip(s.img, enc):
            w, h, f, lv, d = conv.t3x(b)
            while len(td) % 128: td += b'\0'
            tb += struct.pack('<HHBBBBII', w, h, f, lv, ru, rv, len(td), len(d)); td += d
        for al, tex, cull, prio, vo, nv, r0, nr, grid, uvx, bones, sc in s.draws: db += struct.pack('<BBHBBHIIII4f4f24H', al, sc, tex & 0xffff, cull, prio, len(bones), vo, nv, r0, nr, *grid, *uvx, *(list(bones) + [0]*(24 - len(bones))))
        for at, q, h, part, j, mats in ids: ii += struct.pack('<IHHQHHI', at, q, part, h, j, len(mats), len(bl)//2); bl += struct.pack(f'<{len(mats)}H', *mats)
        secs = [tb, db, b''.join(struct.pack('<HHII', p, 0, a, n) for p, a, n in s.ranges), ii, bl, bytes(s.vb), bytes(s.ib), td]; cnt = [len(s.img), len(s.draws), len(s.ranges), len(ids), len(bl)//2, len(s.vb), len(s.ib)//2, len(td)]; head = [0x374c364b, kind, nbones, npart]; o = 128; body = b''
        for c, d in zip(cnt, secs):
            while (o + len(body)) % 128: body += b'\0'
            head += [c, o + len(body)]; body += d
        open(fn, 'wb').write(struct.pack('<32I', *(head + [0]*(32 - len(head)))) + body)
def vbuf(vv, k=1., mid=0.):
    vb = np.zeros(len(vv), dtype=[('p', '<i2', 4), ('u', '<i2', 2), ('c', 'u1', 4)]); vb['p'][:, :3] = np.round((vv[:, :3] - mid)/k); vb['p'][:, 3] = 1; vb['u'] = vv[:, 3:5]; vb['c'] = vv[:, 5:9]; return vb
def once(z):
    """surfaces seen from both sides are in the list twice, once turned over: keep one of each. (Gate 3 kept the first half of the list, which is wrong when a part has several packets.)"""
    return z[np.sort(np.unique(np.sort(z, 1), axis=0, return_index=True)[1])]
def flipuv(u): return (u[0]/4096, -u[1]/4096, u[2], 1 - u[3])
def pack_tris(tri, part):
    """per part: triangles in an order that is good for the GPU; corners numbered by first use"""
    L = []; first = {}
    for p in sorted(set(part)):
        z = conv.order(tri[part == p])
        for v in z.ravel(): first.setdefault(int(v), len(first))
        L.append((p, np.array([first[int(v)] for v in z.ravel()]).reshape(-1, 3)))
    return L, list(first)
def clusters(tri, part, pos, limit, size):
    """parts that lie together; a part is never cut, unless it is larger than the limit on its own"""
    ps = np.unique(part); cen = np.array([pos[tri[part == p]].reshape(-1, 3).mean(0) for p in ps]); n = np.array([(part == p).sum() for p in ps]); st = [np.arange(len(ps))]; out = []
    while st:
        s = st.pop(); ex = np.ptp(cen[s], 0) if len(s) > 1 else np.zeros(3)
        if len(s) == 1 or (n[s].sum() <= limit and (ex.max() <= size or n[s].sum() < 24)): out.append(ps[s]); continue
        a = int(ex.argmax()); o = s[np.argsort(cen[s, a], kind='stable')]; st += [o[len(o)//2:], o[:len(o)//2]]
    return out
def room_model(name, d, tim, limit=220, size=1800.):
    m = (G.room(d)[0], *T.textures(tim)); pk = Pack6(); pk.ranges = []; tx = [conv.cut(t) for t in m[1]]; has = [t[0][..., 3].min() < 250 for t in tx]; groups = {}
    for k, p in enumerate(m[0]):
        if not len(p['tri']) or p['tex'] >= len(tx) or p['tex'] < 0: continue
        im, su, sv, ou, ov, ru, rv = tx[p['tex']]; b = int(p['alpha'] or p['trans'] or p['add'] or p['sub']); t = pk.texture(im, ru, rv, b)
        for dbl in (0, 1):
            z = p['tri'][p['dbl'] == bool(dbl)]; z = once(z) if dbl else z
            if len(z): groups.setdefault((b, p['dprio'] if b else 0, t, dbl, (su, sv, ou, ov), p['uvsc']), []).append((p['pos'][z], p['uv'][z], p['col'][z], np.full(len(z), k)))
    for (b, pr, t, dbl, uvx, us), L in sorted(groups.items(), key=lambda x: x[0]):
        P, U, C = (np.concatenate([q[i] for q in L]).reshape(-1, w) for i, w in ((0, 3), (1, 2), (2, 4))); part = np.concatenate([q[3] for q in L])
        q = np.concatenate([np.round(P*16), np.round(U*4096), np.clip(C, 0, 255)], 1).astype(int); uq, inv = np.unique(q, axis=0, return_inverse=True); tri = inv.reshape(-1, 3); ok = (tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2]); tri, part = tri[ok], part[ok]; ps = uq[:, :3]/16.
        for cl in clusters(tri, part, ps, limit, size):
            s = np.isin(part, cl); L2, vs = pack_tris(tri[s], part[s]); vv = uq[vs].astype(float); vv[:, :3] /= 16; mid = np.round((vv[:, :3].min(0) + vv[:, :3].max(0))/32)*16; k = 1/16.
            while np.abs(vv[:, :3] - mid).max()/k > 32700: k *= 2
            pk.draw(b, t, 0 if dbl else 1, pr, L2, vbuf(vv, k, mid).tobytes(), len(vv), (*mid, k), flipuv(uvx), (), us)
    pk.save(O + name + '.k6', 2, 0, len(m[0]), ident(d), d[0x90:0xb0]); return dict(name=name, parts=len(m[0]), draws=len(pk.draws), ranges=len(pk.ranges), tris=len(pk.ib)//6, tex=len(pk.img))
def char_model(name, d, tim):
    sub = G.character(d)[0]; tex = [conv.cut(t) for t in T.textures(tim)[0]]; bones = sub['bones']; pk = Pack6(); pk.ranges = []; bind = G.pose([b[0] for b in bones], *[np.array([b[i] for b in bones]) for i in (1, 2, 3)]) if bones else np.eye(4)[None]; gr = {}
    for k, p in enumerate(sub['parts']):
        if not len(p['tri']): continue
        im, su, sv, ou, ov, ru, rv = tex[max(p['tex'], 0)]; t = pk.texture(im, ru, rv, 0); V = []
        for c in p['corners']:
            if len(c[0]) == 1: b, q = c[0][0][0], np.array(c[0][0][2], float)
            else: b = max(c[0], key=lambda x: x[1])[0]; q = (np.array([*G.corner_pos(c[0], bind), 1.]) @ np.linalg.inv(bind[b]))[:3]
            V.append((b, *q, *c[1], *c[2]))
        for dbl in (False, True):
            z = p['tri'][p['dbl'] == dbl]; z = once(z) if dbl else z
            if len(z): gr.setdefault((p['flags'] & 1, t, dbl, (su, sv, ou, ov)), []).append((np.array(V, float), z, k))
    kk = max(float(np.abs(v[0][:, 1:4]).max()) for L in gr.values() for v in L)/32700
    for (al, t, dbl, uvx), L in sorted(gr.items(), key=lambda x: x[0]):
        vs, ts, pa, o = [], [], [], 0
        for V, z, k in L: vs.append(V); ts.append(z + o); pa.append(np.full(len(z), k)); o += len(V)
        V = np.concatenate(vs); z = np.concatenate(ts); part = np.concatenate(pa); q = np.concatenate([V[:, :1], np.round(V[:, 1:4]/kk), np.round(V[:, 4:6]*4096), np.clip(V[:, 6:10], 0, 255)], 1).astype(int); uq, inv = np.unique(q, axis=0, return_inverse=True); z = inv.reshape(-1)[z]; ok = (z[:, 0] != z[:, 1]) & (z[:, 1] != z[:, 2]) & (z[:, 0] != z[:, 2]); z, part = z[ok], part[ok]
        for idx, bl in D.group(z, uq[:, 0]):
            L2, vv = pack_tris(z[idx], part[idx]); vv = uq[vv]; slot = {b: i for i, b in enumerate(bl)}; vb = vbuf(np.concatenate([vv[:, 1:4], vv[:, 4:10]], 1).astype(float)); vb['p'][:, 3] = [slot[b] for b in vv[:, 0]]; pk.draw(al, t, 0 if dbl else 1, 0, L2, vb.tobytes(), len(vv), (0, 0, 0, kk), flipuv(uvx), bl, 0)
    pk.save(O + name + '.k6', 3, len(bones), len(sub['parts']), ident(d), d[0x90:0xb0]); return dict(name=name, parts=len(sub['parts']), bones=len(bones), draws=len(pk.draws), ranges=len(pk.ranges), tris=len(pk.ib)//6, tex=len(pk.img))
def models(B): return [(nm, d, next(x for tt, a, x in B[k+1:] if tt == 7)) for k, (t, nm, d) in enumerate(B) if t == 4 and len(d) > 0xb0]
if __name__ == '__main__':
    for n in sys.argv[2:]:
        if sys.argv[1] == 'room': L = [(f'{n}_{nm}{i if nm == "BOB" else ""}', d, tim) for i, (nm, d, tim) in enumerate(models(K.bar(K.read(f'map/jp/{n}.map'))))]
        else: L = [(n + (f'_{i}' if i else ''), d, tim) for i, (nm, d, tim) in enumerate(models(K.bar(K.read(f'obj/{n}.mdlx'))))]
        for nm, d, tim in L: print((room_model if struct.unpack_from('<i', d, 0x90)[0] == 2 else char_model)(nm, d, tim), flush=True)
