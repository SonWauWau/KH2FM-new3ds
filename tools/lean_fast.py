"""The fast form of tools/lean.py's code (GM_LOCALS=1 only). Same results; what it does differently:
1. Registers: arguments and the result travel in host registers, more of them through the context when the other side needs them (tools/lean_sum.py).
   Every function comes back to its caller: a safe point calls gm_yield, which may switch to another game thread's host stack. So a register that a function
   gives back unchanged simply stays in its caller's local variable, and saving it on the PS2's stack is left out (lean_sum.elide).
2. Memory: a register used as an address is checked once and turned into a host pointer (hpN); later accesses with the same value go through it.
   Scratchpad and the uncached mirror become host pointers as well. Other addresses (hardware) give a pointer to nothing: the program stops.
3. Floats: runs of sums and products use the host's operations. An exponent of 255 anywhere in a run shows up in its last results (Inf and NaN never
   get lost in a sum or product), so only those are looked at, before anything else uses them; then the run is done again the exact way.
4. Integers known to be sign extended are compared as 32 bit."""
import re, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import lean, lean_sum as S
from lean import Node, V
from lean_sum import IDX, mask, shadow, real, ALL, GALL, OPR, OPW, A32, KEPT, SREG
FLT = mask(r for r in S.REGS if r[0] in ('F', 'V', 'A', 'FA', 'Q'))
def rs(m): return sorted(S.unmask(m & ALL), key=lambda r: (r[0], [int(x) for x in r[1:]]))
def lst(p, m): return ' '.join(f'LDW({r[1]})' if p == 'LD' and r[0] == 'G' and A32 & IDX[r] else lean.rtext(p, r) for r in rs(m))
AD = r'ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)'
M1 = re.compile(r'(?<![\w])(READ(?:8|16|32|64)U?|WRITE(?:8|16|32|64)U?|READ128|WRITE128|GM_LF|GM_SF|GM_SQV|GM_SQ)\(' + AD)
M2 = re.compile(r'^(GM_LQV|GM_LQ)\((.*), ' + AD + r'\);$')
def sgn(k): k = int(k) & 0xFFFFFFFF; return k - (1 << 32) if k >> 31 else k
# 128 bit accesses ignore the low 4 address bits. One masking serves all offsets that are multiples of 16, and steps of such a size (hqN = GM_AL(hpN), see rounded); the stack pointer has no low bits (it only moves in steps of 16)
Q16 = {'READ128', 'WRITE128', 'GM_SQV', 'GM_SQ', 'GM_LQV', 'GM_LQ'}
def q16(op, b, off): return f'hq{b} + ({off})' if off % 16 == 0 and b != '29' else f'hp29 + ({off})'
def hostmem(t):
    """memory accesses through host pointers; also the set of base registers"""
    b = set()
    def f1(m):
        b.add(int(m[2])); o = sgn(m[3])
        return f'Q{m[1]}({q16(m[1], m[2], o)}' if m[1] in Q16 and o % 16 == 0 else f'P{m[1]}(hp{m[2]} + ({o})'
    t = M1.sub(f1, t); m = M2.match(t)
    if m: b.add(int(m[3])); o = sgn(m[4]); t = f'Q{m[1]}({m[2]}, {q16(m[1], m[3], o)});' if o % 16 == 0 else f'P{m[1]}({m[2]}, hp{m[3]} + ({o}));'
    return t, b
MV = re.compile(r'GM_SETU64\(WG\((\d+)\), \(uint64_t\)GM_U64\(G\((\d+)\)\) \+ \(uint64_t\)0ull\);')
AI = re.compile(r'GM_SETS32\(WG\((\d+)\), \(int32_t\)' + AD + r'\);')

# floats
SC = re.compile(r'(WF\(\d+\)|WFA) = \(?((?:FPU_ADD_S|FPU_SUB_S|FPU_MUL_S)\(.*?\)|FPU_MOV_S\((?:F\(\d+\)|[VA]\([\d,]+\)|Q|[01]\.0f)\)|FPU_NEG_S\(F\(\d+\)\)|FPU_ABS_S\(F\(\d+\)\))\)?;')
VC = re.compile(r'\{ const V4 r_ = GM_V(ADD|SUB|MUL|MADD|MSUB)\((.*)\); ((?:W[VA]\([\d,]+\) = r_\.[xyzw]; ?)*)\}')
LC = re.compile(r'\{ ((?:const float [xyzw]_ = [^;]+; )+)((?:W[VA]\([\d,]+\) = [xyzw]_; ?)*)\}')
def args(s):
    o = []; d = 0; c = ''
    for ch in s:
        d += (ch == '(') - (ch == ')')
        if ch == ',' and d == 0: o.append(c.strip()); c = ''
        else: c += ch
    return o + [c.strip()]
def fregs(s): return [r for r in lean.regs(s)[0]]
def dreg(s): return next(iter(lean.regs(s)[1]))
def arith(t):
    """[(register set, 'sum' | 'same' | 'sign', registers it depends on)] when the statement is only sums, products and moves of floats, else None"""
    m = SC.fullmatch(t)
    if m:
        k = 'same' if 'FPU_MOV' in m[2] else 'sign' if 'FPU_NEG' in m[2] or 'FPU_ABS' in m[2] else 'sum'
        if re.search(r'FPU_(?!ADD_S|SUB_S|MUL_S|MOV_S|NEG_S|ABS_S)|GM_|ps2_', m[2]): return None
        return [(dreg(m[1]), k, fregs(m[2]))]
    m = VC.fullmatch(t)
    if m:
        a = args(m[2]); assert len(a) in (8, 12)
        return [(dreg(w), 'sum', [r for i in range('xyzw'.index(l), len(a), 4) for r in fregs(a[i])]) for w, l in re.findall(r'(W[VA]\([\d,]+\)) = r_\.([xyzw])', m[3])]
    if t.startswith('GM_MAT4('):
        a = args(t[8:t.rindex(');')]); o = []; f = lambda *i: [r for x in i for r in fregs(a[x])]
        for l in range(4): o.append((('A', str(l)), 'sum', f(4 + l, 8 + l, 12 + l, 20, 21, 22)))
        for l in range(4): o.append((dreg(a[l]), 'mat', f(16 + l, 23) + [('A', str(l))]))
        return o
    m = LC.fullmatch(t)
    if m:
        src = dict(re.findall(r'const float ([xyzw])_ = ([^;]+);', m[1])); o = []
        for w, l in re.findall(r'(W[VA]\([\d,]+\)) = ([xyzw])_', m[2]):
            e = src[l]
            if re.fullmatch(r'[VA]\([\d,]+\)|F\(\d+\)|Q|-?[01]\.0f', e): k = 'same'
            elif re.match(r'GM_S(ADD|SUB|MUL|MADD|MSUB)\(', e): k = 'sum'
            else: return None
            o.append((dreg(w), k, fregs(e)))
        return o or None
    return None
FN = re.compile(r'\b(FPU_(?:ADD|SUB|MUL)_S|GM_V(?:ADD|SUB|MUL|MADD|MSUB)|GM_S(?:ADD|SUB|MUL|MADD|MSUB)|GM_MAT4)\(')
def rn(r): return ''.join(r[:1]) + '_'.join(r[1:])

# memory accesses of a statement, to see whether it can touch what the run has stored: (base, from, to, aligned by GM_AL)
ACC = re.compile(r'[PQ](?:READ|WRITE|GM_[LS])(8|16|32|64|128|F|QV|Q)U?\((?:W[VGH]\([\d,]+\), )*(GM_AL\()?h([pq])(\d+)\)? \+ \((-?\d+)\)'); CON = re.compile(r'\bGM_[LS]F\((0x[0-9A-Fa-f]+)u')
MEMORY = re.compile(r'READ|WRITE|GM_[LS][FQ]|h[pq]\d|rdram|ctx|ps2_|Load|Store')
def accesses(t):
    """None: cannot tell"""
    o = []; rest = t
    for m in ACC.finditer(t):
        z = {'F': 4, 'Q': 16, 'QV': 16}.get(m[1]) or int(m[1]) // 8; k = int(m[5]); al = bool(m[2]) or m[3] == 'q'; o.append((int(m[4]), k, k + z, al or z == 16 and m[4] == '29'))
    for m in CON.finditer(t): a = int(m[1], 16); o.append(('C', a, a + 4, False))
    if t.startswith('FGM_') or re.search(r'\bF(?:READ|WRITE|GM_)', t): return [('P', -4 * int(x), 4 - 4 * int(x), False) for x in re.findall(r'\bm(\d+)_', t)] if not o and not re.search(r'\bh[pq]\d|(?<!F)(?:READ|WRITE|GM_[LS][FQ])', t) else None
    rest = CON.sub('', ACC.sub('', t)); return None if MEMORY.search(rest) else o
def apart(a, b):
    if a[0] != b[0]: return 'P' in (a[0], b[0])        # P: host variables, nobody has a pointer to them
    x = 15 if a[3] != b[3] and a[0] not in (29, 'P') else 0      # one of them ignores the low 4 bits of the address
    return a[2] + x <= b[1] or b[2] + x <= a[1]
STF = re.compile(r'(?:PGM_SF\(hp\d+ \+ \(-?\d+\), F\(\d+\)\)|[PQ]GM_SQV\((?:GM_AL\()?h[pq]\d+\)? \+ \(-?\d+\)(?:, (?:V\(\d+,\d\)|[01]\.0f)){4}\)|GM_SF\(0x[0-9A-Fa-f]+u, F\(\d+\)\)|FGM_SF\(m\d+_, F\(\d+\)\)|FGM_SQV\((?:m\d+_, ){4}(?:V\(\d+,\d\)|[01]\.0f)(?:, (?:V\(\d+,\d\)|[01]\.0f)){3}\));')
FV = r'(?:[VA]\(\d+(?:,\d)?\)|F\(\d+\)|Q|-?[01]\.0f)'
# exact when what goes in is right, but may hide an exponent of 255: roots, quotients, the larger or smaller of two
SOFT = re.compile(r'\{ float ft = ' + FV + r'; WQ = sqrtf\(fabsf\(ft\)\); \}|\{ float fs = ' + FV + r'; float ft = ' + FV + r'; WQ = \(ft != 0\.0f\) \? \(fs / ft\) : vu_max\(fs, ft\); \}|WF\(\d+\) = FPU_DIV_S\(F\(\d+\), F\(\d+\)\);|WF\(\d+\) = FPU_SQRT_S\(F\(\d+\)\);'
    r'|\{ int32_t tmp = FPU_CVT_W_S\(F\(\d+\)\); WF\(\d+\) = gm_b2f\(tmp\); \}|\{ const V4 r_ = GM_V(?:MAX|MIN)\((?:' + FV + r'(?:, )?){8}\); (?:W[VA]\([\d,]+\) = r_\.[xyzw]; ?)*\}|\{ const float [xyzw]_ = GM_S(?:MAX|MIN)\(' + FV + ', ' + FV + r'\); W[VA]\([\d,]+\) = [xyzw]_; \}')
ROOT = re.compile(r'\{ float ft = (V\(\d+,\d\)); WQ = sqrtf\(fabsf\(ft\)\); \}')
def positive(t, pos):
    """results of a statement of arith() that are +0 or above whatever the numbers are: squares, and sums of such"""
    is_ = lambda e: e in ('0.0f', '1.0f') or bool(re.fullmatch(FV, e)) and e[0] != '-' and e != 'Q' and dreg('W' + e) in pos; o = set(); m = VC.fullmatch(t)
    if m:
        a = args(m[2])
        for w, l in re.findall(r'(W[VA]\([\d,]+\)) = r_\.([xyzw])', m[3]):
            x = a['xyzw'.index(l)::4]
            if m[1] == 'MUL' and x[0] == x[1] or m[1] == 'ADD' and is_(x[0]) and is_(x[1]) or m[1] == 'MADD' and is_(x[0]) and x[1] == x[2]: o.add(dreg(w))
    elif m := LC.fullmatch(t):
        src = dict(re.findall(r'const float ([xyzw])_ = ([^;]+);', m[1]))
        for w, l in re.findall(r'(W[VA]\([\d,]+\)) = ([xyzw])_', m[2]):
            e = src[l]; q = re.fullmatch(r'GM_S(ADD|MUL|MADD)\((.*)\)', e); x = args(q[2]) if q else []
            if is_(e) or q and (q[1] == 'MUL' and x[0] == x[1] or q[1] == 'ADD' and is_(x[0]) and is_(x[1]) or q[1] == 'MADD' and is_(x[0]) and x[1] == x[2]): o.add(dreg(w))
    return o
def tree(e): return e[0] if len(e) == 1 else f'({tree(e[:(len(e) + 1) // 2])} + {tree(e[(len(e) + 1) // 2:])})'
def rounded(T):
    """puts the definitions of the pointers hqN (hpN without its low 4 bits) next to those of hpN. A step by a multiple of 16 keeps them that way. T: texts, changed. Returns the N in use"""
    use = {int(x) for t in T for x in re.findall(r'\bhq(\d+)\b', t)}; step = [(int(d), int(s), int(c)) for t in T for d, s, c in re.findall(r'\bhp(\d+) = hp(\d+) \+ \((-?\d+)\);', t)]; more = use
    while more: more = {s for d, s, c in step if d in use and s not in use and s != 29 and c % 16 == 0}; use |= more
    if not use: return use
    def f(m):
        d = int(m[1])
        if d not in use: return m[0]
        return m[0] + (f' hq{d} = GM_AL(hp{d});' if m[2] or int(m[4]) % 16 else f' hq{d} = {"hp29" if m[3] == "29" else "hq" + m[3]} + ({m[4]});')
    T[:] = [re.sub(r'\bhp(\d+) = (?:(GM_HOST\(g\d+\))|hp(\d+) \+ \((-?\d+)\));', f, t) for t in T]; return use
class Run:
    """a run of float statements in straight-line code. Their results are looked at once, at the end. In between, unchecked values may already be stored to memory or go
    into a root or a quotient: then the value itself is remembered (pin) and looked at in the end, and doing the run again repeats these statements as well"""
    def __init__(s, T): s.T = T; s.names = set(); s.reset()
    def reset(s): s.ops = []; s.val = {}; s.anc = {}; s.first = set(); s.sets = set(); s.at = None; s.nid = 0; s.k = 0; s.pin = {}; s.soft = set(); s.stores = []; s.bases = 0; s.pos = set()
    def read(s, src):
        for r in src:
            if r not in s.sets: s.first.add(r)
    def exact(s, t, a):
        if not s.ops: s.at = len(s.T); s.T.append('')                     # room for copies of what the run overwrites
        new = {}
        for d, k, src in a:
            get = lambda r: new.get(r, s.val.get(r)) if k == 'mat' else s.val.get(r)
            for r in src:
                if r not in s.sets and not (k == 'mat' and r in new): s.first.add(r)
            vs = [get(r) for r in src if get(r) is not None]
            if k == 'same': new[d] = vs[0] if vs else None
            elif k == 'sign' and not vs: new[d] = None
            else: s.nid += 1; new[d] = s.nid; s.anc[s.nid] = set(vs).union(*(s.anc[v] for v in vs))
        p = positive(t, s.pos); s.pos -= {d for d, k, src in a}; s.pos |= p; s.set(new); s.ops.append(FN.sub(r'X\1(', t)); s.T.append(FN.sub(r'R\1(', t))
    def set(s, new):
        for d, v in new.items():
            s.sets.add(d)
            if v is None: s.val.pop(d, None)
            else: s.val[d] = v
    def keep(s, src):
        """these values are used up now: remember the unchecked ones"""
        for r in src:
            v = s.val.get(r)
            if v is not None and v not in s.soft and v not in s.pin: n = f'p{len(s.pin) + 1}_'; s.names.add(n); s.pin[v] = n; s.T.append(f'{n} = {lean.rtext("", r).rstrip(";")};')
    def softly(s, t, src, dst):
        """a statement of SOFT that gets unchecked values"""
        q = f'{{ float ft = {m[1]}; WQ = sqrtf(ft); }}' if (m := ROOT.fullmatch(t)) and dreg('W' + m[1]) in s.pos else t      # never below 0
        s.pos -= set(dst); s.read(src); s.keep(src); s.nid += 1; s.soft.add(s.nid); s.anc[s.nid] = set(); s.ops.append(t); s.T.append(q); s.set({d: s.nid for d in dst})
    def store(s, t, src, acc):
        """a store of STF, some values unchecked"""
        s.read(src); s.keep(src); s.ops.append(t); s.T.append(t); s.stores += acc
        for a in acc: s.bases |= 1 << a[0] if type(a[0]) is int else 0
    def safe(s, t):
        """can this statement go on without knowing whether the stores so far were right, and be left out when they are repeated?"""
        if not s.stores or not MEMORY.search(t): return True
        a = accesses(t); return a is not None and all(apart(x, y) for x in a for y in s.stores)
    def other(s, df):
        """any other statement that set float registers df"""
        for r in df:
            s.val.pop(r, None); s.pos.discard(r)
            if s.ops:
                s.k += 1; t = f'k{s.k}_'; s.names.add(t); s.T.append(f'{t} = {lean.rtext("", r).rstrip(";")};'); s.ops.append(f'{lean.rtext("W", r).rstrip(";")} = {t};'); s.sets.add(r)
    def close(s, live):
        """before something that needs the values: check the last results, do the run again if one has exponent 255"""
        v = {}; ends = []
        for r, x in sorted(s.val.items()):
            if IDX[r] & live and x not in s.soft: v.setdefault(x, lean.rtext('', r).rstrip(';'))
        for x, n in s.pin.items(): v.setdefault(x, n)
        ends = [e for x, e in v.items() if not any(x in s.anc[y] for y in v)]
        if ends:
            keep = sorted(s.first & s.sets); s.names |= {'s' + rn(r) for r in keep}; s.T[s.at] = ' '.join(f's{rn(r)} = {lean.rtext("", r).rstrip(";")};' for r in keep)
            back = ' '.join(f'{lean.rtext("W", r).rstrip(";")} = s{rn(r)};' for r in keep)
            s.T.append(f'if (GM_UNLIKELY(gm_big({tree(ends)}))) {{ {back} ' + ' '.join(s.ops) + ' }')
        s.reset()

ARGS = [('G', str(i)) for i in [*range(4, 12), 29, *range(16, 24), 30, 31]]; FARGS = [('F', str(i)) for i in [*range(12, 20), *range(20, 32), *range(12)]]
def sig(f):
    """how a direct function (always returns to its caller, entered only at the start) gets its values: ([(register, 32 | 64 | 'f')], register it returns). f: its facts"""
    if not f[6]: return None
    p = []; n = 0                                                          # r0-r3; the memory and the context have fixed addresses
    for r in ARGS:
        if IDX[r] & real(f[0]):
            w = 1 if (f[4] | A32) & IDX[r] else 2; at = n + (n & 1 and w == 2)      # 64 bits: r0/r1 or r2/r3
            if at + w <= 4: p.append((r, 32 * w)); n = at + w
    p += [(r, 'f') for r in FARGS if IDX[r] & real(f[0])][:12]
    return p, next((r for r in (('G', '2'), ('F', '0')) if IDX[r] & f[2] & real(f[3])), None)
def pmask(f): s = sig(f); return mask(r for r, w in s[0]) if s else 0
def rmask(f): s = sig(f); return IDX[s[1]] if s and s[1] else 0
def proto(name, f):
    s = sig(f)
    if s is None: return f'uint32_t {name}(uint32_t resume)'
    t = 'void' if s[1] is None else 'float' if s[1][0] == 'F' else 'uint32_t' if f[5] & IDX[s[1]] else 'uint64_t'
    return f'{t} {name}(' + ', '.join(f'{"float" if w == "f" else f"uint{w}_t"} p{r[0]}{r[1]}' for r, w in s[0]) + ')'
def passed(f): return ', '.join(f'(uint32_t)G({r[1]})' if w == 32 else f'{r[0]}({r[1]})' for r, w in sig(f)[0])
def taken(f, call): r = sig(f)[1]; return f'GM_XU({call})' if r[0] == 'G' and f[5] & IDX[r] else call
def reach(N, lab, resume, k, memo={}):
    if memo.get('N') is not N:
        hit = set(); w = [0] + [lab[l] for a, l in resume if l.startswith('label_ent_')]
        while w:
            x = w.pop()
            if x not in hit: hit.add(x); w += N[x].succ
        memo['N'] = N; memo['hit'] = hit
    return k in memo['hit']
def function(name, addr, body, names, summ, mod='main', entries=(), extra=0, poison=False):
    """names: address -> name for direct calls. summ: (facts, ...) of lean_sum. extra: registers a test reads after the return"""
    N, resume = lean.parse(body, names, entries); N = lean.prep(lean.jumps(N, names)); facts = summ[0]
    def find(a): return (mod, a) if (mod, a) in facts else ('main', a) if ('main', a) in facts else None
    def callee(n):
        f, t, r = n.args
        a = int(f.rsplit('_0x', 1)[1], 16) if f else int(t[:-1], 16) if t.startswith('0x') else None
        if a is None: return 'IND', None
        q = find(a)
        if q and q[1] in names: return q, f'{names[a]}(' + (passed(facts[q]) if facts[q][6] else '0') + ')'
        for m in (mod, 'main'):
            for c in inside.get((m, a), ()):
                if (*c, a) in facts and c[1] in names: return (*c, a), f'{names[c[1]]}({a:#x}u)'
        return ('IND' if any((m, a) in facts for m in S.MODS) else 'UNK'), None
    inside = summ[3]
    # where the game can come in besides the start: other code's jumps into the middle
    lean.flow(N); lean.unpause(N); once = {}
    if (mod, addr) in summ[4] and S.elide(N): lean.flow(N)
    own = None if os.environ.get('NOPRIV') else S.private(N, (mod, addr), summ)      # variables on the stack that become host variables
    if own: lean.flow(N)
    resume = [(a, l) for a, l in resume if l.startswith('label_ent_')]
    # a check in front of a loop for addresses that stay the same (or only get a constant added) in it
    lean.flow(N); lab = {n.text[:-1]: k for k, n in enumerate(N) if n.kind == 'label'}; ins = {}
    for k, n in enumerate(N):
        if n.kind in ('goto', 'case') and lab[n.args] <= k: ins[lab[n.args]] = max(k, ins.get(lab[n.args], 0))
    pre = {}
    for h, e in ins.items():
        use = set(); bad = set(); fw = h > 0 and N[h-1].kind not in ('goto', 'ret', 'tail')
        if not fw and h > 0: continue
        for x in N[h:e+1]:
            if x.kind == 'call': bad |= {int(r[1]) for r in S.unmask((facts[callee(x)[0]][1] | facts[callee(x)[0]][2]) & GALL)}
            elif x.kind == 'opaque': bad |= {int(r[1]) for r in S.unmask(OPW & GALL)}
            use |= hostmem(x.text)[1] if x.kind in ('op', 'brace') else set(); a = AI.fullmatch(x.text) if x.kind == 'op' else None
            if not (a and a[1] == a[2]): bad |= {int(r[1]) for r in x.df if r[0] == 'G'}
        if use - bad: pre[h] = use - bad
    for h in sorted(pre, reverse=True): N.insert(h, Node('hp', args=pre[h]))
    lab = lean.flow(N); n_ = len(N)
    due = [n for n in N if n.kind == 'due']; loc = bool(due)
    # masks
    use = [mask(n.use) for n in N]; df = [mask(n.df) for n in N]; kill = [0 if n.may else d | shadow(d) for n, d in zip(N, df)]; cal = [callee(n) if n.kind in ('call', 'tail') else None for n in N]
    f0 = facts[(mod, addr)]; lr = f0[3] | extra; ent = [lab[l] for a, l in resume if l in lab]; mid = [lab[l] for a, l in resume if l.startswith('label_ent_')]
    for k, n in enumerate(N):
        if n.kind == 'call' and facts[cal[k][0]][8]: n.succ = []             # never comes back
    noret = f0[6]                                                         # nobody looks at the returned address
    mypar = pmask(f0); myret = rmask(f0)
    for k, n in enumerate(N):
        if n.kind == 'tail' and facts[cal[k][0]][6] and not noret: use[k] |= IDX[('G', '31')]
    for k, n in enumerate(N):
        if n.kind == 'op' and S.JT.fullmatch(n.text) and 'G(31)' in n.text:
            if noret: n.text = 'const uint32_t jumpTarget = 0;'; n.use = set(); use[k] = 0
    live = [0] * n_; out = [0] * n_; ch = True; pure = [d | shadow(d) if lean.pure(n) else 0 for n, d in zip(N, df)]
    while ch:
        ch = False
        for k in range(n_ - 1, -1, -1):
            n = N[k]; o = 0
            for x in n.succ: o |= live[x]
            out[k] = o
            if n.kind == 'ret': v = use[k] * (not noret) | lr
            elif n.kind == 'opaque': v = S.weak(OPR) | (o & ALL)
            elif n.kind == 'call': f = facts[cal[k][0]]; v = use[k] | f[0] | (o & ALL & ~f[2])
            elif n.kind == 'tail': f = facts[cal[k][0]]; v = use[k] | f[0] | (lr & ~f[2])
            elif pure[k] and not o & pure[k]: v = o
            else: v = use[k] | (o & ~kill[k])
            if v != live[k]: live[k] = v; ch = True
    for k, n in enumerate(N):                                              # results nobody needs
        if pure[k] and not out[k] & pure[k]: n.text = '}' * (n.text.count('}') - n.text.count('{')); n.use = set(); n.df = set(); use[k] = df[k] = kill[k] = 0
    # what must be in the context before node k goes elsewhere, given what is changed
    def need(k):
        n = N[k]
        if n.kind == 'ret': return lr
        if n.kind == 'opaque': return real(OPR) | real(out[k]) & OPW
        f = facts[cal[k][0]]; p = pmask(f)
        return ((real(f[0]) & ~p) | (real(out[k]) & f[1] & ~f[2])) if n.kind == 'call' else (real(f[0]) & ~p) | (lr & ~f[2])
    # dirty: the context may hold something else than the local variable. A call can leave such places behind, too (spoil, f[10])
    dirty = [0] * n_; dirty[0] = mypar; work = [0] + mid; seen = set()
    while work:
        k = work.pop(); n = N[k]; seen.add(k)
        o = dirty[k] & ~need(k) & ~OPW if n.kind == 'opaque' else dirty[k] & ~need(k) & ~facts[cal[k][0]][1] | rmask(facts[cal[k][0]]) & real(out[k]) | facts[cal[k][0]][10] if n.kind == 'call' else dirty[k] | df[k] & ~SREG
        for x in n.succ:
            if o & ~dirty[x] or x not in seen: dirty[x] |= o; work.append(x)
    chg = f0[1] | f0[10]                                                  # what the callers expect to find changed in the context
    def last(k): return dirty[k] & lr & ~myret & (f0[1] if noret else ALL)      # what a direct function does not change, its caller still has
    # sign extended registers and available host pointers, on every way to a node
    sx = [GALL] * n_; hp = [None] * n_; txt = [hostmem(n.text) if n.kind in ('op', 'brace') else (n.text, set()) for n in N]; bases = [mask(('G', str(b)) for b in t[1]) for t in txt]
    act = [None] * n_
    for k, n in enumerate(N):
        if n.kind == 'op':
            m = MV.fullmatch(n.text); a = AI.fullmatch(n.text)
            if m: act[k] = (int(m[1]), int(m[2]), 0)
            elif a: act[k] = (int(a[1]), int(a[2]), sgn(a[3]))
        if n.kind == 'hp': bases[k] = mask(('G', str(b)) for b in n.args)
    sx[0] = f0[4] | A32; hp[0] = 0                                        # a stop saves what is true there, so going on later changes nothing
    for e in mid: sx[e] = A32
    def hout(k):
        h = hp[k] | bases[k]; n = N[k]
        if n.kind == 'call': return h & ~(facts[cal[k][0]][1] | facts[cal[k][0]][2])      # [2] is more than [1] only for an address without code: the program ends there
        if n.kind == 'opaque': return h & ~OPW
        r = h & ~df[k]
        if act[k] and h >> act[k][1] & 1: r |= 1 << act[k][0]
        return r & GALL
    ops = [S.sx_ops(n) if n.kind in ('op', 'brace') and n.df else [] for n in N]; work = [0] + mid; seen = set()
    for e in mid: hp[e] = GALL                                            # an entry loads its pointers itself
    if 0 in mid: hp[0] = 0
    while work:
        k = work.pop(); n = N[k]; seen.add(k)
        if n.kind == 'opaque': o = sx[k] & ~OPW
        elif n.kind == 'call': f = facts[cal[k][0]]; o = (sx[k] & ~f[1]) | (f[5] & f[1] & GALL)
        else: o = S.sx_step(sx[k], ops[k])
        o |= A32
        h = hout(k)
        for x in n.succ:
            a = sx[x] & o; b = h if hp[x] is None else hp[x] & h
            if a != sx[x] or b != hp[x] or x not in seen: sx[x] = a; hp[x] = b; work.append(x)
    # pointers needed later
    hl = [0] * n_; ch = True
    while ch:
        ch = False
        for k in range(n_ - 1, -1, -1):
            if k not in seen: continue
            o = 0
            for x in N[k].succ: o |= hl[x] & hp[x]
            if act[k]:
                d, s, c = act[k]; w = o >> d & 1; o &= ~(1 << d)
                if w: o |= 1 << s
            else: o &= ~df[k]
            v = (o | bases[k]) & GALL
            if v != hl[k]: hl[k] = v; ch = True
    # the budget lives in a local variable; the context gets it before anything that may look at it
    sync = [n.kind == 'opaque' or n.kind == 'call' and not facts[cal[k][0]][9] for k, n in enumerate(N)]; bd = [False] * n_; bl = [False] * n_; ch = loc
    while ch:
        ch = False
        for k in range(n_):
            if k in seen and (N[k].kind == 'due' or bd[k] and not sync[k]):
                for x in N[k].succ:
                    if not bd[x]: bd[x] = ch = True
    ch = loc
    while ch:
        ch = False
        for k in range(n_ - 1, -1, -1):
            v = N[k].kind == 'due' or bd[k] and (sync[k] or N[k].kind in ('ret', 'tail')) or not sync[k] and any(bl[x] for x in N[k].succ)
            if v and not bl[k] and k in seen: bl[k] = ch = True
    # text
    T = []; run = Run(T); decl = 0
    for k in seen: decl |= df[k] | use[k]                                  # registers the function itself touches: only these get a local variable
    for k in seen:                                                         # and those that travel in host registers
        if N[k].kind in ('call', 'tail'): decl |= pmask(facts[cal[k][0]]) | rmask(facts[cal[k][0]]) & real(out[k] if N[k].kind == 'call' else lr)
    for k in seen:                                                         # and those that must be written to the context for somebody else
        if N[k].kind in ('call', 'tail', 'ret', 'opaque'): decl |= dirty[k] & need(k)
    decl |= mypar & real(live[0]) | myret
    decl = real(decl); junk = lambda m: lst('PX', m & decl) if poison else ''
    def hosts(m): return ' '.join(f'hp{i} = {"GM_HOSTM" if i == 29 else "GM_HOST"}(g{i});' for i in range(32) if m >> i & 1)
    def st(m, k): return ' '.join(f'STW({r[1]})' if r[0] == 'G' and A32 & IDX[r] else f'STX({r[1]})' if r[0] == 'G' and sx[k] & IDX[r] else lean.rtext('ST', r) for r in rs(m))
    def ints(t, k):
        t = re.sub(r'GM_([US])64\(G\((\d+)\)\)', lambda m: f'GM_X{m[1]}(G({m[2]}))' if sx[k] >> int(m[2]) & 1 else m[0], t)
        return re.sub(r'\(\(uint64_t\)GM_XU\((G\(\d+\))\) < \(uint64_t\)(?:GM_XU\((G\(\d+\))\)|\(int64_t\)\(int32_t\)(-?\d+))\)', lambda m: f'((uint32_t){m[1]} < (uint32_t){m[2] or m[3]})', t)      # two sign extended values compare like their low halves
    bud = lambda k: ' ctx->budget = bud;' if loc and bd[k] else ''; pdecl = 0; rel = lambda k: ' bud = ctx->budget;' if loc and sync[k] and any(bl[x] for x in N[k].succ) else ''
    for k, n in enumerate(N):
        if k not in seen: 
            if n.kind == 'brace': T.append('switch (0) {' if n.text.startswith('switch') else 'if (0) {' if n.text.startswith('if') else n.text)      # never reached
            elif n.kind == 'label': run.close(0); T.append(n.text + ';')
            continue
        # floats: does this statement look at a result of the run?
        t, b = txt[k]; a = arith(n.text) if n.kind == 'op' and (df[k] & FLT) else None
        m = bases[k] & ~hp[k]; how = None
        if run.bases & (m | (1 << act[k][0] if act[k] else 0)): run.close(real(live[k]))      # a pointer that a repeated store needs is about to change
        if n.kind in ('op',) and a is None:
            tainted = any(r in run.val for r in n.use); fl = sorted(r for r in n.use if IDX[r] & FLT)
            if not run.safe(t): run.close(real(live[k])); tainted = False
            if tainted: how = 'store' if STF.fullmatch(t) else 'soft' if SOFT.fullmatch(t) else None
            if tainted and not how: run.close(real(live[k]))
        elif n.kind != 'op' and not (n.kind == 'brace' and n.text == '{') and n.kind != 'hp': run.close(real(live[k]))
        if n.kind == 'hp': m &= real(live[k]) & decl                             # what used it may be gone
        if m: T.append(hosts(m)); pdecl |= m
        if n.kind == 'hp': continue
        if n.kind == 'due':
            T.append('if (GM_DUEL(32)) bud = gm_yield(bud);')
        elif n.kind == 'ret': T.append(f'{{ {st(last(k), k)} {junk((dirty[k] & ~lr | myret) & chg)}{bud(k)} return {n.args if not noret else lean.rtext("", sig(f0)[1]).rstrip(";") if myret else ""}; }}')
        elif n.kind == 'call':
            c, f = cal[k]; r = n.args[2]; C = facts[c]; w = C[1]; nd = need(k); s = st(dirty[k] & nd, k) + ' ' + junk(dirty[k] & ~nd & chg)
            rt = rmask(C) & real(out[k]); ld = lst('LD', real(out[k]) & w & decl & ~rt & ~SREG)
            tgt = f'GM_ICALLX({n.args[1]}, {int(c == "IND")})' if not f else f'GM_CALLX({f}, {r})' if not C[6] else f'{lean.rtext("W", sig(C)[1]).rstrip(";")} = {taken(C, f)}' if rt else f
            T.append(f'{{ {s}{bud(k) if sync[k] else ""} {tgt}; }}{rel(k)} {ld}' + (' gm_noreturn(ctx);' if C[8] else ''))
        elif n.kind == 'tail':
            c, f = cal[k]; C = facts[c]; back = n.args[1] and n.args[1].startswith('0x') and int(n.args[1][:-1], 16) <= addr
            o = f'{{ {st(dirty[k] & need(k) & (real(C[0]) & ~pmask(C) | (f0[1] if noret else ALL)), k)}{bud(k)} ' + ('if (GM_DUE(32)) gm_yield0(); ' if back else '')      # a jump back can be a loop
            r = sig(C)[1] if C[6] else None; mine = sig(f0)[1] if noret else None
            # registers our callers expect in the context, but which the other function, for its own callers, gives back without caring for their places there (spoil)
            hold = rs(real(lr & ~C[1] & C[10] & (f0[1] if noret else ALL)) & S.KEPT); at = lambda x: f'ctx->{dict(G="g", H="h_", F="f_")[x[0]]}[{x[1]}]'
            o += ''.join(f'const {"float" if x[0] == "F" else "uint64_t"} k{x[0]}{x[1]}_ = {at(x)}; ' for x in hold); again = ''.join(f'{at(x)} = k{x[0]}{x[1]}_; ' for x in hold)
            if f and not C[6] and not noret: o += f'const uint32_t r_ = {f}; {again}return r_;' if hold else f'return {f};'
            elif r and r == mine: o += f'const auto r_ = {taken(C, f)}; {again}return r_;' if hold else f'return {taken(C, f)};'
            else:                                                          # a call, then this function's own return
                if not noret: o += 'const uint32_t ra_ = GM_U32(G(31)); '
                if not f: o += f'GM_ICALLX({n.args[1]}, {int(c == "IND")}); '
                elif r and IDX[r] & lr: o += f'{lean.rtext("W", r).rstrip(";")} = {taken(C, f)}; {lean.rtext("ST", r)} '
                else: o += f'{f}; '
                o += again; o += f'{lst("LD", IDX[mine])} return {lean.rtext("", mine).rstrip(";")};' if mine else 'return ra_;' if not noret else 'return;'
            T.append(o + ' }')
        elif n.kind == 'opaque':
            T.append(f'{{ {st(dirty[k] & need(k), k)}{bud(k)} ' + (f'PC = {n.args}; ' if n.args else '') + f'GM_OPAQUE({n.text}) }}{rel(k)} {lst("LD", real(out[k]) & OPW & decl)}')
        elif n.kind == 'label': T.append(n.text + ';')
        elif a is not None: run.exact(t, a)
        elif how == 'store': run.store(t, fl, accesses(t))
        elif how == 'soft': run.softly(t, fl, sorted(n.df))
        else:
            T.append(ints(t, k)); o = [r for r in n.df if IDX[r] & FLT]
            if o: run.other(sorted(o))
        if act[k] and (hp[k] | bases[k]) >> act[k][1] & 1:
            d, s, c = act[k]
            if any(hl[x] >> d & 1 and hp[x] >> d & 1 for x in n.succ): T.append(f'hp{d} = hp{s} + ({c});'); pdecl |= 1 << d | 1 << s
    run.close(0); T.append('}')
    H = [proto(name, f0) + '\n{\nGM_FIXED_AT']
    if decl & ALL: H.append(lst('D', decl))
    E = []
    for a, l in resume:
        if l not in lab: continue
        k = lab[l]; m = hp[k] & hl[k] if hp[k] is not None else 0; pdecl |= m
        E.append(f'case 0x{a}u: {lst("LD", real(live[k]) & decl)} {hosts(m)} goto {l};')
    nt = len(T); T += E; hq = rounded(T); E = T[nt:]; del T[nt:]; pd = ' '.join([f'uint8_t* hp{i};' for i in range(32) if pdecl >> i & 1] + [f'uint8_t* hq{i};' for i in sorted(hq)])
    if pd: H.append(pd)
    if run.names: H.append('float ' + ', '.join(sorted(run.names)) + ';')
    if own:
        w = {x for t in T for x in re.findall(r'\bm\d+_', t)}; f = {x for t in T for c in re.findall(r'\bFGM_(?:[LS]F|[LS]QV)\([^;]*', t) for x in re.findall(r'\bm\d+_', c)}
        H += [f'{t} ' + ', '.join(f'{v} = 0' for v in sorted(z)) + ';' for t, z in (('uint32_t', w - f), ('float', f)) if z]
    if loc: H.append('int32_t bud = ctx->budget;')
    if E: H += ['if (__builtin_expect(resume, 0)) switch (resume) {'] + E + ['default: break; }']
    H.append(lst('LD', real(live[0]) & decl & ~mypar))
    for r, w in sig(f0)[0] if noret else ():
        if IDX[r] & real(live[0]): H.append(f'{lean.rtext("W", r).rstrip(";")} = ' + (f'GM_XU(p{r[0]}{r[1]})' if w == 32 and not A32 & IDX[r] else f'p{r[0]}{r[1]}') + ';')
    return '\n'.join(t for t in H + T if t)

def load():
    import pickle
    facts, ind, ents, el = pickle.load(open(S.R + '/build/summary.pickle', 'rb')); inside = {}
    for q, xs in ents.items():
        for x in xs: inside.setdefault((q[0], x), []).append(q)
    # an overlay may also call inside main
    return facts, ind, ents, inside, el
def thunk(name, f, pre=''):
    """how a call through a register gets into a function: void t_NAME(void), arguments and results in the context. f: its facts"""
    s = sig(f)
    if s is None: return f'{pre}void t_{name}(void) {{ const uint32_t ra_ = ((LCtx*)GM_CTX)->g[31]; GM_CALLX({name}(0), ra_); }}'
    c = ', '.join(f'(uint32_t)ctx->g[{r[1]}]' if w == 32 else f'ctx->{"g" if r[0] == "G" else "f_"}[{r[1]}]' for r, w in s[0]); c = f'{name}({c})'
    # this drawing effect takes its object from the caller's s0. The only caller (0x1c18d0) has the same address in a0, and only a0 is handed over
    if name.endswith('_0x1cc358'): assert c.count('ctx->g[16]') == 1; c = c.replace('ctx->g[16]', 'ctx->g[4]')
    if s[1]: c = f'ctx->g[2] = {taken(f, c)}' if s[1][0] == 'G' else f'ctx->f_[0] = {c}'
    return f'{pre}void t_{name}(void) {{ LCtx* const ctx = (LCtx*)GM_CTX; {c}; }}'
def translate(paths, names, summ, mod='main', extra={}, poison=False):
    out = []
    for p in paths:
        t = open(p).read(); a = int(p.rsplit('_0x', 1)[1][:-4], 16); m = next(lean.FUNC.finditer(t))
        f = function(m[1], a, t[m.end():t.rindex('\n}') + 1], names, summ, mod, tuple(sorted(summ[2].get((mod, a), ()))), extra.get(a, 0), poison); assert f.count('{') == f.count('}'), 'braces do not match'; out.append(f)
    return '\n\n'.join(out)
