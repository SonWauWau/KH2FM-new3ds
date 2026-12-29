"""Addresses that PS2Recomp has worked out itself (READ32(0x...)): the same as the instructions say? Follows the base register back through straight code."""
import re, glob, os, collections
R = os.path.expanduser('~/kh2-3ds/generated/'); C = collections.Counter(); bad = []
def writes(w):
    op = w >> 26; rt = w >> 16 & 31; rd = w >> 11 & 31
    if op in (0, 28): return rd
    if op in (8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27, 30, *range(32, 40), 55): return rt
    if op == 17 and w >> 21 & 31 in (0, 2) or op == 18 and w >> 21 & 31 in (1, 2) or op == 16 and w >> 21 & 31 == 0: return rt
    return 0
def value(I, i, r, d=0):
    if r == 0: return 0
    if d > 40: return None
    for j in range(i - 1, max(-1, i - 400), -1):
        a, w, lab = I[j]
        if lab: return None
        op = w >> 26
        if op in (2, 3) or op == 0 and w & 63 in (8, 9) or op == 1 and w >> 16 & 31 >= 16: return None
        if writes(w) == r:
            rs, im = w >> 21 & 31, w & 0xFFFF; s = im - 0x10000 if im > 0x7FFF else im
            if op == 15: return im << 16
            if op in (9, 13): v = value(I, j, rs, d + 1); return None if v is None else (v + s if op == 9 else v | im) & 0xFFFFFFFF
            if op == 0 and w & 63 in (33, 45, 37): x, y = value(I, j, rs, d + 1), value(I, j, w >> 16 & 31, d + 1); return None if None in (x, y) else (x | y if w & 63 == 37 else x + y) & 0xFFFFFFFF
            return None
    return None
for m in ('main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title'):
    for p in glob.glob(f'{R}{m}/*_0x*.cpp'):
        if 'gap_00367080' in p: continue
        I = []; T = []; lab = False
        for l in open(p):
            if re.match(r'label_\w+:', l): lab = True
            elif q := re.match(r'\s*// (0x\w+): (0x\w+)  ', l): I.append((int(q[1], 16), int(q[2], 16), False)); T.append([]); I[-2:-1] = [(*I[-2][:2], lab or I[-2][2])] if len(I) > 1 and lab else I[-2:-1]; lab = False
            elif T: T[-1].append(l)
        for i, (a, w, _) in enumerate(I):
            t = ''.join(T[i]); q = re.search(r'(?:READ|WRITE|Load|Store)\d+\((?:rdram, ctx, )?(0x[0-9A-Fa-f]+)u?', t)
            if not q: continue
            im = w & 0xFFFF; b = value(I, i, w >> 21 & 31)
            if b is None: C['base not found'] += 1; continue
            e = (b + (im - 0x10000 if im > 0x7FFF else im)) & 0xFFFFFFFF
            if e == int(q[1], 16): C['right'] += 1
            else: C['WRONG'] += 1; bad.append((os.path.basename(p), hex(a), q[1], hex(e)))
print(dict(C)); print(bad[:10])
