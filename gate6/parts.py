"""which model parts does the drawing list of a picture name? usage: parts.py GFX RAM PICTURE"""
import sys, os, struct, collections, bisect; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3'))
import gfx, vif, find, kh2fs as K
def room_parts(d):
    base = 0x90; h = struct.unpack_from('<iiiiHHHHII', d, base); out = []
    for k in range(h[4]):
        off, tex, f1, pr, tr, f2, f3, pc = struct.unpack_from('<IhHhhBBh', d, base + 32 + 16*k); o = base + off
        while True:
            q, ctl = struct.unpack_from('<HH', d, o); out.append((o, o + 16 + 16*q, k, tex, f1, pr, tr, f2, f3)); o += 16 + 16*q
            if (ctl >> 12 & 7) >= 2: break
    return h, out
if __name__ == '__main__':
    ram = open(sys.argv[2], 'rb').read(); t = [t for t in gfx.load(sys.argv[1]) if t['ch'] == 1 and t['picture'] == int(sys.argv[3])][0]
    seg = []
    for n, (ty, nm, d) in enumerate(K.bar(K.read('map/jp/tt07.map'))):
        if ty == 4 and nm in ('MAP', 'SK0'):
            a = find.places(ram, d[0x200:])[0] - 0x200; h, ps = room_parts(d); print(nm, hex(a), 'header', h, len(set(p[2] for p in ps)), 'parts', len(ps), 'packets'); seg += [(a + p[0], a + p[1], nm, *p[2:]) for p in ps]
    seg.sort(); keys = [s[0] for s in seg]; seen = collections.OrderedDict(); other = collections.Counter(); last = None
    for c in vif.commands(t):
        if c[0] == 'UNPACK' and c[6]:
            i = bisect.bisect_right(keys, c[6]) - 1
            if i >= 0 and c[6] < seg[i][1]: seen.setdefault((seg[i][2], seg[i][3]), set()).add(seg[i][0])
            else: other[c[6] >> 12] += 1
    tot = collections.Counter((s[2], s[3]) for s in seg); print('parts in the list', collections.Counter(k[0] for k in seen), 'packets', sum(map(len, seen.values()))); print('parts only partly in the list', sum(len(v) != tot[k] for k, v in seen.items())); print('order', list(seen)[:30]); print('elsewhere', [(hex(k << 12), v) for k, v in sorted(other.items())])
