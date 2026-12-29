"""models in the list of a picture: which file, which parts; and room parts in view that the game does not send. usage: who.py GFX RAM PICTURE"""
import sys, os, struct, collections, bisect; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3'))
import gfx, vif, find, parts, kh2fs as K, kh2geo as G, numpy as np
ram = open(sys.argv[2], 'rb').read(); T = [t for t in gfx.load(sys.argv[1]) if t['ch'] == 1 and t['picture'] == int(sys.argv[3])][0]; C = list(vif.commands(T))
names = sys.argv[4:] or 'P_EX110 W_EX010 N_EX500_RTN N_EX510_RTN N_EX520_RTN N_EX680_TT_PROTECT_RTN H_EX510 H_EX740 H_EX750 H_EX760 F_TT510 F_TT600 F_TT800 PRIZE PRIZE_BOX_YELLOW PRIZE_BOX_RED PRIZE_BOX_BLUE PRIZE_BOX_GREEN'.split()
# vertex packets of every character file: content -> file, sub model, part, packet
def packets(b):
    base = 0x90; out = []; sub = 0
    while True:
        ty, u4, u8, nx, nb, ntex, bo, uo, nc = struct.unpack_from('<iiiihhiii', b, base)
        for k in range(nc):
            fl, tex, x8, _, do, co, dl, _ = struct.unpack_from('<8i', b, base + 32 + 32*k); n, = struct.unpack_from('<i', b, base + co); al = struct.unpack_from(f'<{n}i', b, base + co + 4); o = do + 16; offs = [do]; L = [[]]
            for a in al:
                if a == -1: offs.append(o + 16); o += 32; L.append([])
                else: o += 16; L[-1].append(a)
            for j, (off, mats) in enumerate(zip(offs, L)): q, ctl, adr = struct.unpack_from('<HHI', b, base + off); out.append((sub, k, j, base + (adr & 0x7fffffff), q, mats, fl, tex))
        if not nx: return out
        base += nx; sub += 1
if __name__ == '__main__':
    tab = {}; tot = collections.Counter()
    for n in names:
        for q in [x for x in K.bar(K.read(f'obj/{n}.mdlx')) if x[0] == 4]:
            for p in packets(q[2]): tab.setdefault(q[2][p[3]:p[3] + 64], []).append((n, *p)); tot[n, p[0]] += 1
    cur = None; res = []; unknown = collections.Counter()
    blk = -1
    for c in C:
        if c[0] == 'MSCAL': blk += 1
        if c[0] == 'UNPACK' and c[6] and c[2] & 0x3FF == 0 and c[2] & 0x8000 and c[3] in (4, 5):
            h = tab.get(ram[c[6] - 8:c[6] + 56]) or tab.get(ram[c[6] - 4:c[6] + 60]) 
            if h: res.append((blk, h[0][0], h[0][1], h[0][2], h[0][3], len(set(x[0] for x in h))))
            elif not 0x561de0 <= c[6] < 0x8c0000: unknown[blk, c[6] >> 16] += 1
    s = collections.OrderedDict()
    for b, n, sub, k, j, dup in res: s.setdefault((b, n, sub), []).append((k, j))
    for (b, n, sub), v in s.items(): print('block', b, n, 'sub model', sub, 'packets', len(v), 'of', tot[n, sub], 'parts', sorted(set(k for k, j in v)))
    print('unknown packets', dict(unknown))
    # room parts in view, but not in the list
    base = 0x561de0; d = next(x[2] for x in K.bar(K.read('map/jp/tt07.map')) if x[0] == 4 and x[1] == 'MAP'); P, h = G.room(d); hh, seg = parts.room_parts(d); seg.sort(); keys = [q[0] for q in seg]; inlist = set()
    for c in C:
        if c[0] == 'UNPACK' and base <= c[6] < base + len(d): inlist.add(seg[bisect.bisect_right(keys, c[6] - base) - 1][2])
    M = next(np.frombuffer(c[4], '<f4').reshape(10, 4)[5:9] for c in C if c[0] == 'UNPACK' and c[3] == 10); vis = set(); part = set()
    for k, p in enumerate(P):
        if not len(p['tri']): continue
        q = np.concatenate([p['pos'], np.ones((len(p['pos']), 1))], 1) @ M; w = q[:, 3]; X = q[:, 0] - 2048*w; Y = q[:, 1] - 2048*w
        out = (w < 1).all() or (X < -256*w).all() or (X > 256*w).all() or (Y < -208*w).all() or (Y > 208*w).all()
        if not out: vis.add(k)
        # surely in view: some corner inside the picture
        if ((w > 20) & (abs(X) < 250*w) & (abs(Y) < 200*w)).any(): part.add(k)
    print('room: in the list', len(inlist), 'maybe in view', len(vis), 'surely in view', len(part), '| sent though out of view', len(inlist - vis), '| surely in view but not sent', len(part - inlist))
    flags = lambda k: {q: P[k][q] for q in ('spec', 'vb', 'alt', 'prio', 'trans', 'noshadow', 'uvsc', 'add', 'sub', 'alpha', 'multi', 'dprio', 'phase', 'polys')}
    for k in sorted(part - inlist)[:25]: q = np.concatenate([P[k]['pos'], np.ones((len(P[k]['pos']), 1))], 1) @ M; print('  ', k, 'tex', P[k]['tex'], 'corners', len(q), 'distance', q[:, 3].min().round(), q[:, 3].max().round(), 'box', P[k]['pos'].min(0).round(), P[k]['pos'].max(0).round(), flags(k))
