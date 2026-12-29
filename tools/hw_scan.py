"""Finds memory accesses to hardware registers (0x10000000 to 0x1FFFFFFF) that PS2Recomp wrote as ordinary ones: it follows addresses only inside a stretch without labels. On the PC (GM_CHECKED)
they work anyway; the fast form for the 3DS would read ordinary memory. This follows constants through the whole function, over every branch.
usage: hw_scan.py [-v]    prints the places
       hw_scan.py fix     writes them the way PS2Recomp writes the ones it knows (runtime->Load32 ...). Part of tools/regenerate.sh"""
import os, re, sys, glob, struct, functools
from multiprocessing import Pool
R = os.path.expanduser('~/kh2-3ds'); I = re.compile(r'^ *// 0x([0-9a-f]+): 0x([0-9a-f]+)\s+(\S+)', re.M)
def s16(x): return x - 0x10000 if x & 0x8000 else x
def step(w, r):
    """what one instruction does to the known registers: r is a dict register -> 32 bit constant. Everything else it may write becomes unknown"""
    op = w >> 26; rs = w >> 21 & 31; rt = w >> 16 & 31; rd = w >> 11 & 31; sa = w >> 6 & 31; f = w & 63; im = w & 0xFFFF; g = lambda n: 0 if n == 0 else r.get(n); r = dict(r)
    def put(n, v):
        if n: r.pop(n, None) if v is None else r.__setitem__(n, v & 0xFFFFFFFF)
    a, b = g(rs), g(rt)
    if op == 15: put(rt, im << 16)
    elif op in (8, 9, 24, 25): put(rt, None if a is None else a + s16(im))
    elif op == 13: put(rt, None if a is None else a | im)
    elif op == 12: put(rt, None if a is None else a & im)
    elif op == 14: put(rt, None if a is None else a ^ im)
    elif op in (10, 11): put(rt, None)
    elif op == 0:
        if f in (0x20, 0x21, 0x2C, 0x2D): put(rd, None if a is None or b is None else a + b)
        elif f in (0x22, 0x23, 0x2E, 0x2F): put(rd, None if a is None or b is None else a - b)
        elif f == 0x25: put(rd, None if a is None or b is None else a | b)
        elif f == 0: put(rd, None if b is None else b << sa)
        elif f in (8, 0xC, 0xD, 0xF, 0x11, 0x13, 0x18, 0x19) : put(rd, None) if f in (0x18, 0x19) else None
        else: put(rd, None)
    elif op == 28: put(rd, None)
    elif op in (16, 17, 18) and rs in (0, 1, 2): put(rt, None)                 # mfc, dmfc/qmfc2, cfc
    elif op in (*range(32, 40), 26, 27, 30, 55): put(rt, None)                 # loads
    return r
MEM = {32: 1, 33: 2, 34: 4, 35: 4, 36: 1, 37: 2, 38: 4, 39: 4, 26: 8, 27: 8, 55: 8, 30: 16, 49: 4, 54: 16, 40: 1, 41: 2, 42: 4, 43: 4, 44: 8, 45: 8, 46: 4, 63: 8, 31: 16, 57: 4, 62: 16}
def one(p):
    t = open(p).read(); ins = {int(a, 16): int(w, 16) for a, w, n in I.findall(t)}
    if not ins or not any(w >> 26 == 15 and w & 0xFFFF in range(0x1000, 0x2000) for w in ins.values()): return []
    st = {}; W = []; first = None                                          # first: what the real start reached. Code that nothing seems to reach must not spoil it
    def go(a, r):
        if a not in ins or first and a in first: return
        if a not in st: st[a] = r
        else:
            q = {k: v for k, v in st[a].items() if r.get(k) == v}
            if q == st[a]: return
            st[a] = q
        W.append(a)
    top = min(ins); go(int(p.rsplit('_0x', 1)[1][:-4], 16), {}); done = set()
    while W or len(done) < len(ins):
        if not W:                                                              # never reached in this simple picture (jump tables, entries from outside): begin there with nothing known
            left = [a for a in sorted(ins) if a not in st]
            if not left: break
            if first is None: first = set(st)
            go(left[0], {}); continue
        a = W.pop(); done.add(a); w = ins[a]; r = st[a]; op = w >> 26; f = w & 63; rs = w >> 21 & 31; rt = w >> 16 & 31; tg = a + 4 + s16(w & 0xFFFF) * 4
        br = op in (4, 5, 6, 7, 20, 21, 22, 23) or op == 1 and rt in (0, 1, 2, 3, 16, 17, 18, 19) or op in (17, 18) and rs == 8; call = op == 3 or op == 0 and f == 9 or op == 1 and rt in (16, 17, 18, 19)
        jump = op == 2 or op == 0 and f == 8
        if br or call or jump:
            d = step(ins[a + 4], r) if a + 4 in ins else r; likely = op in (20, 21, 22, 23) or op == 1 and rt in (2, 3, 18, 19) or op in (17, 18) and rt in (2, 3)
            if a + 4 in ins: st.setdefault(a + 4, r) ; st[a + 4] = {k: v for k, v in st[a + 4].items() if r.get(k) == v}; done.add(a + 4)
            if call:
                d = {k: v for k, v in d.items() if k in (*range(16, 24), 28, 29, 30)}
                if op == 3 and (w & 0x3FFFFFF) << 2 == 0x2F35E8: d[2] = 0x10008000      # sceDmaGetChan: some DMA channel
                go(a + 8, d); continue
            if op == 2: go(((a + 4) & 0xF0000000) | (w & 0x3FFFFFF) << 2, d)
            elif br:
                go(tg, d)
                if not (op == 4 and rs == rt): go(a + 8, r if likely else d)
        else: go(a + 4, step(w, r))
    out = []
    for a, w in sorted(ins.items()):
        if w >> 26 in MEM and (b := (0 if w >> 21 & 31 == 0 else st.get(a, {}).get(w >> 21 & 31))) is not None:
            x = (b + s16(w & 0xFFFF)) & 0xFFFFFFFF
            if x >> 28 in (1, 0xB) or b >> 28 in (1, 0xB): out.append((p, a, w, x))
    return out
def convert(t, a):
    """every copy of the instruction at a (a delay slot can stand in the text twice); returns the text and how many were changed"""
    out = []; e = n = 0
    for m in re.finditer(rf'^ *// 0x{a:x}: .*\n((?:(?! *// 0x).*\n)*)', t, re.M):
        b = m[1]; q = 0; o = ''
        for k in re.finditer(r'(?<![\w>])(READ|WRITE)(8|16|32|64|128)\(', b):
            assert k.start() >= q; o += b[q:k.start()] + f"runtime->{'Load' if k[1] == 'READ' else 'Store'}{k[2]}(rdram, ctx, "; q = k.end(); n += 1
        out += [t[e:m.start(1)], o + b[q:]]; e = m.end()
    return ''.join(out) + t[e:], n
def text(t, a):
    m = re.search(rf'^ *// 0x{a:x}: .*\n((?:(?! *// 0x).*\n)*)', t, re.M); return m
def places(files=None):
    with Pool(int(os.environ.get("KH2_JOBS") or 0) or None) as P: return [x for r in P.imap(one, files or sorted(p for m in ('main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title') for p in glob.glob(f'{R}/generated/{m}/*_0x*.cpp')), 50) for x in r]
if __name__ == '__main__':
    import collections; n = collections.Counter(); odd = []; cache = {}
    if 'fix' in sys.argv:
        for p, a, w, x in places():
            if p not in cache: cache[p] = open(p).read()
            if 'runtime->Load' in (b := text(cache[p], a)[1]) or 'runtime->Store' in b: continue
            cache[p], k = convert(cache[p], a); assert k, (p, hex(a), b); n['places'] += 1; n['texts'] += k; odd.append(p)
        for p in set(odd): open(p, 'w').write(cache[p])
        print(dict(n), len(set(odd)), 'files corrected'); sys.exit()
    for p, a, w, x in places():
        t = cache.setdefault(p, open(p).read()); b = text(t, a)[1]; k = 'hardware form' if 'runtime->Load' in b or 'runtime->Store' in b else 'ordinary form'; n[k] += 1
        if k[0] == 'o': odd.append((p, a, x, b.strip().split('\n')[-1].strip()[:150]))
    print(dict(n)); [print(os.path.relpath(p, R + '/generated'), f'{a:x} -> {x:x}: {b}') for p, a, x, b in odd if '-v' in sys.argv]
