import kh2fs as K, kh2geo as G, struct, sys, numpy as np, json
from multiprocessing import Pool
def one(n):
    K._f = open(K.ISO, 'rb')
    try: B = K.bar(K.read(n))
    except AssertionError as e: return n, 'no bar'
    r = {}
    for k, (t, nm, d) in enumerate(B):
        if t == 4 and nm in ('MAP', 'SK0', 'SK1', 'BOB') and len(d) > 0x90 and struct.unpack_from('<I', d, 0x90)[0] == 2:
            try: ps, h = G.room(d)
            except Exception as e: return n, f'{nm}: {type(e).__name__} {e}'
            T = next((x for tt, a, x in B[k+1:k+2] if tt == 7), None); tx = struct.unpack_from('<9i', T) if T else [0]*9
            r[nm] = dict(tris=sum(len(p['tri']) for p in ps), polys=sum(p['polys'] for p in ps), parts=len(ps), alpha=sum(len(p['tri']) for p in ps if p['alpha'] or p['trans']), addsub=sum(p['add'] | p['sub'] for p in ps), spec=sum(p['spec'] for p in ps), verts=sum(len(p['pos']) for p in ps), tex=tx[3], pix=tx[8]-tx[7], uvsc=sum(p['uvsc'] > 0 for p in ps))
    r['bob'] = sum(1 for t, nm, d in B if nm == 'BOB' and t == 4); return n, r
if __name__ == '__main__':
    ms = [x for x in K.names() if x.endswith('.map')]
    with Pool(14) as P: res = P.map(one, ms, 2)
    bad = [r for r in res if isinstance(r[1], str)]; print(len(bad), 'not read', bad[:12]); ok = [(n, r) for n, r in res if not isinstance(r, str) and 'MAP' in r]; print(len(ok), 'rooms')
    json.dump(dict(ok), open(K.R + 'build/gate3/rooms.json', 'w'))
    print('polygon count in the file equals ours in', sum(r['MAP']['tris'] == r['MAP']['polys'] for n, r in ok), 'rooms; close', sum(abs(r['MAP']['tris'] - r['MAP']['polys']) < 50 for n, r in ok))
    ok.sort(key=lambda x: -x[1]['MAP']['tris']); t = np.array([r['MAP']['tris'] for n, r in ok]); print('triangles: median', np.median(t), 'top 10%', np.percentile(t, 90), 'max', t.max())
    for n, r in ok[:14] + ok[len(ok)//2:len(ok)//2+3]: print(n, {k: v for k, v in r['MAP'].items()}, 'sky', r.get('SK0', {}).get('tris'), 'bob', r['bob'])
    for q in ('hb08', 'hb09', 'hb02', 'tt08', 'tt06', 'tt07', 'wi', 'he09'): print([(n[-8:-4], r['MAP']['tris'], r['MAP']['tex']) for n, r in ok if q in n][:8])
