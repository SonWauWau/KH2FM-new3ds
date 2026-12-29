"""Every jump table of the main program and the overlays (where, how many, which function), and every other word in the data that points into code.
Finds two faults of the function map: a table that leads out of its function (cut too early), and a function pointer into the middle of one (cut too late).
usage: pointers.py            prints both lists; import: load()"""
import struct, csv, bisect, glob, os, sys, json
R = os.path.expanduser('~/kh2-3ds/')
def mods():
    e = open(R + 'assets/SLPM_666.75', 'rb').read(); ph = struct.unpack_from('<I', e, 28)[0]; off, va, _, fs, ms = struct.unpack_from('<5I', e, ph + 4); m = {'main': (e[off:off + fs], va)}
    for p in sorted(glob.glob(R + 'assets/ovl/*.x')): m[os.path.basename(p)[:-2]] = (open(p, 'rb').read(), 0x1f18000)
    return m
def funcs():
    """per module: sorted [start, end, name], from the translated files' names and their last instruction"""
    import re; F = {}
    for r in csv.DictReader(open(R + 'build/functions.csv')): F.setdefault('main', []).append((int(r['Start'], 16), int(r['End'], 16), r['Name']))
    for d in sorted(glob.glob(R + 'generated/ovl_*')):
        L = []
        for f in glob.glob(d + '/*_0x*.cpp'):
            a = [int(x, 16) for x in re.findall(r'^\s*// (0x\w+): ', open(f).read(), re.M)]
            if a: L.append((int(f.rsplit('_0x', 1)[1][:-4], 16), max(a) + 4, os.path.basename(f)[:-4]))
        F[os.path.basename(d)] = L
    for L in F.values(): L.sort()
    return F
def op_ok(b, va, t): return va <= t <= va + len(b) - 4 and not t & 3
def tables(b, va, L):
    """[(address of jr, table, count or None, function index)]"""
    w = lambda a: struct.unpack_from('<I', b, a - va)[0]; out = []
    for fi, (s, e, n) in enumerate(L):
        for a in range(s, min(e, va + len(b) - 3), 4):
            i = w(a)
            if i & 0xfc1fffff != 8 or i >> 21 & 31 == 31: continue
            r = i >> 21 & 31; load = None; base = None; cnt = None; p = a - 4; reg = None; lo = 0; hi = None
            while p >= max(s, a - 160):
                x = w(p); op = x >> 26; rs = x >> 21 & 31; rt = x >> 16 & 31; im = x & 0xffff; sim = im - 0x10000 if im & 0x8000 else im
                if load is None:
                    if op == 35 and rt == r: load = rs; reg = {rs}; lo = sim
                elif hi is None:
                    if op == 0 and x & 0x3f in (0x21, 0x2d) and x >> 11 & 31 in reg: reg = reg - {x >> 11 & 31} | {rs, rt}
                    elif op == 9 and rt in reg: reg = reg - {rt} | {rs}; lo += sim
                    elif op == 15 and rt in reg: hi = im << 16
                if cnt is None and op == 11 and load is not None: cnt = im
                if hi is not None and cnt is not None: break
                p -= 4
            t = hi + lo if hi is not None else None
            if t is not None and cnt is None and op_ok(b, va, t):           # no comparison near: as many words as point near the function
                cnt = 0
                while op_ok(b, va, t + 4 * cnt) and s <= w(t + 4 * cnt) < e + 0x1000: cnt += 1
            out.append((a, t, cnt, fi))
    return out
def load():
    M = mods(); F = funcs(); res = {}
    allf = {m: (F[m], [f[0] for f in F[m]]) for m in F}
    for m, (b, va) in M.items():
        L, S = allf[m]; T = tables(b, va, L); w = lambda a, b=b, va=va: struct.unpack_from('<I', b, a - va)[0] if va <= a <= va + len(b) - 4 else 0; intab = {}
        for a, t, c, fi in T:
            if t is None or c is None or not va <= t < va + len(b): continue
            for k in range(c): intab[t + 4 * k] = (a, fi)
        code = [(f[0], f[1]) for f in L]; ptr = {}
        cs = [x[0] for x in code]
        for o in range(0, len(b) - 3, 4):
            x = va + o
            if x in intab: continue
            k = bisect.bisect_right(cs, x) - 1
            if k >= 0 and x < code[k][1]: continue                      # an instruction, not data
            v = w(x)
            if v & 3: continue
            for mm in ([m, 'main'] if m != 'main' else ['main']):
                LL, SS = allf[mm]; k = bisect.bisect_right(SS, v) - 1
                if k >= 0 and v < LL[k][1]:
                    if LL[k][0] != v: ptr.setdefault((mm, v), []).append(x)
                    break
        res[m] = dict(T=T, tab=intab, ptr=ptr, w=w, L=L, S=S)
    return M, F, res
if __name__ == '__main__':
    M, F, res = load(); far = []; gone = []; inner = {}
    for m, r in res.items():
        for a, t, c, fi in r['T']:
            if t is None or c is None: gone.append((m, hex(a), r['L'][fi][2], t and hex(t), c)); continue
            s, e, n = r['L'][fi]; o = sorted({r['w'](t + 4 * k) for k in range(c)} - {0}); o = [v for v in o if not s <= v < e]
            if o: far.append((m, hex(a), n, hex(s), hex(e), len(o), [hex(v) for v in o[:4]]))
        for (mm, v), xs in r['ptr'].items(): inner.setdefault((mm, v), []).extend((m, x) for x in xs)
        print(m, len(r['T']), 'jumps through a register,', len(r['tab']), 'table words,', len(r['ptr']), 'other words that point inside a function')
    print(len(gone), 'jumps whose table was not found:', *gone[:30], sep='\n  '); print(len(far), 'tables that lead out of their function:', *far[:40], sep='\n  ')
    w = res['main']['w']; b0 = res['main']['S'][0]
    def start(mm, v):
        w = res[mm]['w']; p = v - 4; lim = v - 40
        while p > lim and w(p) == 0: p -= 4
        return any(w(q) & 0xfc1fffff == 8 or w(q) >> 26 == 2 or w(q) >> 16 == 0x1000 for q in (p - 4, p)) 
    good = sorted(k for k in inner if start(*k)); print(len(inner), 'pointers inside,', len(good), 'look like the start of a function')
    for k in good: s = res[k[0]]; f = s['L'][bisect.bisect_right(s['S'], k[1]) - 1]; print(' ', k[0], hex(k[1]), f[2], hex(f[0]), hex(f[1]), [(m, hex(x)) for m, x in inner[k][:3]], hex(s['w'](k[1])))
    json.dump([[k[0], k[1]] for k in good], open(R + 'build/inner.json', 'w'))
