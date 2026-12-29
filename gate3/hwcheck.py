"""every converted file against the rules of the real graphics chip (sizes, indices, bone slots, no broken numbers)"""
import struct, sys, os, glob, numpy as np
R = os.path.expanduser('~/kh2-3ds/build/gate3/romfs/'); BPP = {2: 16, 3: 16, 4: 16, 12: 4, 13: 8}; bad = nd = nt = 0
def no(f, *w):
    global bad; bad += 1; print('BAD', os.path.basename(f), *w) if bad < 20 else None
for f in sorted(glob.glob(R + '*.pk')):
    b = open(f, 'rb').read(); h = struct.unpack_from('<17I', b); isroom = h[0] == struct.unpack('<I', b'KR3D')[0]
    for i in range(h[1]):
        w, he, fm, lv, ru, rv, off, sz = struct.unpack_from('<HHBBBBII', b, h[2] + 16*i); nt += 1; want = sum((w >> l)*(he >> l)*BPP.get(fm, 0)//8 for l in range(lv + 1))
        if w & w-1 or he & he-1 or min(w, he) < 8 or max(w, he) > 1024 or min(w, he) >> lv < 8 or fm not in BPP or want != sz or (h[10] + off) % 128 or off + sz > h[9]: no(f, 'texture', i, w, he, fm, lv, sz, want)
    for i in range(h[3]):
        o = h[4] + 136*i; kd, ps, tx, cu, pr, nb, vo, nv, io, ni = struct.unpack_from('<BBHBBHIIII', b, o); fl = np.frombuffer(b, '<f4', 16, o + 24); bo = np.frombuffer(b, '<u2', 24, o + 88); nd += 1
        ix = np.frombuffer(b, '<u2', ni, h[8] + 2*io); v = np.frombuffer(b, '<i2', nv*8, h[6] + vo).reshape(-1, 8)
        if ni == 0 or ni % 3 or ix.max() >= nv or vo % 16 or vo + 16*nv > h[5] or 2*(io + ni) > h[7]: no(f, 'draw', i, 'sizes', ni, nv)
        if not np.isfinite(fl).all() or (np.abs(fl) > 1e7).any(): no(f, 'draw', i, 'numbers', fl)
        if tx != 0xffff and tx >= h[1]: no(f, 'draw', i, 'texture', tx)
        if tx == 0xffff and kd != 3: no(f, 'draw', i, 'no texture')
        if not isroom and (nb < 1 or nb > 24 or v[:, 3].min() < 0 or v[:, 3].max() >= 3*nb or (v[:, 3] % 3).any() or bo[:nb].max() >= h[13]): no(f, 'draw', i, 'bones', nb)
    if h[14] and not isroom:
        n = sum(struct.unpack_from('<II', b, h[16] + 8*k)[1] for k in range(h[15])); m = np.frombuffer(b, '<f4', n*h[13]*12, h[14])
        if not np.isfinite(m).all() or np.abs(m).max() > 1e5: no(f, 'bone matrices')
print(f'{nd} draws, {nt} textures checked, {bad} bad'); sys.exit(bad > 0)
