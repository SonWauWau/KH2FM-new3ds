"""Corrects the function maps by following the code from every start, through branches and jump tables:
 - a function whose jump table leads behind its end was cut too early: it gets the pieces behind it, unless somebody calls such a piece
 - a word in the data (not in a jump table) or an address made in the code that points behind a 'jr' to code its function never reaches: a function of its own
usage: fix_map.py INDIR OUTDIR      INDIR/functions.csv (tools/make_function_map.py) and INDIR/f_<ovl>.csv (tools/ovl_prepare.py) -> OUTDIR/main.csv and OUTDIR/<ovl>.csv, and prints what changed"""
import sys, os, csv, bisect, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import pointers as P
KERNEL = 'gap_00367080'       # a table and code for the PS2's kernel, never run here
R = P.R; SRC, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True); M = P.mods()
def read(p): return sorted([int(r['Start'], 16), int(r['End'], 16), r['Name']] for r in csv.DictReader(open(p)))
F = {m: read((SRC + '/functions.csv' if m == 'main' else SRC + f'/f_{m[4:]}.csv')) for m in M}
word = {m: (lambda a, b=b, va=va: struct.unpack_from('<I', b, a - va)[0] if va <= a <= va + len(b) - 4 else 0) for m, (b, va) in M.items()}
def branch(a, i):
    op = i >> 26
    if op in (4, 5, 6, 7, 20, 21, 22, 23) or (op == 1 and ((i >> 16) & 31) in (0, 1, 2, 3, 16, 17, 18, 19)) or (op in (16, 17, 18) and ((i >> 21) & 31) == 8):
        o = i & 0xffff; return a + 4 + ((o ^ 0x8000) - 0x8000) * 4
last = False
while True:
    changed = 0
    # who is called or pointed to for certain
    strong = {m: {} for m in M}; made = {m: {} for m in M}; T = {}; intab = {}; insn = {m: set() for m in M}
    def home(m, v): return m if M[m][1] <= v < M[m][1] + len(M[m][0]) else 'main' if M['main'][1] <= v < M['main'][1] + len(M['main'][0]) else None
    for m, (b, va) in M.items():
        w = word[m]; L = F[m]; T[m] = {a: (t, c) for a, t, c, _ in P.tables(b, va, L)}; intab[m] = {t + 4 * k for t, c in T[m].values() if t and c for k in range(c)}
        for s, e, n in L:
            if n == KERNEL: insn[m] |= set(range(s, e, 4)); continue
            hi = {}
            for a in range(s, e, 4):
                i = w(a); op = i >> 26; insn[m].add(a)
                if op == 3 or (op == 2 and not s <= (i & 0x3ffffff) << 2 < e):
                    v = (i & 0x3ffffff) << 2; h = home(m, v)
                    if h: strong[h].setdefault(v, []).append((m, a))
                elif op == 15: hi[i >> 16 & 31] = (i & 0xffff) << 16
                elif op == 9:
                    rs = i >> 21 & 31; rt = i >> 16 & 31; im = i & 0xffff
                    if rs in hi:
                        v = (hi[rs] + im - (0x10000 if im & 0x8000 else 0)) & 0xffffffff; h = home(m, v)
                        if h and not v & 3: made[h].setdefault(v, (m, a))
                    if rt in hi: del hi[rt]
    data = {m: {} for m in M}
    for m, (b, va) in M.items():
        for o in range(0, len(b) - 3, 4):
            x = va + o
            if x in intab[m] or x in insn[m]: continue
            v = word[m](x); h = home(m, v)
            if v and not v & 3 and h: data[h].setdefault(v, []).append((m, x))
    def flow(m, s, e):
        """every address reached from s; and the jumps through a table that leave [s, e)"""
        w = word[m]; seen = set(); todo = [s]; away = set()
        while todo:
            a = todo.pop()
            while s <= a < e and a not in seen:
                seen.add(a); i = w(a); op = i >> 26; t = branch(a, i)
                if t is not None or op == 2 or i & 0xfc1fffff == 8:
                    seen.add(a + 4)
                    if t is not None:
                        if s <= t < e: todo.append(t)
                        else: away.add(('b', t))
                        if i >> 16 == 0x1000: break
                        a += 8; continue
                    if op == 2: t = (i & 0x3ffffff) << 2; todo += [t] if s <= t < e else []; break
                    if i >> 21 & 31 != 31 and T[m].get(a, (0, 0))[0] and T[m][a][1]:
                        for k in range(T[m][a][1]):
                            t = w(T[m][a][0] + 4 * k)
                            if s <= t < e: todo.append(t)
                            elif t: away.add(('t', t))
                    break
                if op == 3 or i & 0xfc00003f == 9: seen.add(a + 4); a += 8; continue
                a += 4
            else:
                if a >= e and a not in seen: away.add(('f', a))
        return seen, away
    for m in M:
        L = F[m]; w = word[m]; S = {f[0] for f in L}; code = {s: e for s, e, _ in L}; w0 = min(S); w1 = max(e for _, e, _ in L); joined = split = 0; clash = []; res = []; k = 0; made_new = []
        hard = lambda v: v in strong[m] or v in data[m] or v in made[m]
        while k < len(L):
            s, e, n = L[k]; j = k + 1
            if n == KERNEL: res.append((s, e, n)); k = j; continue
            while True:
                seen, away = flow(m, s, e); tt = [t for c, t in away if c == 't']
                if any(t < s for t in tt): clash.append(('before its start', hex(s), [hex(t) for t in tt if t < s]))
                far = max([t for t in tt if t >= e], default=None)
                if far is None or far >= w1: break
                jj = j; stop = None
                while jj < len(L) and L[jj][0] <= far:
                    if hard(L[jj][0]): stop = L[jj][0]; break
                    jj += 1
                if stop: clash.append(('a called function in between', hex(s), n, hex(stop), hex(far), 'called' if stop in strong[m] else 'pointed to from ' + str(data[m].get(stop, made[m].get(stop)))[:60])); break
                if jj == j: clash.append(('nothing there', hex(s), hex(far))); break
                joined += jj - j; e = L[jj - 1][1]; j = jj
            # hidden functions: pointed to, and never reached from the start
            cut = []
            for v in range(s + 4, e, 4):
                # reached by a plain 'j' or by running on behind a call that never returns, but others call it or point to it: its own function
                outside = any(not (q == m and s <= x < e) for q, x in strong[m].get(v, [])) or (v in data[m] and w(v) >> 16 == 0x27bd and w(v) & 0x8000)
                if v in S and v >= L[k][1] or v in seen and not outside: continue
                if v in seen:
                    cut.append(v); continue
                if v in data[m] or v in made[m] or v in strong[m]:
                    p = v - 4
                    while p > s and w(p) == 0: p -= 4
                    if any(w(q) & 0xfc1fffff == 8 or w(q) >> 26 == 2 or w(q) >> 16 == 0x1000 for q in (p - 4, p)): cut.append(v)
            P0 = [s] + cut + [e]
            for i in range(len(P0) - 1):
                a, b = P0[i], P0[i + 1]
                while b - 4 > a + 4 and w(b - 4) == 0 and not (w(b - 8) & 0xfc1fffff == 8 or w(b - 8) >> 26 in (2, 3) or branch(0, w(b - 8)) is not None): b -= 4
                nn = n if i == 0 else (f'gap_{a:08x}' if m == 'main' else f'{m[4:]}_{a:08x}')
                if i:
                    split += 1; made_new.append(a); q, aw = flow(m, a, b)
                    if any(c == 't' for c, t in aw): clash.append(('new function with a table that leads out', hex(a)))
                elif cut:
                    q, aw = flow(m, a, b)
                    bad = [t for c, t in aw if c != 'f' and s <= t < e and t not in cut]
                    if bad: clash.append(('the first part jumps into the new one', hex(a), [hex(t) for t in bad]))
                res.append((a, b, nn))
            k = j
        F[m] = [list(r) for r in res]; changed += joined + split
        lost = [v for v in strong[m] if v not in {r[0] for r in res} and w0 <= v < w1]
        ptr = [v for v in {**data[m], **made[m]} if any(r[0] < v < r[1] for r in [res[bisect.bisect_right(res, (v, 1 << 40, '')) - 1]])]
        if joined + split or last: print(f'{m}: {len(L)} functions, {joined} pieces joined to the one before, {split} hidden functions found -> {len(res)}; called but not a start: {len(lost)} {[(hex(x), 'from', [hex(c) for q, c in strong[m][x]][:3]) for x in lost]}; words that still point inside a function: {len(ptr)}')
        for c in clash * last: print('  !', *c)
    if last: break
    last = not changed
for m in M:
    res = F[m]
    names = set(); f = open(f'{out}/{m}.csv', 'w'); f.write('Name,Start,End,Size\n')
    res = [(a, b, 'game_' + n if n in ('rand', 'srand') else n) for a, b, n in res]      # PS2Recomp puts its own version in the place of anything with these names; the game's own is better
    for a, b, n in res: assert n not in names, n; names.add(n); f.write(f'{n},0x{a:08X},0x{b:08X},{b - a}\n')
