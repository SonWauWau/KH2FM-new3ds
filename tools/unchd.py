"""Unpacks a CHD (version 5, DVD) into an ISO. Own reader after the description of the format in MAME (chd.cpp, huffman.cpp); every piece is checked against its CRC. usage: unchd.py IN.chd OUT.iso"""
import sys, struct, zlib, lzma, collections, time
from multiprocessing import Pool
class Bits:
    def __init__(s, b): s.b = b; s.p = 0
    def read(s, n):
        if not n: return 0
        a = s.p >> 3; e = (s.p + n + 7) >> 3; v = int.from_bytes(s.b[a:e].ljust(e - a, b'\0'), 'big'); r = v >> (e*8 - s.p - n) & ((1 << n) - 1); s.p += n; return r
def table(num, mx):
    """canonical codes, the long ones first -> for every mx bits: symbol, length"""
    h = [0]*33; at = [0]*33; cur = 0
    for n in num: h[n] += 1
    for l in range(32, 0, -1): at[l] = cur; cur = (cur + h[l]) >> 1
    t = [(0, 0)]*(1 << mx)
    for c, n in enumerate(num):
        if n: v = at[n]; at[n] += 1; k = v << (mx - n); t[k:k + (1 << (mx - n))] = [(c, n)]*(1 << (mx - n))
    return t
def one(B, t, mx): p = B.p; c, n = t[B.read(mx)]; assert n; B.p = p + n; return c
def crc16(d):
    import binascii; return binascii.crc_hqx(d, 0xFFFF)
def read_map(f):
    h = f.read(124); assert h[:8] == b'MComprHD' and h[12:16] == b'\0\0\0\5'; codecs = [h[16+4*i:20+4*i] for i in range(4)]; size, mo, _, hb, _ = struct.unpack('>QQQII', h[32:64]); n = (size + hb - 1)//hb
    f.seek(mo); m = f.read(16); ln = struct.unpack('>I', m[:4])[0]; first = int.from_bytes(m[4:10], 'big'); lb, sb, pb = m[12:15]; B = Bits(f.read(ln)); num = []
    while len(num) < 16:
        x = B.read(4)
        if x != 1: num.append(x)
        else:
            x = B.read(4)
            if x == 1: num.append(1)
            else: num += [x]*(B.read(4) + 3)
    t = table(num, 8); T = bytearray(n); rep = 0; last = 0
    for i in range(n):
        if rep: rep -= 1; T[i] = last; continue
        v = one(B, t, 8)
        if v == 7: rep = 2 + one(B, t, 8); T[i] = last
        elif v == 8: rep = 18 + (one(B, t, 8) << 4); rep += one(B, t, 8); T[i] = last
        else: T[i] = last = v
    out = []; cur = first; me = 0
    for c in T:
        if c <= 3: l = B.read(lb); k = B.read(16); out.append((c, cur, l, k)); cur += l
        elif c == 4: k = B.read(16); out.append((4, cur, hb, k)); cur += hb
        elif c == 5: me = B.read(sb); out.append((5, me, 0, 0))
        elif c == 9: out.append((5, me, 0, 0))
        elif c == 10: me += 1; out.append((5, me, 0, 0))
        else: raise SystemExit('this CHD needs a second one (kind %d)' % c)
    return codecs, size, hb, out
def huff(d, n):
    B = Bits(d); s = [B.read(3)]; st = B.read(3) + 1; c = 0
    for i in range(1, 24):
        if i < st or c == 7: s.append(0)
        else: c = B.read(3); s.append(0 if c == 7 else c)
    t = table(s, 6); num = []; last = 0
    while len(num) < 256:
        v = one(B, t, 6)
        if v: last = v - 1; num.append(last)
        else:
            k = B.read(3) + 2
            if k == 9: k += B.read(8)
            num += [last]*min(k, 256 - len(num))
    t = table(num, 16); v = int.from_bytes(d + b'\0\0\0\0', 'big'); L = len(d)*8 + 32; p = B.p; o = bytearray(n)
    for i in range(n): c, k = t[v >> (L - p - 16) & 0xFFFF]; o[i] = c; p += k
    return bytes(o)
def flac(d, n):
    big = d[:1] == b'B'; B = Bits(d[1:]); need = n//4; ch = [[], []]
    def rice(o, blk):
        w = 4 if B.read(2) == 0 else 5; po = B.read(4); r = []
        for p in range(1 << po):
            k = B.read(w); c = (blk >> po) - (o if p == 0 else 0)
            if k == (1 << w) - 1: k = B.read(5); r += [(x - (1 << k) if k and x >> (k - 1) else x) for x in (B.read(k) for _ in range(c))]; continue
            for _ in range(c):
                q = 0
                while not B.read(1): q += 1
                x = q << k | B.read(k); r.append(x >> 1 ^ -(x & 1))
        return r
    def sg(b): x = B.read(b); return x - (1 << b) if x >> (b - 1) else x
    def sub(blk, b):
        assert not B.read(1); ty = B.read(6); w = 0
        if B.read(1):
            w = 1
            while not B.read(1): w += 1
            b -= w
        if ty == 0: v = [sg(b)]*blk
        elif ty == 1: v = [sg(b) for _ in range(blk)]
        elif 8 <= ty <= 12:
            o = ty - 8; v = [sg(b) for _ in range(o)]; C = ((), (1,), (2, -1), (3, -3, 1), (4, -6, 4, -1))[o]
            for e in rice(o, blk): v.append(e + sum(c*v[-1-i] for i, c in enumerate(C)))
        else:
            assert ty >= 32; o = ty - 31; v = [sg(b) for _ in range(o)]; pr = B.read(4) + 1; sh = sg(5); C = [sg(pr) for _ in range(o)]
            for e in rice(o, blk): v.append(e + (sum(c*v[-1-i] for i, c in enumerate(C)) >> sh))
        return [x << w for x in v]
    while len(ch[0]) < need:
        assert B.read(14) == 0x3FFE; B.read(2); bs = B.read(4); sr = B.read(4); ca = B.read(4); B.read(4); x = B.read(8)
        while x & 0x80 and x & 0x40: B.read(8); x = x << 1 & 0xFF
        blk = 192 if bs == 1 else 576 << (bs - 2) if bs < 6 else B.read(8) + 1 if bs == 6 else B.read(16) + 1 if bs == 7 else 256 << (bs - 8)
        if sr == 12: B.read(8)
        elif sr > 12: B.read(16)
        B.read(8); a = sub(blk, 16 + (ca == 9)); b = sub(blk, 16 + (ca in (8, 10)))
        if ca == 8: b = [i - j for i, j in zip(a, b)]
        elif ca == 9: a = [i + j for i, j in zip(a, b)]
        elif ca == 10:
            m = [(i << 1) | (j & 1) for i, j in zip(a, b)]; a, b = [(i + j) >> 1 for i, j in zip(m, b)], [(i - j) >> 1 for i, j in zip(m, b)]
        B.p = (B.p + 7) & ~7; B.read(16); ch[0] += a; ch[1] += b
    return struct.pack(('>' if big else '<') + '%dh' % (2*need), *[x for p in zip(ch[0][:need], ch[1][:need]) for x in p])
F = [{'id': lzma.FILTER_LZMA1, 'dict_size': 1 << 20, 'lc': 3, 'lp': 0, 'pb': 2}]
def piece(codec, d, n):
    if codec == b'lzma': return lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=F).decompress(d, n)
    if codec == b'zlib': return zlib.decompress(d, -15)
    if codec == b'huff': return huff(d, n)
    if codec == b'flac': return flac(d, n)
    raise SystemExit('unknown packing ' + repr(codec))
def work(a):
    path, codecs, hb, L = a; o = []; bad = []
    with open(path, 'rb') as f:
        for i, (c, at, l, k) in L:
            if c == 5: o.append(None); continue
            f.seek(at); d = f.read(l)
            try: r = d if c == 4 else piece(codecs[c], d, hb)
            except Exception as e: r = b''
            if len(r) != hb or crc16(r) != k: bad.append((i, c)); r = bytes(hb)
            o.append(r)
    return L[0][0], o, bad
if __name__ == '__main__':
    p, out = sys.argv[1:3]; t = time.time(); codecs, size, hb, M = read_map(open(p, 'rb')); bad = [c for c in codecs if c.strip(b'\0') and c not in (b'lzma', b'zlib', b'huff', b'flac')]
    if bad or hb % 2048: raise SystemExit('This .chd is packed in a way I cannot read: ' + (', '.join(c.decode('latin1') for c in bad) or 'pieces of %d bytes' % hb))      # now: in the pool it would wait for ever
    print('pieces', len(M), {(codecs[c].decode() if c < 4 else 'as it is' if c == 4 else 'repeated'): n for c, n in collections.Counter(m[0] for m in M).items()}, flush=True)
    S = 4096; J = ((p, codecs, hb, [(i + j, m) for j, m in enumerate(M[i:i+S])]) for i in range(0, len(M), S)); bad = []; later = []
    with open(out, 'w+b') as g, Pool() as P:
        for a, o, b in P.imap(work, J):
            bad += b; g.seek(a*hb)
            for j, r in enumerate(o):
                if r is None: later.append(a + j); r = bytes(hb)
                g.write(r)
        for i in later: g.seek(M[i][1]*hb); r = g.read(hb); g.seek(i*hb); g.write(r)
        g.truncate(size)
    print('bad pieces', len(bad), bad[:5], '%.0f s' % (time.time() - t))
    if bad: raise SystemExit('This .chd is damaged: %d pieces are wrong' % len(bad))
