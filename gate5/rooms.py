#!/usr/bin/env python3
"""Which rooms have fights: for each room and each fight program ("btl") the enemies its spawn tables hold, straight from the owner's disc. rooms.py [WORLD..]"""
import sys, os, struct, collections
sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3')); import kh2fs as K
W = sys.argv[1:] or 'tt hb bb he al mu po lk ca nm lm tr eh dc di wi'.split()
b = K.read('00objentry.bin'); n = struct.unpack_from('<I', b, 4)[0]; OBJ = {}
for i in range(n):
    r = b[8 + 96*i:8 + 96*(i+1)]; OBJ[struct.unpack_from('<I', r)[0]] = (r[4], r[8:40].split(b'\0')[0].decode('latin1'))
def spawns(s):
    o = []; t, c = struct.unpack_from('<II', s); at = 8
    for _ in range(c):
        typ, fl, ident, ne, na, nw, nret, nsig = struct.unpack_from('<BBHHHHHH', s, at)[:8]; at += 0x2C      # head of a spawn group
        for k in range(ne): o.append(struct.unpack_from('<I', s, at + 0x40*k)[0])
        at += 0x40*ne + 0x40*na + (0x20)*nw*0
        return o, (ne, na, nw, nret, nsig, len(s) - at)
    return o, None
def progs(s):
    at = 0; o = []
    while at + 4 <= len(s):
        p, l = struct.unpack_from('<HH', s, at)
        if p == 0xffff: break
        q = at + 4; ops = []
        while q < at + l: op, na = struct.unpack_from('<HH', s, q); ops.append((op, s[q+4:q+4+4*na])); q += 4 + 4*na
        o.append((p, ops)); at += l
    return o
for w in W:
    for r in range(64):
        f = f'ard/{w}{r:02x}.ard'; f = f if K.has(f) else f'ard/{w}{r:02d}.ard'
        if not K.has(f): continue
        try: e = K.bar(K.read(f))
        except AssertionError: continue
        sp = {}
        for t, nm, d in e:
            if t == 0x0c and len(d) > 8:
                c = collections.Counter(); at = 0
                for q in range(8, len(d) - 0x3f, 4):          # an enemy is a known object number followed by three sane floats and a spawn type
                    i = struct.unpack_from('<I', d, q)[0]
                    if i in OBJ and OBJ[i][0] in (3, 4, 12, 21) and all(abs(x) < 50000 and (x == 0 or abs(x) > 1e-3) for x in struct.unpack_from('<3f', d, q + 4)): c[OBJ[i][1]] += 1
                sp[nm] = c
        for t, nm, d in e:
            if nm != 'btl': continue
            for p, ops in progs(d):
                c = collections.Counter(); m = ''
                for op, a in ops:
                    if op in (0, 2, 9):
                        for z in range(0, len(a), 4): c += sp.get(a[z:z+4].rstrip(b'\0').decode('latin1'), collections.Counter())
                    if op == 3: c += sp.get(a[4:8].rstrip(b'\0').decode('latin1'), collections.Counter())
                    if op == 0x15: m = a[4:].split(b'\0')[0].decode('latin1')
                if sum(c.values()) >= 4 or m: print(f, f'btl {p:x}', m, sum(c.values()), dict(c.most_common(6)))
