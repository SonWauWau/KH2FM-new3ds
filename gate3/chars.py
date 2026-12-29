import kh2fs as K, kh2geo as G, kh2tex as T, kh2anim as A, conv, soft, numpy as np, sys, struct
def load(n):
    B = K.bar(K.read(f'obj/{n}.mdlx')); return G.character(next(d for t, a, d in B if t == 4)), *T.textures(next(d for t, a, d in B if t == 7))
def motions(n):
    out = {}
    for k, (t, nm, d) in enumerate(K.bar(K.read(f'obj/{n}.mset'))):
        if t == 17 and len(d):
            for tt, a, x in K.bar(d):
                if tt == 9 and len(x) > 0x90:
                    try: out[k, nm] = A.Motion(x)
                    except AssertionError: pass
    return out
def soup(m, W, off=(0, 0, 0), sub=0, turn=0.):
    imgs = []; out = []; c, s = np.cos(turn), np.sin(turn); R = np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])
    for t in m[1]: im, su, sv, ou, ov, ru, rv = conv.cut(t); imgs.append((im, ru, rv, 0, (su, sv, ou, ov)))
    for p in m[0][sub]['parts']:
        P = np.array([G.corner_pos(q[0], W) for q in p['corners']]) @ R + np.array(off); U = np.array([q[1] for q in p['corners']]); C = np.array([q[2] for q in p['corners']]); t = max(p['tex'], 0)
        if len(p['tri']): out.append((0, 2 if p['flags'] & 1 else 1 if imgs[t][0][..., 3].min() < 250 else 0, t, imgs[t][4], P[p['tri']], U[p['tri']], C[p['tri']], False))
    return out, imgs
if __name__ == '__main__':
    pics = []
    for n in sys.argv[2:]:
        n, *sel = n.split(':'); m = load(n); mo = motions(n) if K.has(f'obj/{n}.mset') else {}; keys = list(mo); k = keys[int(sel[0])] if sel and keys else (keys[0] if keys else None); b = m[0][0]['bones']
        if not sel: print(n, len(b), 'bones', len(m[1]), 'tex', [(a, mo[a].frames, mo[a].nt - mo[a].nb, mo[a].nco, round(mo[a].fps)) for a in keys[:26]])
        W = mo[k].world(b, mo[k].frames*float(sel[1]) if len(sel) > 1 else 0) if k else G.pose([x[0] for x in b], *[np.array([x[i] for x in b]) for i in (1, 2, 3)]); s, im = soup(m, W); P = np.concatenate([q[4].reshape(-1, 3) for q in s]); lo, hi = P.min(0), P.max(0); mid = (lo + hi)/2; r = np.linalg.norm(hi - lo)*.75; pics.append(soft.draw(s, im, mid + np.array([.45, .25, .9])*r*1.7, mid, (0, 1, 0), w=240, h=288, fov=.75)); print(n, k, 'box', lo.round(), hi.round())
    T.png(conv.O + sys.argv[1], np.concatenate(pics, 1))
