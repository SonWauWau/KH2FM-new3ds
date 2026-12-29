"""uploads and textures of the lists that go straight to the graphics chip: ups.py GFX PICTURE"""
import sys, os, struct, collections, zlib; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gfx
T = [t for t in gfx.load(sys.argv[1]) if t['picture'] == int(sys.argv[2])]; n = 0; reg = {}; seen = collections.OrderedDict(); tex = collections.OrderedDict()
T = [t for t in T if t['ch'] == 2]; d = b''; start = []
for t in T: start.append((len(d), t['pieces'][0][0])); d += b''.join(p[2] for p in t['pieces'])
import bisect; at = [s[0] for s in start]; o = 0
if 1:
    while o + 16 <= len(d):
        i = bisect.bisect_right(at, o) - 1; a, b = struct.unpack_from('<QQ', d, o); o += 16; c = a & 0x7FFF; fl = a >> 58 & 3; nr = (a >> 60) or 16
        if fl >= 2:
            B = reg.get(0x50, 0); R = reg.get(0x52, 0); P = reg.get(0x51, 0); k = ('%x' % (B >> 32 & 0x3FFF), B >> 48 & 63, '%x' % (B >> 56 & 63), R & 0xFFF, R >> 32, P >> 32 & 0x7FF, P >> 48 & 0x7FF, '%x' % start[bisect.bisect_right(at, o) - 1][1], c * 16, '%08x' % zlib.crc32(d[o:o + c * 16])); seen.setdefault(k, []).append(i); o += c * 16; continue
        if fl == 0:
            for l in range(c):
                for r in range(nr):
                    x, y = struct.unpack_from('<QQ', d, o); o += 16; q = b >> (4 * r) & 15
                    if q == 14: reg[y & 0x7F] = x; q = y & 0x7F; v = x
                    else: v = x
                    if q == 6: reg[6] = v
                    if q in (4, 5, 0xC, 0xD) and q != 14: tex.setdefault((reg.get(6, 0), reg.get(0x42, 0), reg.get(0x47, 0), reg.get(0x4C, 0) & 0x1FF, reg.get(8, 0), reg.get(0x14, 0)), []).append(i)
        elif fl == 1: o += (c * nr + 1) // 2 * 16
tot = 0; uniq = {}
for k, v in seen.items(): print('upload to %s width %d format %s size %dx%d at %d,%d from %s %d bytes %s' % k, 'transfers', v[:8], len(v)); tot += k[8] * len(v); uniq[k[7], k[8]] = k[8]
print(tot, 'bytes,', sum(uniq.values()), 'different')
for k, v in tex.items(): x = k[0]; print('texture %x width %d format %x %dx%d tcc %d fn %d clut %x fmt %x csm %d csa %d cld %d | alpha %x test %x frame %x clamp %x tex1 %x |' % (x & 0x3FFF, x >> 14 & 63, x >> 20 & 63, 1 << (x >> 26 & 15), 1 << (x >> 30 & 15), x >> 34 & 1, x >> 35 & 3, x >> 37 & 0x3FFF, x >> 51 & 15, x >> 55 & 1, x >> 56 & 31, x >> 61, k[1], k[2], k[3], k[4], k[5]), len(v), 'corners, transfers', v[0], v[-1])
