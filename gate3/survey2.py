import kh2fs as K, kh2geo as G, struct, numpy as np, collections, json
from multiprocessing import Pool
def one(n):
    K._f = open(K.ISO, 'rb')
    try:
        B = K.bar(K.read(n)); d = next(x for t, nm, x in B if t == 4)
        s = G.character(d); w = collections.Counter(len(c[0]) for q in s[:1] for p in q['parts'] for c in p['corners']); return n, dict(subs=len(s), bones=len(s[0]['bones']), parts=len(s[0]['parts']), tris=sum(len(p['tri']) for p in s[0]['parts']), corners=sum(w.values()), weights=dict(w), shadow=sum(len(p['tri']) for q in s[1:] for p in q['parts']))
    except Exception as e: return n, f'{type(e).__name__} {e}'
if __name__ == '__main__':
    N = K.names(); hot = ['obj/P_EX100.mdlx', 'obj/P_EX020.mdlx', 'obj/P_EX030.mdlx', 'obj/P_EX110.mdlx', 'obj/W_EX010.mdlx']
    for n in hot: print(one(n)) if K.has(n) else print(n, 'missing')
    ms = [x for x in N if x.startswith('obj/M_') and x.endswith('.mdlx')]; print(len(ms), 'enemy models')
    with Pool(14) as P: R = P.map(one, ms, 4)
    bad = [r for r in R if isinstance(r[1], str)]; print(len(bad), 'not read', bad[:6]); ok = [r for r in R if not isinstance(r[1], str)]; t = np.array([r[1]['tris'] for r in ok]); print('enemy triangles median', np.median(t), '90%', np.percentile(t, 90), 'max', t.max()); json.dump(dict(ok), open(K.R + 'build/gate3/enemies.json', 'w'))
    # which enemies stand together in one spawn group?
    ob = next(x for x in [K.read('00objentry.bin')]); cnt, = struct.unpack_from('<i', ob, 4); O = {}
    for k in range(cnt): e = ob[8+96*k:8+96*k+96]; O[struct.unpack_from('<I', e)[0]] = (e[4], e[8:40].split(b'\0')[0].decode('latin1'))
    A = [x for x in N if x.endswith('.ard') and '/jp/' in x or x.startswith('ard/')]; print(len(A), 'spawn files', A[:3]); G_ = []; per = collections.Counter()
    for a in A:
        try: B = K.bar(K.read(a))
        except AssertionError: continue
        for t, nm, d in B:
            if t != 12 or len(d) < 8: continue
            ty, nd = struct.unpack_from('<ii', d); p = 8; en = []
            for _ in range(nd):
                if p + 44 > len(d): break
                ne, na, nw, rp, ns = struct.unpack_from('<hhhhi', d, p + 4); p += 44
                for e in range(ne):
                    if p + 64 > len(d): break
                    i, x, y, z = struct.unpack_from('<Ifff', d, p); p += 64; en.append(O.get(i, (99, '?')))
                p += 64*na
                for _w in range(nw):
                    if p + 8 > len(d): break
                    c, = struct.unpack_from('<h', d, p + 2); p += 8 + 12*max(c, 0)
                p += 8*max(rp, 0)*2 + 8*ns if False else 0
                if na or nw or rp or ns: break
            z = [m for o, m in en if o in (4, 0x15, 3, 0xc)]
            if z: G_.append((len(z), a, nm, collections.Counter(z).most_common(4)))
            per.update(z)
    G_.sort(key=lambda x: -x[0]); print(len(G_), 'groups with enemies; sizes', np.percentile([g[0] for g in G_], [50, 75, 90, 99])); [print(g) for g in G_[:10]]; print(per.most_common(12))
