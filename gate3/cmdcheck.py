"""the graphics commands of one recorded picture (cmd.bin, emulator run) against the rules of the real chip"""
import struct, sys, collections, math
b = open(sys.argv[1] if len(sys.argv) > 1 else '/mnt/c/Users/YOU/kh2_test/azahar/user/sdmc/kh2gate3/cmd.bin', 'rb').read(); w = struct.unpack(f'<{len(b)//4}I', b); R = {}; i = 0; bad = collections.Counter(); draws = 0; tris = 0; ends = 0; seen = collections.Counter(); uni = 0; targets = set()
SZ = [1, 1, 2, 4]; isbad = lambda v: (v >> 23 & 255) == 255
def draw(n):
    global draws, tris; draws += 1; cnt = R.get(0x228, 0); tris += cnt//3
    if not cnt or cnt % 3: bad[f'count {cnt}'] += 1
    fm = R.get(0x201, 0) | R.get(0x202, 0) << 32
    for k in range(12):
        c1, c2 = R.get(0x204 + 3*k, 0), R.get(0x205 + 3*k, 0); nc = c2 >> 28
        if not nc: continue
        size = 0; perm = c1 | (c2 & 0xffff) << 32
        for j in range(nc):
            a = perm >> 4*j & 15; f = fm >> 4*a & 15; e = SZ[f & 3]; size = (size + e - 1)//e*e + e*((f >> 2) + 1)
        st = c2 >> 16 & 255; seen[f'stride {st}, attributes {size}'] += 1
        if st != size or not st: bad['stride'] += 1
    m = R.get(0x2bd, 0) & 0xffff; seen[f'outputs {m:x} total {R.get(0x4f)}'] += 1
    if 0x4f in R and 0x2bd in R and bin(m).count('1') != R[0x4f]: bad['output count'] += 1
    on = R.get(0x80, 0) & 7; sem = {R.get(0x50 + k, 0) >> 8*j & 31 for k in range(R.get(0x4f, 0) & 7) for j in range(4)}; two = bool(R.get(0x80, 0) >> 13 & 1)      # every unit that works needs its place from the vertex program; more units than places: forgotten to switch off (costs time in every draw)
    if bin(on).count('1') > 1: seen['%d texture units' % bin(on).count('1')] += 1
    for u, (a, c) in enumerate(((12, 13), (14, 15), (14, 15) if two else (22, 23))):
        if on >> u & 1 and u and not {a, c} <= sem: bad['texture unit %d on, but the program gives no place for it' % u] += 1
    for u, (rd, ra) in enumerate(((0x82, 0x85), (0x92, 0x95), (0x9a, 0x9d))):
        if R.get(0x80, 0) >> u & 1 and rd not in R: seen['texture set in an earlier picture'] += 1
        elif R.get(0x80, 0) >> u & 1:
            d = R.get(rd, 0); a = R.get(ra, 0)*8
            if not (d & 0x7ff) or not (d >> 16 & 0x7ff): bad['texture without size'] += 1
            if not (0x18000000 <= a < 0x18600000 or 0x20000000 <= a < 0x30000000): bad[f'texture address {a:x}'] += 1
            if a == R.get(0x11d, 0)*8: bad['reads the picture it draws into'] += 1
    if not R.get(0x11d): bad['no colour buffer'] += 1
    vx, vy = R.get(0x68, 0) & 0x3ff, R.get(0x68, 0) >> 16 & 0x3ff; vx -= (vx & 512)*2; vy -= (vy & 512)*2; f24 = lambda v: 0. if not v & 0x7fffff else (1 + (v & 0xffff)/65536)*2.**((v >> 16 & 127) - 63); vw, vh = 2*f24(R.get(0x41, 0)), 2*f24(R.get(0x43, 0)); fw, fh = R.get(0x11e, 0) & 0x7ff, (R.get(0x11e, 0) >> 12 & 0x3ff) + 1     # the place is a signed 10 bit number: -512 to 511
    if vx < 0 or vy < 0 or vx + vw > fw + .01 or vy + vh > fh + .01: bad[f'draws outside its picture: x {vx} y {vy} size {vw:.0f}x{vh:.0f} in {fw}x{fh}'] += 1
    targets.add((R.get(0x11d, 0)*8, R.get(0x11c, 0)*8, R.get(0x11e, 0) & 0x7ff, (R.get(0x11e, 0) >> 12 & 0x3ff) + 1))
while i + 1 < len(w):
    v, h = w[i], w[i+1]; reg = h & 0xffff; mask = h >> 16 & 15; n = h >> 20 & 0xff; inc = h >> 31; ps = [v, *w[i+2:i+2+n]]; i += 2 + n + (n & 1)
    if h == 0 and v == 0: continue
    for k, p in enumerate(ps):
        q = reg + k*inc
        if 0x2c1 <= q <= 0x2c8:
            uni += 1
            if isbad(p): bad['uniform not a number'] += 1
        elif q >= 0x300: bad[f'register {q:x}'] += 1
        elif mask: bm = sum(255 << 8*j for j in range(4) if mask >> j & 1); R[q] = R.get(q, 0) & ~bm | p & bm
        if q in (0x22e, 0x22f): draw(q)
        if q == 0x10 : ends += 1
print(len(w), 'words,', draws, 'draws,', tris, 'triangles,', uni, 'uniform words,', ends, 'list ends'); print(dict(seen)); print('drawn into (colour, depth, width, height):', [tuple(hex(x) if x > 4096 else x for x in t) for t in targets]); print('BAD:', dict(bad) if bad else 'nothing'); sys.exit(bool(bad))
