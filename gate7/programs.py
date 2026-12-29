"""All programs of all rooms (map, fight, event) as jumps for trip.py: SET="$(python3 gate7/programs.py [btl|evt|all] [worlds...])". With -l: a list to read"""
import sys, struct, re, os; sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate3')]; import kh2fs as K
W = 'zz es tt di hb bb he al mu po lk lm dc wi nm wm ca tr eh'.split()
def ids(d):
    o = {}; p = 0
    while p + 4 <= len(d):
        i, l = struct.unpack_from('<HH', d, p)
        if i == 0xFFFF or l == 0: break
        o[i] = d[p + 4:p + l]; p += l
    return o
def rooms():
    N = set(K.names())
    for n in sorted(N):
        if re.fullmatch(r'ard/\w\w\d\d\.ard', n) and n[4:6] in W and f'map/jp/{n[4:8]}.map' in N:      # 11 rooms have no map on the disc: leftovers
            B = K.bar(K.read(n)); yield n[4:8], {m: ids(next((d for t, k, d in B if t == 13 and k == m), b'')) for m in ('map', 'btl', 'evt')}
if __name__ == '__main__':
    a = [x for x in sys.argv[1:] if x != '-l']; kind = a[0] if a else 'all'; ws = a[1:]; o = []; c = [0, 0, 0]
    for n, p in rooms():
        if ws and n[:2] not in ws: continue
        c = [x + len(p[m]) for x, m in zip(c, ('map', 'btl', 'evt'))]
        for i in sorted(set().union(*p.values()) if kind == 'all' else p[kind]):
            if i: o.append((n, [f'{i:x}' if i in p[m] else 'ffff' for m in ('map', 'btl', 'evt')]))
    if '-l' in sys.argv: print(len(o), 'jumps; programs for map, fight, event:', c)
    else: print(';'.join(f'{W.index(n[:2]):x} {int(n[2:]):x} 0 ' + ' '.join(v) for n, v in o))
