"""All fights of the game out of the disc: which room, which programs, who fights, who is with Sora, and after which story flag the story table sets them.
usage: fights.py [worlds...]  prints a table;  import: fights() -> list of dicts. Used by gate7/arena.py"""
import sys, os, re, struct, functools; sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate3'), os.path.dirname(os.path.abspath(__file__))]; import kh2fs as K
W = 'zz es tt di hb bb he al mu po lk lm dc wi nm wm ca tr eh'.split(); FOE = {3: 'boss', 4: 'foe', 0xC: 'boss', 0x15: 'foe'}
u16 = lambda d, o: struct.unpack_from('<H', d, o)[0]; s16 = lambda d, o: struct.unpack_from('<h', d, o)[0]; u32 = lambda d, o: struct.unpack_from('<I', d, o)[0]
@functools.lru_cache(None)
def objects():
    b = K.read('00objentry.bin'); n = u32(b, 4); return {u32(b, 8 + i * 96): (b[8 + i * 96 + 4], b[16 + i * 96:48 + i * 96].split(b'\0')[0].decode('latin1')) for i in range(n)}
def ids(d):
    o = {}; p = 0
    while p + 4 <= len(d):
        i, l = struct.unpack_from('<HH', d, p)
        if i == 0xFFFF or l == 0: break
        o[i] = d[p + 4:p + l]; p += l
    return o
def commands(d, base=0):
    """(op, bytes, entrance or None)"""
    p = 0
    while p + 4 <= len(d):
        op, n = struct.unpack_from('<HH', d, p)
        if op == 0xFFFF: break
        a = d[p + 4:p + 4 + 4 * n]; p += 4 + 4 * n
        if op == 0x1C: yield from ((o, x, u32(a, 0)) for o, x, _ in commands(a[4:]))
        else: yield op, a, None
def settings(a):
    """of one AreaSettings: (name, values)"""
    p = 4
    while p + 2 <= len(a):
        op = u16(a, p); p += 2
        if op == 0: yield 'event', (u16(a, p), a[p + 2:p + 6].split(b'\0')[0].decode('latin1')); p += 6
        elif op == 1: yield 'jump', struct.unpack_from('<7h', a, p); p += 14
        elif op == 6: n = u16(a, p); p += 2 + 4 * n
        elif op in (2, 3, 4, 5, 7, 8): yield {2: 'flag', 3: 'menu', 4: 'member'}.get(op, 'x'), u16(a, p); p += 2
        else: return
def spawns(d):
    """characters of a spawn file"""
    if u32(d, 0) != 2: return []
    p = 8; o = []
    for _ in range(u32(d, 4)):
        if p + 0x2C > len(d): break
        ne, na, nw = struct.unpack_from('<HHH', d, p + 4); nr = u16(d, p + 0xA); ns = u32(d, p + 0xC); p += 0x2C
        for _ in range(ne): o.append((u32(d, p), struct.unpack_from('<3f', d, p + 4))); p += 0x40
        p += 0x40 * na
        for _ in range(nw): c = u16(d, p + 2); p += 8 + 12 * c
        p += 0x10 * nr + 8 * ns
    return o
def starts(d):
    """where the party can start in a spawn file: None = always, else only for whoever comes in by this entrance"""
    if len(d) < 8 or u32(d, 0) != 2: return set()
    p = 8; o = set()
    for _ in range(u32(d, 4)):
        if p + 0x2C > len(d): break
        ne, na, nw = struct.unpack_from('<HHH', d, p + 4); nr = u16(d, p + 0xA); ns = u32(d, p + 0xC); p += 0x2C
        for _ in range(ne):
            if u32(d, p) == 0x236: o.add(d[p + 0x1D] if d[p + 0x1C] == 1 else None)
            p += 0x40
        p += 0x40 * na
        for _ in range(nw): p += 8 + 12 * u16(d, p + 2)
        p += 0x10 * nr + 8 * ns
    return o
@functools.lru_cache(None)
def rooms():
    import pickle; c = os.path.expanduser('~/kh2-3ds/build/ard.pickle')      # reading all rooms takes a minute: kept
    if os.path.exists(c): return pickle.load(open(c, 'rb'))
    N = set(K.names()); r = {}
    for n in sorted(N):
        if re.fullmatch(r'ard/\w\w\d\d\.ard', n) and n[4:6] in W and f'map/jp/{n[4:8]}.map' in N:
            B = K.bar(K.read(n)); r[n[4:8]] = ({m: ids(next((d for t, k, d in B if t == 13 and k == m), b'')) for m in ('map', 'btl', 'evt')}, {k: d for t, k, d in B if t == 12})
    pickle.dump(r, open(c, 'wb')); return r
@functools.lru_cache(None)
def names(w):
    """the makers' own list of story steps, in the order of the story: [(flag in the world, name)]"""
    f = f'dbg/progress-{w}.dbg'
    if f not in K.names(): return []
    b = K.read(f); return [(u32(b, i) & 0x3FF, b[i + 4:i + 36].split(b'\0')[0].decode('latin1')) for i in range(4, len(b) - 35, 36)]
@functools.lru_cache(None)
def progress():
    """world -> [(flag, {room number: (map, btl, evt)} after it)] in the order of the story"""
    o = {}
    for t, k, d in K.bar(K.read('00progress.bin')):
        if t != 2 or k not in W: continue
        n = 0; first = len(d)
        while 2 * n < first: q = u16(d, 2 * n); first = min(first, q or first); n += 1      # the table of pointers ends where the first program begins
        now = {}; L = []; order = [f for f, _ in names(k) if f < n]; order += [f for f in range(n) if f not in order]
        for f in order:
            p = u16(d, 2 * f)
            while p and p + 2 <= len(d):
                op, c = d[p], d[p + 1]
                if op == 0: break
                a = struct.unpack_from(f'<{c}H', d, p + 2) if p + 2 + 2 * c <= len(d) else (); p += 2 + 2 * c
                if op == 1:
                    for i in range(0, len(a) - 3, 4): q = now.get(a[i], (0, 0, 0)); now[a[i]] = tuple(q[j] if a[i + 1 + j] == 0xFFFF else a[i + 1 + j] for j in range(3))
            L.append((f, dict(now)))
        o[k] = L
    return o
def fights(worlds=None):
    R = rooms(); P = progress(); O = objects(); out = []
    big = {v[1] for v in O.values() if v[0] in (3, 0xC)}
    jumps = {}      # (room, localset) -> flag known to the program that jumps there
    for n, (p, _) in R.items():
        for m in p:
            for i, d in p[m].items():
                for op, a, _e in commands(d):
                    if op == 0xC:
                        s = list(settings(a)); fl = [v for k, v in s if k == 'flag']
                        for k, v in s:
                            if k == 'jump' and 0 <= v[2] < len(W) and v[5] > 0: jumps.setdefault((f'{W[v[2]]}{v[3]:02d}', v[5]), []).append((n, m, i, fl, v[4]))
    for n, (p, sp) in R.items():
        if worlds and n[:2] not in worlds: continue
        for i, d in p['btl'].items():
            who = {}; ms = None; lvl = None; ent = None
            for op, a, e in commands(d):
                if op in (0, 9): names = [a[:4]]
                elif op == 2: names = [a[j:j + 4] for j in range(0, len(a), 4)]
                elif op == 3: names = [a[4:8]]
                else: names = []
                for x in names:
                    f = sp.get(x.split(b'\0')[0].decode('latin1'))
                    for ob, _pos in spawns(f) if f else []:
                        t = O.get(ob & 0xFFFF)
                        if t and t[0] in FOE: who[t[1]] = who.get(t[1], 0) + 1
                if op == 0x15: ms = a[4:36].split(b'\0')[0].decode('latin1') if len(a) > 8 else a.split(b'\0')[0].decode('latin1'); ent = e if ent is None else ent
                if op == 0x1E: lvl = u32(a, 0)
            if not who and not ms: continue
            room = int(n[2:]); st = next(((f, s[room]) for f, s in P.get(n[:2], []) if room in s and s[room][1] == i), None); j = jumps.get((n, i), [])
            out.append(dict(room=n, btl=i, map=i in p['map'], evt=i in p['evt'], who=who, mission=ms, level=lvl, entrance=ent, story=st, jumps=j, boss=any(x in big for x in who)))
    return out
if __name__ == '__main__':
    F = fights(sys.argv[1:]); c = {}
    for f in F:
        c.setdefault(f['room'][:2], []).append(f)
        if len(sys.argv) > 1: print(f"{f['room']} {f['btl']:x} {'B' if f['boss'] else '-'} mission {f['mission']} story {f['story']} jumps {[(j[0], j[1], hex(j[2]), j[3], j[4]) for j in f['jumps']][:3]} map {f['map']} evt {f['evt']} {dict(list(f['who'].items())[:6])}")
    for w, L in c.items(): print(w, len(L), 'fights;', sum(f['mission'] is not None for f in L), 'with a mission,', sum(f['boss'] for f in L), 'with a boss,', sum(f['story'] is not None for f in L), 'in the story table,', sum(bool(f['jumps']) and not f['story'] for f in L), 'only by a jump,', sum(not f['jumps'] and not f['story'] for f in L), 'neither')
