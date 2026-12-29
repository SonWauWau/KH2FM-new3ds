"""the packets of channel 2 (graphics chip) of a recorded picture, one line per draw or copy. gs2d.py GFX PICTURE"""
import sys, os, struct, collections; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gfx
PSM = {0: 'CT32', 1: 'CT24', 2: 'CT16', 10: 'CT16S', 0x13: 'T8', 0x14: 'T4', 0x1b: 'T8H', 0x24: 'T4HL', 0x2c: 'T4HH', 0x30: 'Z32', 0x31: 'Z24', 0x32: 'Z16', 0x3a: 'Z16S'}
class GS:
    def __init__(s): s.r = {}; s.img = 0; s.v = []; s.out = []; s.kick = 0; s.last = None; s.box = None
    def flush(s):
        if s.last: s.out.append(s.last + f' : {s.kick} corners, x {s.box[0]:.1f}..{s.box[2]:.1f} y {s.box[1]:.1f}..{s.box[3]:.1f} z {s.z} col {s.c}')
        s.last = None; s.kick = 0; s.box = None
    def reg(s, a, v):
        s.r[a] = v
        if a in (4, 5, 0xC, 0xD):
            pr = s.r.get(0, 0); c = pr >> 9 & 1; f = s.r.get(0x4C + c, 0); t = s.r.get(6 + c, 0); o = s.r.get(0x18 + c, 0); x = ((v & 0xFFFF) - (o & 0xFFFF)) / 16; y = ((v >> 16 & 0xFFFF) - (o >> 32 & 0xFFFF)) / 16
            tx = f"tex {t & 0x3FFF:04x} w{(t >> 14 & 63) * 64} {PSM.get(t >> 20 & 63)} {1 << (t >> 26 & 15)}x{1 << (t >> 30 & 15)} tcc{t >> 34 & 1} fn{t >> 35 & 3} clut {t >> 37 & 0x3FFF:04x} {PSM.get(t >> 51 & 15)} csa{t >> 56 & 31} cld{t >> 61 & 7}" if pr & 16 else 'no texture'
            k = f"  draw prim {pr & 7}{'F' if pr & 0x100 else ''}{'f' if pr & 32 else ''} frame {f & 0x1FF:03x} {PSM.get(f >> 24 & 63)} mask {f >> 32:08x} {tx} blend {(s.r.get(0x42 + c, 0) & 0xFF) if pr & 64 else 0:02x}/{s.r.get(0x42 + c, 0) >> 32 & 255:02x} test {s.r.get(0x47 + c, 0):05x} z{s.r.get(0x4E + c, 0) >> 32 & 1} clamp {s.r.get(8 + c, 0):x} tex1 {s.r.get(0x14 + c, 0) >> 5 & 15:x}"
            if k != s.last: s.flush(); s.last = k; s.box = [x, y, x, y]
            s.kick += 1; s.box = [min(s.box[0], x), min(s.box[1], y), max(s.box[2], x), max(s.box[3], y)]; s.z = v >> 32; s.c = f"{s.r.get(1, 0) & 0xFFFFFFFF:08x}"
        if a == 0x53: s.flush(); b = s.r.get(0x50, 0); w = s.r.get(0x52, 0); p = s.r.get(0x51, 0); s.out.append(f"  COPY dir {v & 3} to {b >> 32 & 0x3FFF:04x} w{(b >> 48 & 63) * 64} {PSM.get(b >> 56 & 63)} at {p >> 32 & 0x7FF},{p >> 48 & 0x7FF} size {w & 0xFFF}x{w >> 32 & 0xFFF}" + (f" from {b & 0x3FFF:04x}" if v & 3 == 2 else ''))
    def feed(s, d):
        o = 0; n = len(d)
        while o < n:
            if s.img: k = min(s.img, (n - o) // 16); s.img -= k; o += 16 * k; continue
            lo, hi = struct.unpack_from('<QQ', d, o); o += 16; cnt = lo & 0x7FFF; fl = lo >> 58 & 3; nr = (lo >> 60 & 15) or 16
            if lo >> 46 & 1 and fl == 0: s.flush(); s.reg(0, lo >> 47 & 0x7FF)
            if fl >= 2: s.img = cnt; continue
            for i in range(cnt):
                for k in range(nr):
                    rg = hi >> (4 * k) & 15
                    if fl == 0:
                        if o + 16 > n: return
                        a, b = struct.unpack_from('<QQ', d, o); o += 16
                        if rg == 14: s.reg(b & 255, a)
                        elif rg == 1: s.reg(1, (a & 255) | (a >> 32 & 255) << 8 | (b & 255) << 16 | (b >> 32 & 255) << 24)
                        elif rg == 2: s.reg(2, a)
                        elif rg == 3: s.reg(3, (a & 0x3FFF) | (a >> 32 & 0x3FFF) << 16)
                        elif rg in (4, 5): s.reg((12 if rg == 4 else 13) if b >> 47 & 1 else rg, (a & 0xFFFF) | (a >> 32 & 0xFFFF) << 16 | (((b >> 4 & 0xFFFFFF)) << 32 if rg == 4 else (b & 0xFFFFFFFF) << 32))
                        else: s.reg(rg, a)
                    else:
                        a, = struct.unpack_from('<Q', d, o + 8 * (i * nr + k)); s.reg(rg, a) if rg != 15 else None
            if fl == 1: o += (8 * cnt * nr + 15) & ~15
if __name__ == '__main__':
    G = GS(); P = int(sys.argv[2]); k = 0
    for t in gfx.load(sys.argv[1]):
        if t['ch'] != 2:
            if t['picture'] == P and t['ch'] == 1: G.flush(); print('\n'.join(G.out)); G.out = []; print(f"== list {t['tadr']:x} {len(t['pieces'])} pieces")
            continue
        for p in t['pieces']: G.feed(p[2])
        if t['picture'] == P: G.flush(); [print(x) for x in G.out]; 
        G.flush(); G.out = []
