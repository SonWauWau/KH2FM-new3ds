"""Reads build/gate4/gfx.bin (GFX="from to"): transfers with their pieces. usage: gfx.py FILE = overview"""
import struct, sys, collections
def load(fn):
    b = open(fn, 'rb').read(); o = 0; out = []
    while o < len(b):
        m, fr, ch, chcr, madr, qwc, tadr, _ = struct.unpack_from('<8I', b, o); assert m == 0x31584647; o += 32; ps = []
        while True:
            ad, t0, t1, t2, t3, n = struct.unpack_from('<6I', b, o); o += 24
            if n == 0xFFFFFFFF: break
            ps.append((ad, (t0, t1, t2, t3), b[o:o + 16 * n])); o += 16 * n
        out.append(dict(picture=fr, ch=ch, chcr=chcr, madr=madr, qwc=qwc, tadr=tadr, pieces=ps))
    return out
if __name__ == '__main__':
    for t in load(sys.argv[1]):
        ids = collections.Counter(p[1][0] >> 28 & 7 for p in t['pieces']); print(t['picture'], 'channel', t['ch'], 'control %x madr %x qwc %x tadr %x' % (t['chcr'], t['madr'], t['qwc'], t['tadr']), len(t['pieces']), 'pieces', sum(len(p[2]) for p in t['pieces']), 'bytes, tags', dict(ids))
