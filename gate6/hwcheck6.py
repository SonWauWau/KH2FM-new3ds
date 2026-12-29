"""every converted model (.k6) against the rules of the real graphics chip: sizes, indices, bone places, no broken numbers"""
import struct, sys, os, glob, numpy as np
R = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser('~/kh2-3ds/build/gate6room/romfs/m/'); BPP = {0: 32, 2: 16, 3: 16, 4: 16, 12: 4, 13: 8}; bad = nd = nt = ns = 0
def no(f, *w):
    global bad; bad += 1; print('BAD', os.path.basename(f), *w) if bad < 20 else None
for f in sorted(glob.glob(R + '/*.k6')):
    b = open(f, 'rb').read(); h = struct.unpack_from('<32I', b); kind, nb_, parts = h[1:4]; (ntex, tO), (ndr, dO), (nr, rO), (nid, iO), (nm, mO), (nvb, vO), (nib, bO), (ntd, xO) = [(h[4+2*i], h[5+2*i]) for i in range(8)]
    if h[0] != 0x374c364b or any(o % 128 for o in (vO, bO, xO)): no(f, 'head')
    for i in range(ntex):
        w, he, fm, lv, ru, rv, off, sz = struct.unpack_from('<HHBBBBII', b, tO + 16*i); nt += 1; want = sum((w >> l)*(he >> l)*BPP.get(fm, 0)//8 for l in range(lv + 1))
        if w & w-1 or he & he-1 or min(w, he) < 8 or max(w, he) > 1024 or min(w, he) >> lv < 8 or fm not in BPP or want != sz or off % 128 or off + sz > ntd: no(f, 'texture', i, w, he, fm, lv, sz, want)
    for i in range(ndr):
        o = dO + 104*i; al, sc, tx, cu, pr, nb, vb, nv, r0, nrg = struct.unpack_from('<BBHBBHIIII', b, o); fl = np.frombuffer(b, '<f4', 8, o + 24); bo = np.frombuffer(b, '<u2', 24, o + 56); nd += 1; st = 24 if sc == 2 else 16; at = None
        if vb + st*nv > nvb: no(f, 'draw', i, 'too long'); continue
        v = np.frombuffer(b, '<i2', nv*st//2, vO + vb).reshape(-1, st//2)
        if sc not in (0, 1, 2, 4) or tx >= ntex or vb % 16 or not nrg or not np.isfinite(fl).all() or np.abs(fl).max() > 1e7: no(f, 'draw', i, tx, vb, nv, nrg)
        if sc == 2:      # corners on up to four bones: numbers of rows, weights 255 in all, a rest pose for every bone
            q = np.frombuffer(b, 'u1', nv*24, vO + vb).reshape(-1, 24); bi, wt = q[:, 16:20], q[:, 20:24].astype(int)
            if kind != 3 or nb < 1 or nb > 24 or bo[:nb].max() >= nb_ or bi.max() >= nb*3 or (bi % 3).any() or (wt.sum(1) != 255).any() or h[20] != nb_ or not np.isfinite(np.frombuffer(b, '<f4', nb_*12, h[21])).all(): no(f, 'draw', i, 'joints', nb, bi.max())
        elif kind == 3 and nb_ and (nb < 1 or nb > 24 or v[:, 3].min() < 0 or v[:, 3].max() >= nb or bo[:nb].max() >= nb_): no(f, 'draw', i, 'bones', nb, v[:, 3].max())
        for r in range(r0, r0 + nrg):
            p, _, first, n = struct.unpack_from('<HHII', b, rO + 12*r); ix = np.frombuffer(b, '<u2', n, bO + 2*first)
            if not n or n % 3 or ix.max() >= nv or first + n > nib or p >= parts: no(f, 'draw', i, 'range', r, n)
            if at is not None and first != at: no(f, 'draw', i, 'range', r, 'does not follow the one before')
            at = first + n
    if h[22]:      # eyes and mouths: every piece lies inside a texture, every picture has all of them
        for k in range(h[22]):
            a, by, n, pc, first, index = struct.unpack_from('<iIHHII', b, h[23] + 20*k); ns += n
            pcs = np.frombuffer(b, '<u4', 2*pc, h[25] + 8*first).reshape(-1, 2); ix = np.frombuffer(b, '<u2', n*pc, h[27] + 2*index).reshape(n, pc)
            if first + pc > h[24] or index + n*pc > h[26] or (pcs[:, 0] % 32).any() or not np.isin(pcs[:, 1], (32, 64)).all() or (pcs.sum(1) > ntd).any() or (ix.astype(int)*32 + pcs[:, 1][None] > h[28]).any(): no(f, 'face', k)
print(f'{ns} pictures of eyes and mouths, {nd} draws, {nt} textures checked, {bad} bad'); sys.exit(bad > 0 or not nd)
