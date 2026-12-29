"""Models for the steered app: pack6.py and more. usage: pack7.py room tt07 | pack7.py char P_EX110 ...   -> build/gate6w/NAME.k6 (the old fields are the same, so gate6/lists.h reads both)
New: corners on up to four bones (draws with scroll = 2: 24 bytes a corner), eyes and mouths that change (pieces of finished textures), the simple bodies for the shadows (draws with scroll = 4; their parts are numbered after the others), textures with bright spots (alpha over 0x80 on the PS2)"""
import sys, os; sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate3'), os.path.expanduser('~/kh2-3ds/gate6')]
import conv, kh2fs as K, kh2geo as G, kh2tex as T, make_data as D, numpy as np, struct, texa
from concurrent.futures import ThreadPoolExecutor
import pack6 as P6
from pack6 import fnv, vbuf, once, flipuv, pack_tris, clusters
O = os.path.expanduser('~/kh2-3ds/build/gate6w/'); SHINE = 8; LIT = 16; LEVELS = 3      # levels of a texture that changes
def ident(d):
    out = P6.ident(d); base = 0x90; ty, u4, u8_, nx = struct.unpack_from('<4i', d, base)
    if ty != 3 or not nx: return out, 0
    if base + nx + 32 > len(d) or struct.unpack_from('<i', d, base + nx)[0] != 4: return out, 0
    n1, = struct.unpack_from('<i', d, base + 0x1c); sub = P6.ident(d[:0x90] + d[base + nx:]); return out + [(a + nx, q, h, k + n1, j, m) for a, q, h, k, j, m in sub], n1
class Pack7(P6.Pack6):
    def __init__(s): super().__init__(); s.ranges = []; s.hot = {}; s.inv = b''; s.faces = []
    def save(s, fn, kind, nbones, npart, ids):
        with ThreadPoolExecutor(14) as ex: enc = list(ex.map(lambda q: conv.encode(q[0], 0, q[3]), s.img))
        td = b''; tb = b''; db = b''; ii = b''; bl = b''; row = []
        for k, ((im, ru, rv, fm), (b, has)) in enumerate(zip(s.img, enc)):
            w, h, f, lv, d = conv.t3x(b)
            if any(k == t for F in s.faces for t in F['tex']): lv = min(lv, LEVELS - 1); d = d[:sum((w >> l)*(h >> l)*{12: 4, 13: 8}[f]//8 for l in range(lv + 1))]
            while len(td) % 128: td += b'\0'
            row.append((w, h, f, lv, len(td), d)); tb += struct.pack('<HHBBBBII', w, h, f, lv, ru, rv | (2 if k in s.hot else 0), len(td), len(d)); td += d
        for al, tex, cull, prio, vo, nv, r0, nr, grid, uvx, bones, sc in s.draws: db += struct.pack('<BBHBBHIIII4f4f24H', al, sc, tex & 0xffff, cull, prio, len(bones), vo, nv, r0, nr, *grid, *uvx, *(list(bones) + [0]*(24 - len(bones))))
        for at, q, h, part, j, mats in ids: ii += struct.pack('<IHHQHHI', at, q, part, h, j, len(mats), len(bl)//2); bl += struct.pack(f'<{len(mats)}H', *mats)
        # faces: head (place of the pictures in the file from the model's start, bytes of one, how many, how many pieces of textures, first piece), pieces (place in the texture data), then per picture and piece the number of its 64 points, then the points
        fh = b''; fp = b''; fi = b''; fd = b''; seen = {}; npc = 0
        for F in s.faces:
            pcs = []; per = [[] for _ in range(F['n'])]
            for t in F['tex']:
                w, h, f, lv, at, base = row[t]; sz = {12: 32, 13: 64}[f]; im, ru, rv, fm = s.img[t]
                with ThreadPoolExecutor(14) as ex: L = [conv.t3x(b)[4][:len(base)] for b, _ in ex.map(lambda i: conv.encode(i, 0, 'etc1a4' if f == 13 else 'etc1'), [F['img'][k][t] for k in range(F['n'])])]
                A = np.frombuffer(b''.join(L), 'u1').reshape(F['n'], -1, sz); B = np.frombuffer(base, 'u1').reshape(-1, sz)
                for i in np.nonzero((A != B[None]).any((0, 2)))[0]:
                    pcs.append((at + int(i)*sz, sz))
                    for k in range(F['n']):
                        x = A[k, i].tobytes()
                        if x not in seen: seen[x] = len(fd); fd += x
                        per[k].append(seen[x]//32)
            assert len(fd)//32 < 65536; fh += struct.pack('<iIHHII', F['at'], F['bytes'], F['n'], len(pcs), npc, len(fi)//2); npc += len(pcs); fp += b''.join(struct.pack('<II', *q) for q in pcs)
            for q in per: fi += struct.pack(f'<{len(q)}H', *q)
        secs = [tb, db, b''.join(struct.pack('<HHII', p, 0, a, n) for p, a, n in s.ranges), ii, bl, bytes(s.vb), bytes(s.ib), td]; cnt = [len(s.img), len(s.draws), len(s.ranges), len(ids), len(bl)//2, len(s.vb), len(s.ib)//2, len(td)]; head = [0x374c364b, kind, nbones, npart]; o = 128; body = b''
        for c, x in list(zip(cnt, secs)) + [(len(s.inv)//48, s.inv), (len(s.faces), fh), (npc, fp), (len(fi)//2, fi), (len(fd), fd)]:
            while (o + len(body)) % 128: body += b'\0'
            head += [c, o + len(body)]; body += x
        open(fn, 'wb').write(struct.pack('<32I', *(head + [0]*(32 - len(head)))) + body); return dict(faces=[(F['n'], len(F['tex'])) for F in s.faces], face_kb=len(fd) >> 10, hot=len(s.hot))
def cut_all(tim, patch=None):
    """textures as pack6 wants them; the ones with bright spots: alpha 0x80 -> 119, above -> 255"""
    if not len(tim): return [], set()
    out = [conv.cut(t) for t in T.textures(tim, patch)[0]]; raw = [conv.cut(t) for t in T.textures(tim, patch, True)[0]]; hot = set()
    for i, (a, b) in enumerate(zip(out, raw)):
        al = b[0][..., 3].astype(int)
        if (al > 0x80).mean() > .001: im = b[0].copy(); im[..., 3] = np.where(al > 0x80, 255, al*119//128); out[i] = (im, *a[1:]); hot.add(i)
    return out, hot
def room_model(name, d, tim, limit=220, size=1800.):
    g = G.room(d)[0]; pk = Pack7(); tx, hot = cut_all(tim); groups = {}; wait = []
    for k, p in enumerate(g):
        if not len(p['tri']) or p['tex'] >= len(tx) or p['tex'] < 0: continue
        im, su, sv, ou, ov, ru, rv = tx[p['tex']]; b = int(p['alpha'] or p['trans'] or p['add'] or p['sub']); t = pk.texture(im, ru, rv, b)
        if p['tex'] in hot: pk.hot[t] = 1
        for dbl in (0, 1):
            z = p['tri'][p['dbl'] == bool(dbl)]; z = once(z) if dbl else z
            if len(z): groups.setdefault((b, p['dprio'] if b else 0, t, dbl, (su, sv, ou, ov), p['uvsc'], bool(p['spec'])), []).append((p['pos'][z], p['uv'][z], p['col'][z], np.full(len(z), k), p['nrm'][z] if p['spec'] else np.zeros((len(z), 3, 3))))
    for (b, pr, t, dbl, uvx, us, sh), L in sorted(groups.items(), key=lambda x: x[0]):
        Nn = np.concatenate([q[4] for q in L]).reshape(-1, 3); P, U, C = (np.concatenate([q[i] for q in L]).reshape(-1, w) for i, w in ((0, 3), (1, 2), (2, 4))); part = np.concatenate([q[3] for q in L])
        if sh: U = np.zeros_like(U)      # a reflection: the texture place comes from the direction of the surface
        q = np.concatenate([np.round(P*16), np.round(U*4096), np.clip(C, 0, 255), np.round(Nn*32767) if sh else np.zeros((len(P), 0))], 1).astype(int); uq, inv = np.unique(q, axis=0, return_inverse=True); tri = inv.reshape(-1, 3); ok = (tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2]); tri, part = tri[ok], part[ok]; ps = uq[:, :3]/16.; tri = tri[np.arange(len(tri))[:, None], (tri.argmin(1)[:, None] + np.arange(3)) % 3]      # every triangle starts at its first corner in space: only then does the chip work out exactly the same depth for the layers of a floor
        for cl in clusters(tri, part, ps, limit, size):
            s = np.isin(part, cl); L2, vs = pack_tris(tri[s], part[s]); vv = uq[vs].astype(float); vv[:, :3] /= 16; mid = np.round((vv[:, :3].min(0) + vv[:, :3].max(0))/32)*16; k = 1/16.
            while np.abs(vv[:, :3] - mid).max()/k > 32700: k *= 2
            wait.append((vv, k, mid, sh, (b, t, 0 if dbl else 1, pr, L2), flipuv(uvx), SHINE if sh else us & 1))
    # Layers of a floor lie at exactly the same depth. Wide pieces are stored in coarser steps: a corner must then be just as coarse in every piece that has it, or the layers cut through each other
    if any(w[1] > 1/16. for w in wait):
        al = np.concatenate([np.round(w[0][:, :3]*16) for w in wait]).astype(int); st = np.concatenate([np.full(len(w[0]), int(w[1]*16)) for w in wait]); _, inv = np.unique(al, axis=0, return_inverse=True); inv = inv.reshape(-1); top = np.ones(inv.max() + 1, int); np.maximum.at(top, inv, st); g16 = top[inv][:, None]; al = np.round(al/g16)*g16/16.; o = 0
        for w in wait: w[0][:, :3] = al[o:o + len(w[0])]; o += len(w[0])
    for vv, k, mid, sh, head, uvf, fl in wait:
        vb = vbuf(vv, k, mid)
        if sh: vb['u'] = vv[:, 9:11]; vb['p'][:, 3] = vv[:, 11]
        pk.draw(*head, vb.tobytes(), len(vv), (*mid, k), uvf, (), fl)
    r = pk.save(O + name + '.k6', 2, 0, len(g), P6.ident(d)); return dict(name=name, parts=len(g), draws=len(pk.draws), ranges=len(pk.ranges), tris=len(pk.ib)//6, tex=len(pk.img), **r)
def bone_groups(tri, sets, limit=24):
    """triangles in groups that need at most `limit` bones"""
    need = [frozenset().union(*(sets[v] for v in t)) for t in tri]; order = sorted(range(len(tri)), key=lambda i: sorted(need[i])); out = []
    for i in order:
        g = next((g for g in reversed(out) if len(g[1] | need[i]) <= limit), None)
        if g is None: out.append([[i], set(need[i])])
        else: g[0].append(i); g[1] |= need[i]
    return [(np.array(sorted(a)), sorted(b)) for a, b in out]
def char_model(name, d, tim, tim_at):
    """tim_at: where the textures are in the file, counted from the model"""
    subs = G.character(d); sub = subs[0]; tex, hot = cut_all(tim); bones = sub['bones']; pk = Pack7(); bind = G.pose([b[0] for b in bones], *[np.array([b[i] for b in bones]) for i in (1, 2, 3)]) if bones else np.eye(4)[None]; gr = {}; soft = {}; imgs = {}
    plain = '_CA0' in name and np.mean([tuple(c[2]) == (128, 128, 128, 128) for p in sub['parts'] for c in p['corners']]) > .9      # no colours of its own (up to a few darker spots that get lost)
    for k, p in enumerate(sub['parts']):
        if not len(p['tri']): continue
        n = max(p['tex'], 0); im, su, sv, ou, ov, ru, rv = tex[n] if n < len(tex) else WHITE; t = pk.texture(im, ru, rv, 0); imgs.setdefault(t, n)
        if n in hot: pk.hot[t] = 1
        V = []; W = []
        for c in p['corners']:
            if len(c[0]) == 1: b, q = c[0][0][0], np.array(c[0][0][2], float); w = [(b, 1.)]
            else: w = sorted(((x[0], x[1]) for x in c[0]), key=lambda x: -x[1])[:4]; s = sum(x[1] for x in w); w = [(a, x/s) for a, x in w]; b = w[0][0]; q = (np.array([*G.corner_pos(c[0], bind), 1.]) @ np.linalg.inv(bind[b]))[:3]
            V.append((b, *q, *c[1], *c[2])); W.append(w)
        sh = bool(p['flags'] >> 29 & 1) and not name.startswith('G_'); many = np.array([len(w) > 1 or sh for w in W]); V = np.array(V, float)
        V = np.concatenate([V, np.ones((len(V), 1))], 1)      # the fourth number of the place: free for these
        if sh:      # a reflection: the direction of the surface in the rest pose instead of the texture's place
            Nr = np.array([np.asarray(r, float) @ bind[b][:3, :3] for b, r in p['nrm']]); most = np.abs(Nr).max(); print('direction', round(most, 3), file=sys.stderr) if most > 1.001 else 0; Nr = np.clip(Nr, -1, 1)*32767; V[:, 4:6] = Nr[:, :2]/4096; V[:, 10] = Nr[:, 2]
        lit = plain and len(p['lit']) == len(V) and not sh
        if lit:      # light for every corner: the direction of the surface instead of a colour (there is none), 0 = 128: seen from the bone, or in the rest pose where several bones pull
            Nr = np.array([np.asarray(r, float) @ bind[b][:3, :3] for b, r in p['lit']]); Nb = np.array([r @ np.linalg.inv(bind[w[0][0]][:3, :3]) for r, w in zip(Nr, W)]); f = lambda q: np.round(q/np.maximum(np.linalg.norm(q, axis=1, keepdims=True), 1e-6)*127) + 128; Vs = V.copy(); V[:, 6:9] = f(Nb); Vs[:, 6:9] = f(Nr)
        for dbl in (False, True):
            z = p['tri'][p['dbl'] == dbl]; z = once(z) if dbl else z
            for sf, zz in ((False, z[~many[z].any(1)]), (True, z[many[z].any(1)])):
                if len(zz): (soft if sf else gr).setdefault((p['flags'] & 1, t, dbl, (su, sv, ou, ov), sh, lit), []).append((Vs if lit and sf else V, zz, k, W))
    allv = [v for g in (gr, soft) for L in g.values() for v in L]; kk = max(float(np.abs(v[0][:, 1:4]).max()) for v in allv)/32700
    for (al, t, dbl, uvx, _, lit), L in sorted(gr.items(), key=lambda x: x[0]):
        vs, ts, pa, o = [], [], [], 0
        for V, z, k, _ in L: vs.append(V); ts.append(z + o); pa.append(np.full(len(z), k)); o += len(V)
        V = np.concatenate(vs); z = np.concatenate(ts); part = np.concatenate(pa); q = np.concatenate([V[:, :1], np.round(V[:, 1:4]/kk), np.round(V[:, 4:6]*4096), np.clip(V[:, 6:10], 0, 255)], 1).astype(int); uq, inv = np.unique(q, axis=0, return_inverse=True); z = inv.reshape(-1)[z]; ok = (z[:, 0] != z[:, 1]) & (z[:, 1] != z[:, 2]) & (z[:, 0] != z[:, 2]); z, part = z[ok], part[ok]
        for idx, bl in D.group(z, uq[:, 0]):
            L2, vv = pack_tris(z[idx], part[idx]); vv = uq[vv]; slot = {b: i for i, b in enumerate(bl)}; vb = vbuf(np.concatenate([vv[:, 1:4], vv[:, 4:10]], 1).astype(float)); vb['p'][:, 3] = [slot[b] for b in vv[:, 0]]; pk.draw(al, t, 0 if dbl else 1, 0, L2, vb.tobytes(), len(vv), (0, 0, 0, kk), flipuv(uvx), bl, LIT if lit else 0)
    # corners between bones: place in the rest pose, up to four bones and weights
    if soft:
        pose = lambda V: np.array([(np.array([*v[1:4], 1.]) @ bind[int(v[0])])[:3] for v in V]); k2 = max(float(np.abs(pose(v[0][np.unique(v[1])])).max()) for L in soft.values() for v in L)/32700; pk.inv = np.linalg.inv(bind)[:, :, :3].astype('<f4').tobytes()
        for (al, t, dbl, uvx, sh, lit), L in sorted(soft.items(), key=lambda x: x[0]):
            rows = {}; Z = []; pa = []
            for V, z, k, W in L:
                R = pose(V)
                for tr in z:
                    e = []
                    for v in tr:
                        w = W[v]; q = [int(round(x[1]*255)) for x in w]; q[0] += 255 - sum(q); key = (*np.round(R[v]/k2).astype(int).tolist(), *np.round(V[v, 4:6]*4096).astype(int).tolist(), *np.clip(V[v, 6:10], 0, 255).astype(int).tolist(), tuple(x[0] for x in w), tuple(q), int(round(V[v, 10]))); e.append(rows.setdefault(key, len(rows)))
                    if len(set(e)) == 3: Z.append(e); pa.append(k)
            Z = np.array(Z); pa = np.array(pa); K_ = list(rows)
            for idx, bl in bone_groups(Z, [set(x[9]) for x in K_]):
                L2, vv = pack_tris(Z[idx], pa[idx]); slot = {b: i for i, b in enumerate(bl)}; vb = b''
                for v in vv: x = K_[v]; b4 = [slot[b]*3 for b in x[9]] + [0]*(4 - len(x[9])); w4 = list(x[10]) + [0]*(4 - len(x[10])); vb += struct.pack('<4h2h4B4B4B', *x[:3], x[11], *x[3:5], *x[5:9], *b4, *w4)
                pk.draw(al, t, 0 if dbl else 1, 0, L2, vb, len(vv), (0, 0, 0, k2), flipuv(uvx), bl, 2 | (SHINE if sh else LIT if lit else 0))
    ids, n1 = ident(d); npart = len(sub['parts'])
    if n1 and len(subs) > 1:      # the simple bodies: only places and bones
        assert n1 == npart; ks = max(float(np.abs(np.array([c[0][0][2] for p in subs[1]['parts'] for c in p['corners']])).max()), 1)/32700
        for k, p in enumerate(subs[1]['parts']):
            if not len(p['tri']): continue
            V = np.array([(c[0][0][0], *c[0][0][2]) for c in p['corners']], float); q = np.concatenate([V[:, :1], np.round(V[:, 1:4]/ks)], 1).astype(int); uq, inv = np.unique(q, axis=0, return_inverse=True); z = once(inv.reshape(-1)[p['tri']]); z = z[(z[:, 0] != z[:, 1]) & (z[:, 1] != z[:, 2]) & (z[:, 0] != z[:, 2])]
            for idx, bl in D.group(z, uq[:, 0]):
                L2, vv = pack_tris(z[idx], np.full(len(idx), k + n1)); vv = uq[vv]; slot = {b: i for i, b in enumerate(bl)}; vb = vbuf(np.concatenate([vv[:, 1:4], np.zeros((len(vv), 2)), np.full((len(vv), 4), 128)], 1).astype(float)); vb['p'][:, 3] = [slot[b] for b in vv[:, 0]]; pk.draw(0, 0, 0, 0, L2, vb.tobytes(), len(vv), (0, 0, 0, ks), (0, 0, 0, 0), bl, 4)
        npart += len(subs[1]['parts'])
    for b in texa.blocks(tim) if len(tim) else []:
        sz = b['w']*b['h']; n = b['sprites']; fr = []
        for k in range(n): o = b['at'] + b['image'] + k*sz; fr.append(cut_all(tim, (b['tex'], b['u'], b['v'], b['w'], b['h'], tim[o:o+sz]))[0])
        ch = [t for t, i in imgs.items() if i < len(tex) and any((f[i][0] != tex[i][0]).any() for f in fr)]
        if ch and b['bpp'] == 8: pk.faces.append(dict(at=tim_at + b['at'] + b['image'], bytes=sz, n=n, tex=ch, img=[{t: f[imgs[t]][0] for t in ch} for f in fr]))
    r = pk.save(O + name + '.k6', 3, len(bones), npart, ids); return dict(name=name, parts=npart, bones=len(bones), draws=len(pk.draws), soft=sum(x[-1] == 2 for x in pk.draws), body=sum(x[-1] == 4 for x in pk.draws), tris=len(pk.ib)//6, tex=len(pk.img), **r)
def bar(b):
    """(type, name, place, data) of a file's parts"""
    n, = struct.unpack_from('<I', b, 4); out = []
    for i in range(n): t, _, nm, o, s = struct.unpack_from('<HH4sII', b, 16 + 16*i); out.append((t, nm.rstrip(b'\0').decode('ascii', 'replace'), o, b[o:o+s]))
    return out
WHITE = (np.full((8, 8, 4), 255, 'u1'), 1, 1, 0, 0, 1, 1)      # a part whose texture is not in the file (Gummi blocks: they lie in gumibattle)
def one_set(tim, at):
    """a file can hold several sets of textures for the same model (-1, how many, places): the first one"""
    if len(tim) < 36 or struct.unpack_from('<i', tim)[0] != -1: return (tim if len(tim) >= 36 else b''), at
    n, *o = struct.unpack_from(f'<i{struct.unpack_from("<i", tim, 4)[0]}i', tim, 4); return tim[o[0]:o[1] if n > 1 else len(tim)], at + o[0]
def models_(f, at0=0):
    """all models of a file; files in files (kind 1) too"""
    L = bar(f); out = []
    for k, (t, nm, at, d) in enumerate(L):
        if t == 4 and len(d) > 0xb0: tim, ta = next(((x[3], x[2] - at) for x in L[k+1:] if x[0] == 7), (b'', 0)); out.append((nm, d, *one_set(tim, ta)))
        elif t == 1 and d[:4] == b'BAR\x01': out += models_(d)
    return out
def models(f):
    """(name, model, textures, place of the textures counted from the model); a model of kind -1 is a box with several models: places at 0xA0, each with its own empty 0x90 bytes in front"""
    out = []
    for i, (nm, d, tim, at) in enumerate(models_(f)):
        if struct.unpack_from('<i', d, 0x90)[0] != -1: out.append((i, '', nm, d, tim, at)); continue
        o = []; k = 0xA0
        while (x := struct.unpack_from('<I', d, k)[0]) and 0x90 + x < len(d): o.append(0x90 + x); k += 4
        out += [(i, f's{j}', nm, d[a:b], tim, at - a) for j, (a, b) in enumerate(zip(o, o[1:] + [len(d)]))]
    return out
FILE = dict(room='map/jp/%s.map', char='obj/%s.mdlx', gumi='gumibattle/%s.map', npack='npack/%s.bar', gumimenu='gumimenu/%s.bar')      # kinds of files with models
if __name__ == '__main__':
    os.makedirs(O, exist_ok=True)
    for n in sys.argv[2:]:
        for i, s, nm, d, tim, at in models(K.read(FILE[sys.argv[1]] % n)):
            nm = (f'{n}_{nm}{i if nm == "BOB" else ""}' if sys.argv[1] in ('room', 'gumi') else n + (f'_{i}' if i or sys.argv[1] in ('npack', 'gumimenu') else '')) + s; ty = struct.unpack_from('<i', d, 0x90)[0]
            if ty not in (2, 3): print('other kind of model:', nm, ty, file=sys.stderr); continue
            print(room_model(nm, d, tim) if ty == 2 else char_model(nm, d, tim, at), flush=True)
