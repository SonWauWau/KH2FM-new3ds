"""Register facts about every function, from the whole game (main program and overlays): what it and everything it calls may read before
writing, may write, always writes, which registers any caller still needs after it returns, and which registers hold a sign extended
32 bit value at the start and at a return. tools/lean_fast.py uses them to save and load fewer registers.
Sound as long as every call is seen. Calls through a register go only to functions in 'ind' (address found in the data or the code); gm_lookup must stop the program loudly when another function is called that way.
usage: lean_sum.py    writes build/summary.pickle"""
import re, os, sys, glob, pickle, struct, bisect
from multiprocessing import Pool
R = os.path.expanduser('~/kh2-3ds'); sys.path.insert(0, R + '/tools'); import lean
MODS = ['main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title']
REGS = [('G', str(i)) for i in range(32)] + [('H', str(i)) for i in range(32)] + [('F', str(i)) for i in range(32)] + [('V', str(i), str(l)) for i in range(32) for l in range(4)] \
     + [('A', str(l)) for l in range(4)] + [(x,) for x in ('FC', 'CC', 'FA', 'Q', 'LO', 'HI', 'LO1', 'HI1', 'SA')] \
     + [('S' + r, str(i)) for r in 'GH' for i in (*range(16, 24), 28, 29, 30, 31)] + [('SF', str(i)) for i in range(20, 32)]      # SG(16): what G(16) held at the start, see elide
SHR = [('G', str(i)) for i in range(4, 12)] + [('H', str(i)) for i in range(4, 12)] + [('F', str(i)) for i in range(12, 20)]
# second bits of the argument registers, for "an indirect call may take this as an argument": unlike real reads these end at any call before
IDX = {r: 1 << i for i, r in enumerate(REGS)}; NR = len(REGS); ALL = (1 << NR) - 1; SREG = sum(IDX[r] for r in REGS if r[0] in ('SG', 'SH', 'SF')); SH = ((1 << len(SHR)) - 1) << NR; GALL = (1 << 32) - 1
def mask(rs):
    m = 0
    for r in rs: m |= IDX[r]
    return m
_G, _H, _F = 0xff << 4, 0xff << 36, 0xff << 76
def shadow(m): return ((m >> 4 & 0xff) | (m >> 36 & 0xff) << 8 | (m >> 76 & 0xff) << 16) << NR       # argument registers of m, as second bits
def real(m): s = m >> NR; return (m & ALL) | (s & 0xff) << 4 | (s >> 8 & 0xff) << 36 | (s >> 16 & 0xff) << 76
def unmask(m): return {r for i, r in enumerate(REGS) if m >> i & 1}
def g(*n): return mask(('G', str(i)) for i in n)
ARGS = g(4, 5, 6, 7, 8, 9, 10, 11, 28, 29, 30, 31) | mask(('F', str(i)) for i in range(12, 20))
# system calls and the native library functions: what they may read and write (ps2xRuntime reads v0, v1, a0-a3, t0-t3, gp, sp, ra, f12-f19)
OPR = ARGS | g(2, 3, 16, 17); OPW = g(*range(1, 16), 24, 25) | mask(('H', str(i)) for i in range(1, 16)) | mask(('F', str(i)) for i in range(20))

# what an indirect call hands over and gets back: here, and only here, the normal calling rules are taken for granted (a caller that only has a
# pointer cannot know more). Vector registers do not pass such a call: the 23 functions that could take one read only leftover lanes (looked through one by one)
VEC = mask(r for r in REGS if r[0] in 'VAQ'); SAVED = g(*range(16, 24), 28, 29, 30, 31) | mask(('H', str(i)) for i in (*range(16, 24), 28, 29, 30, 31)) | mask(('F', str(i)) for i in range(20, 32))
AR = mask(SHR); INDR = (ARGS & ~AR) | shadow(AR); INDL = g(2, 3) | mask([('H', '2'), ('F', '0'), ('F', '1')]) | SAVED

def flows(pc, o):
    """registers needed before a block when o are needed after it: a statement that only sets registers counts when one of them is needed"""
    po, c = pc; v = c.get(o)
    if v is None:
        v = o
        for u, kl, q in reversed(po):
            if not q or v & q: v = u | v & ~kl
        if len(c) > 40: c.clear()
        c[o] = v
    return v
def flows2(pc, o, a):
    """the same with a second set along: of the registers needed, those that something here really reads (not only passes on)"""
    po, c = pc; v = c.get((o, a))
    if v is None:
        v = o; w = a
        for u, kl, q in reversed(po):
            if not q or v & q: v = u | v & ~kl; w = u | w & ~kl
        if len(c) > 40: c.clear()
        c[(o, a)] = v = (v, w)
    return v
def weak(m): return m if os.environ.get('STRONG') else (m & ~AR) | shadow(m)                  # what a call takes as arguments
A32 = g(28, 29, 31)                                                       # only ever hold addresses or are saved and restored: always sign extended, high half 0
ONE = r'(?:GM_U64\(G\((\d+)\)\)|\(uint64_t\)\(uint16_t\)\d+|0ull)'
LOG = re.compile(r'GM_SETU64\(WG\(\d+\), ~?\(?' + ONE + r' ([|&^]) ' + ONE + r'\)?\);')
MOV = re.compile(r'GM_SETU64\(WG\((\d+)\), \(uint64_t\)(?:GM_U64\(G\((\d+)\)\)|0ull) \+ \(uint64_t\)(?:GM_U64\(G\((\d+)\)\)|0ull)\);')
def sx_ops(n):
    """for each G register the node sets: (bit, None: becomes sign extended | mask: only if all these are | -1: unknown)"""
    o = []; t = n.text
    for r in n.df:
        if r[0] != 'G': continue
        d = r[1]; b = IDX[r]; keep = b if n.may else 0
        w = re.findall(r'(\w+)\((?:\([^()]*\) *)?WG\(' + d + r'\)(, \(uint(?:8|16)_t\))?', t)
        if len(w) == t.count(f'WG({d})') and all(x[0] == 'GM_SETS32' or x[0] == 'GM_SETZ32' and x[1] for x in w): v = keep or None
        elif (m := MOV.fullmatch(t)): v = -1 if m[2] and m[3] else IDX[('G', m[2] or m[3])] if m[2] or m[3] else None
        elif (m := LOG.fullmatch(t)): v = None if m[2] == '&' and 'uint16_t' in t else mask(('G', x) for x in (m[1], m[3]) if x) or None
        elif re.fullmatch(r'GM_SETU64\(WG\(\d+\), .* \? 1 : 0\);', t): v = None
        elif (m := re.fullmatch(r'if \(GM_U64\(G\(\d+\)\) [!=]= 0\) GM_SETU64\(WG\(\d+\), (?:0ull|GM_U64\(G\((\d+)\)\))\);', t)): v = b | (IDX[('G', m[1])] if m[1] else 0)
        else: v = -1
        o.append((b, v))
    return o
def sx_step(st, ops):
    n = st
    for b, v in ops: n = n | b if v is None or (v != -1 and st & v == v) else n & ~b
    return n

KEPT = g(*range(16, 24), 28, 29, 30, 31) | mask(('H', str(i)) for i in (*range(16, 24), 28, 29, 30, 31)) | mask(('F', str(i)) for i in range(20, 32))
W29 = re.compile(r'(WRITE64|GM_SQ|GM_SF)\(ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\), (?:GM_U64\()?([GF])\((\d+)\)'); WANY = re.compile(r'(WRITE\d+U?|GM_SQV|GM_SQ|GM_SF)\(ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)')
R29 = re.compile(r'(?:GM_SETU64\(WG\((\d+)\), READ64\(|WF\((\d+)\) = GM_LF\(|GM_LQ\(WG\((\d+)\), WH\(\d+\), )ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)')
ADI = re.compile(r'GM_SETS32\(WG\((\d+)\), \(int32_t\)ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)\);'); JT = re.compile(r'const uint32_t jumpTarget = GM_U32\(G\((\d+)\)\);')
SMV = re.compile(r'(?:GM_SETU64\(W|W)(S?[GHF])\((\d+)\)(?:, | = )(?:GM_U64\()?(S?[GHF])\((\d+)\)\)*;')
def sg(k): k = int(k) & 0xFFFFFFFF; return k - (1 << 32) if k >> 31 else k
def kops(n):
    """what the node does to saved registers and the stack frame"""
    t = n.text; o = []; m = W29.match(t); w = WANY.search(t); r = R29.match(t); a = ADI.fullmatch(t); v = MOV.fullmatch(t); j = JT.fullmatch(t)
    s = SMV.fullmatch(t)
    if s: return [('add', s[1] + s[2], s[3] + s[4], 0)]
    if m: o.append(('st', m[4] + m[5], m[2], sg(m[3]), {'WRITE64': 8, 'GM_SQ': 16, 'GM_SF': 4}[m[1]])); o += [('sth', 'H' + m[5], m[2], sg(m[3]) + 8)] if m[1] == 'GM_SQ' else []
    elif w or 'aligned_addr' in t and 'WRITE' in t:
        q = re.search(r'ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)', t); z = re.match(r'(?:WRITE(\d+)U?|GM_S(F))\(', t); al = 'aligned_addr' in t; o.append(('st', None, q[1], sg(q[2]) - 7 * al, 15 if al else int(z[1]) // 8 if z and z[1] else 4 if z else 16))
    if r: o += ([('ld', 'H' + r[3], r[4], sg(r[5]) + 8)] if r[3] else []) + [('ld', 'F' + r[2] if r[2] else 'G' + (r[1] or r[3]), r[4], sg(r[5]))]
    elif a: o.append(('add', 'G' + a[1], 'G' + a[2], sg(a[3])))
    elif v and not (v[2] and v[3]) and (v[2] or v[3]): o.append(('add', 'G' + v[1], 'G' + (v[2] or v[3]), 0))
    else: o += [('kill', x[0] + x[1]) for x in n.df if x[0] in 'GHF' and len(x) == 2]
    if j: o.append(('jt', 'G' + j[1]))
    return o
KREG = [(r, r[0] + r[1]) for r in unmask(KEPT)]
def kstep(st, ops):
    """st: register or stack offset -> (register whose first value it holds, plus a constant)"""
    for o in ops:
        if o[0] == 'st':
            b = st.get('G' + o[2])
            if b and b[0] == 'G29':
                at = b[1] + o[3]
                for x in [x for x in st if type(x) is int and x < at + o[4] and at < x + (4 if st[x][0][0] == 'F' else 8)]: del st[x]
                v = st.get(o[1]) if o[1] else None
                if v and (o[4] >= 8 or v[0][0] == 'F'): st[at] = v
        elif o[0] == 'sth':                                                # the upper half, right after 'st' cleared the 16 bytes
            b = st.get('G' + o[2]); v = st.get(o[1])
            if b and b[0] == 'G29' and v: st[b[1] + o[3]] = v
        elif o[0] == 'ld':
            b = st.get('G' + o[2]); v = st.get(b[1] + o[3]) if b and b[0] == 'G29' else None
            if v and v[0][0] == o[1][0]: st[o[1]] = v
            else: st.pop(o[1], None)
        elif o[0] == 'add':
            v = st.get(o[2])
            if v: st[o[1]] = (v[0], v[1] + o[3])
            else: st.pop(o[1], None)
        elif o[0] == 'jt':
            v = st.get(o[1]); st.pop('jt', None)
            if v: st['jt'] = v
        else: st.pop(o[1], None)
    return st

MEM = re.compile(r'\b(READ|WRITE|GM_L[FQ]V?|GM_S[FQ]V?)(\d*)U?\('); BASE = re.compile(r'ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)')
def elide(N, change=True):
    """A function saves registers on the stack and loads them back before it returns. Taken for granted: nobody else looks at or writes to these places.
    Then the C++ keeps them in host variables (SG, SH, SF), which cost nothing when the register's value is not needed.
    Changes N (lean.flow must run again). Returns (places, [(call target, sp there)], own accesses above the start sp) or None when the frame is not a simple one"""
    n = len(N); inn = [None] * n; inn[0] = {x: (x, 0) for r, x in KREG}; w = [0]; ko = [kops(x) if x.kind == 'op' else [] for x in N]
    while w:
        k = w.pop(); x = N[k]; st = dict(inn[k])
        if x.kind in ('call', 'opaque'): [st.pop(y, None) for y in list(st) if type(y) is str and y != 'jt' and (y == 'G31' and x.kind == 'call' or not IDX[(y[0], y[1:])] & KEPT)]
        elif x.kind == 'op': kstep(st, ko[k])
        for s in x.succ:
            if inn[s] is None: inn[s] = st; w.append(s)
            else:
                z = {y: v for y, v in inn[s].items() if st.get(y) == v}
                if len(z) != len(inn[s]): inn[s] = z; w.append(s)
    slot = {}; other = []; calls = []; above = set(); bad = set(); fine = True
    for k, x in enumerate(N):
        st = inn[k]
        if st is None: continue
        sp = st.get('G29')
        if x.kind in ('ret', 'tail') and sp != ('G29', 0): fine = False
        if x.kind in ('call', 'tail'): calls.append((x.args, sp[1] if sp and sp[0] == 'G29' else None))
        if x.kind not in ('op', 'brace') or not MEM.search(x.text): continue
        if x.kind == 'op' and (m := W29.match(x.text)) and (b := st.get('G' + m[2])) and b[0] == 'G29':      # saves a register that still has its first value
            r = m[4] + m[5]; q = m[1] == 'GM_SQ'; at = b[1] + sg(m[3])
            if (r[0], r[1:]) in IDX and IDX[(r[0], r[1:])] & KEPT and st.get(r) == (r, 0) and (not q or st.get('H' + m[5]) == ('H' + m[5], 0)) and (m[1] == 'GM_SF') == (r[0] == 'F') and at < 0:
                slot.setdefault((at, r, 16 if q else 4 if r[0] == 'F' else 8), []).append((k, 's')); continue
        if x.kind == 'op' and (m := R29.match(x.text)) and (b := st.get('G' + m[4])) and b[0] == 'G29':      # loads it back
            r = 'F' + m[2] if m[2] else 'G' + (m[1] or m[3]); at = b[1] + sg(m[5]); q = bool(m[3])
            if st.get(at) == (r, 0) and (not q or st.get(at + 8) == ('H' + r[1:], 0)) and x.text.count('ADD32(') == 1:
                slot.setdefault((at, r, 16 if q else 4 if r[0] == 'F' else 8), []).append((k, 'l')); continue
        for m in BASE.finditer(x.text):
            b = st.get('G' + m[1])
            if b and b[0] == 'G29':
                z = [int(d) // 8 if d else 4 if o.endswith('F') else 16 for o, d in MEM.findall(x.text)]; z = max(z); a = b[1] + sg(m[2]); lo = a - (7 if 'aligned_addr' in x.text else 0) if z < 16 else a & ~15
                other.append((lo, a + z))
                if a + z > 0: above.add((a, z))
    if not fine: return None if not change else False
    keys = list(slot)
    for s in keys:
        a, r, z = s; e = a + z
        if any(lo < e and a < hi for lo, hi in other) or any(t != s and t[0] < e and a < t[0] + t[2] for t in keys): bad.add(s)
        if not any(w == 's' for k, w in slot[s]): bad.add(s)
    keys = [s for s in keys if s not in bad]
    if change:
        new = {}
        for s in keys:
            a, r, z = s; i = r[1:]
            for k, w in slot[s]:
                if r[0] == 'F': t = [f'WSF({i}) = F({i});' if w == 's' else f'WF({i}) = SF({i});']
                else:
                    t = [f'GM_SETU64(WSG({i}), GM_U64(G({i})));' if w == 's' else f'GM_SETU64(WG({i}), SG({i}));']
                    if z == 16: t.append(f'GM_SETU64(WSH({i}), H({i}));' if w == 's' else f'GM_SETU64(WH({i}), SH({i}));')
                new[k] = [lean.Node('op', y) for y in t]
        N[:] = [y for k, x in enumerate(N) for y in new.get(k, [x])]
        return True
    return sorted((a, z) for a, r, z in keys), calls, sorted(above), sorted((a, r, z) for a, r, z in keys)

STD = re.compile(r'ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)'); FR1 = re.compile(r'(?<!\w)((?:READ|WRITE)(?:8|16|32|64)|GM_LF|GM_SF|READ128|WRITE128|GM_SQV|GM_SQ)\(' + STD.pattern); FR2 = re.compile(r'(GM_LQV|GM_LQ)\((.*), ' + STD.pattern + r'\);'); WIDE = {'READ128', 'WRITE128', 'GM_SQV', 'GM_SQ', 'GM_LQV', 'GM_LQ'}
def private(N, k_, summ, change=True):
    """The function's own variables on the stack, when it is certain that nobody else can reach them: it calls nobody (what it calls
    could look for arguments there), no address of the frame is stored, returned or calculated with (only constants added), and every access is at a known place. Then the C++ keeps each word in a
    host variable m<n>_ (n: words below the first stack pointer). A word that is read but was never set is 0; on the PS2 it is whatever was left there.
    Changes N (lean.flow must run again). Returns the places [(from, to)] below the first stack pointer and the base registers used, or None"""
    facts, ents = summ[0], summ[2]
    if k_ in ents or k_ not in facts or k_[0] == 'main' and k_[1] in NAT: return None
    n = len(N); inn = [None] * n; inn[0] = {'G29': ('G29', 0)}; ta = [0] * n; ta[0] = 1 << 29; w = [0]; ko = [[o for o in kops(x) if o[0] in ('add', 'kill', 'ld')] if x.kind == 'op' else [] for x in N]
    def callee(x):
        f, t, r = x.args; a = int(f.rsplit('_0x', 1)[1], 16) if f else int(t[:-1], 16) if t.startswith('0x') else None
        return next((q for q in ((k_[0], a), ('main', a)) if q in facts), None) if a is not None else None
    if any(x.kind in ('opaque', 'call') or x.kind == 'tail' and not callee(x) for x in N): return None
    G29 = 1 << 29; gm = lambda s: mask(r for r in s if r[0] == 'G')
    while w:
        k = w.pop(); x = N[k]; st = dict(inn[k]); t = ta[k]                 # st: registers that are the first stack pointer plus a constant; t: registers that may depend on it
        if x.kind in ('op', 'brace'):
            st = {y: v for y, v in kstep(st, ko[k]).items() if type(y) is str and y[0] == 'G'}
            if x.kind == 'brace': [st.pop(r[0] + r[1], None) for r in x.df if r[0] == 'G']
            d = gm(x.df); hit = gm(x.use) & t and not re.search(r'READ\d|GM_L[FQ]', x.text) and not re.fullmatch(r'GM_SETU64\(WG\(\d+\), .* \? 1 : 0\);', x.text)
            t = (t if x.may else t & ~d) | (d if hit else 0)
        for s in x.succ:
            if inn[s] is None: inn[s] = st; ta[s] = t; w.append(s)
            else:
                z = {y: v for y, v in inn[s].items() if st.get(y) == v}; u = ta[s] | t
                if len(z) != len(inn[s]) or u != ta[s]: inn[s] = z; ta[s] = u; w.append(s)
    new = {}; place = set(); bases = set()
    for k, x in enumerate(N):
        if inn[k] is None: continue
        st = inn[k]; t = ta[k]; o = t & ~G29; s = x.text
        if x.kind == 'tail':
            if real(facts[callee(x)][0]) & o or st.get('G29') != ('G29', 0): return None
        elif x.kind == 'ret':
            if real(facts[k_][3]) & o or st.get('G29') != ('G29', 0): return None
        elif x.kind in ('op', 'brace'):
            if MEM.search(s) or 'aligned_addr' in s:
                m = FR1.search(s); m2 = FR2.fullmatch(s); b = [m[2]] if m else [m2[3]] if m2 else []
                if any(t >> int(g) & 1 for g in re.findall(r'(?<!W)G\((\d+)\)', STD.sub('', s))): return None      # an address of the frame is stored
                if not any(t >> int(g[0]) & 1 for g in STD.findall(s)): continue
                if len(STD.findall(s)) != 1 or len(b) != 1 or not st.get('G' + b[0]) or x.kind != 'op': return None
                f = m[1] if m else m2[1]; a = st['G' + b[0]][1] + sg((m or m2)[3 if m else 4]); z = 16 if f in WIDE else 4 if f[-1] == 'F' else int(re.sub(r'\D', '', f)) // 8
                if z == 16: a &= ~15                                       # the first stack pointer is a multiple of 16
                if a >= 0: continue
                if a + z > 0 or a % z: return None
                place.add((a, z)); bases.add(int(b[0])); v = ', '.join(f'm{-(a + i) // 4}_' for i in range(0, z, 4)) if z >= 4 else f'm{-(a & ~3) // 4}_, {(a & 3) * 8}'
                new[k] = FR1.sub(lambda q: f'F{q[1]}({v}', s, count=1) if m else f'F{f}({m2[2]}, {v});'
            elif gm(x.use) & t and any(r[0] != 'G' for r in x.df): return None      # moved to where it is no longer followed
    if not place: return None
    if change:
        for k, s in new.items(): N[k].text = s
    return sorted(place), bases

def one(a):
    """one function as basic blocks: [use, kill, sx ops, successors, end]; end: None or (kind, target)"""
    mod, p, starts, entries, el = a; t = open(p).read(); fs = list(lean.FUNC.finditer(t)); m = fs[0]; assert len(fs) == 1
    N, resume = lean.parse(t[m.end():t.rindex('\n}') + 1], {}, entries); N = lean.prep(lean.jumps(N, {})); lab = lean.flow(N); lean.unpause(N)
    if el and elide(N): lab = lean.flow(N)
    n = len(N); pred = [0] * n; may = stop = 0; con = set(); lui = {}
    hit = set(); w = [0] + [lab[l] for a, l in resume if l.startswith('label_ent_')]
    while w:                                                               # only what can be reached
        k = w.pop()
        if k not in hit: hit.add(k); w += N[k].succ
    # setjmp and the task switch keep their return address outside the stack: somebody may come back to it a second time
    stop = int(any(i in hit and x.kind == 'op' and re.search(r'(?:WRITE\d+|GM_SQ)\(', x.text) and 'G(31)' in x.text and 'G(29)' not in x.text for i, x in enumerate(N)))
    for i, x in enumerate(N):
        if i not in hit: x.kind = 'op'; x.text = ''; x.use = set(); x.df = set(); x.succ = []
    for x in N:
        for s in x.succ: pred[s] += 1
        may |= mask(x.df) & ~SREG
        if x.kind == 'op':
            con |= {v for v in (int(c, 0) for c in re.findall(r'\b(0x[0-9A-Fa-f]+|\d{7,10})u?\b', x.text)) if v in starts}
            q = re.match(r'GM_SETS32\(WG\((\d+)\), \(int32_t\)\(\(uint32_t\)(\d+) << 16\)\);', x.text)
            if q: lui.setdefault(q[1], set()).add(int(q[2]) << 16)
    for x in N:
        q = x.kind == 'op' and (re.search(r'ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)', x.text) or re.search(r'GM_U64\(G\((\d+)\)\) \| \(uint64_t\)\(uint16_t\)(\d+)', x.text))
        if q: con |= {v for h in lui.get(q[1], ()) if (v := h + int(q[2]) & 0xFFFFFFFF) in starts}
    ids = {}; B = []; k = 0
    lead = {0} | {lab[l] for a, l in resume if l in lab and lab[l] in hit} | {s for i, x in enumerate(N) for s in x.succ if pred[s] > 1 or len(x.succ) > 1 or s != i + 1}
    while k < n:
        if k not in hit: k += 1; continue
        ids[k] = len(B); x = N[k]
        if x.kind in ('call', 'tail', 'ret', 'opaque'):
            tg = None
            if x.kind in ('call', 'tail'):
                f, ta, r = x.args; tg = int(f.rsplit('_0x', 1)[1], 16) if f else int(ta[:-1], 16) if ta.startswith('0x') else 'IND'
                if x.kind == 'tail' and tg != 'IND' and tg <= int(p.rsplit('_0x', 1)[1][:-4], 16): stop = 1      # a jump back into another function can be a loop: it gets a safe point
            B.append([mask(x.use), 0, [], x.succ, (x.kind, tg), [('ra', x.args)] if x.kind == 'ret' else []]); k += 1; continue
        u = kl = 0; sx = []; ko = []; due = 0; po = []
        while True:
            um, dm = mask(x.use), mask(x.df)
            if x.kind == 'op' and JT.fullmatch(x.text) and 'G(31)' in x.text: um = 0      # counted at the return
            q = dm | shadow(dm) if lean.pure(x) else 0; h = dm | shadow(dm) if not x.may else 0
            if q or not po or po[-1][2]: po.append((um, h, q))
            else: po[-1] = (po[-1][0] | um & ~po[-1][1], po[-1][1] | h, 0)
            if not x.may: kl |= dm
            if x.kind == 'due': due = 1
            if x.kind == 'op': ko += kops(x)
            if x.df: sx += [sx_ops(x)] if x.kind != 'brace' else []
            k += 1
            if x.succ != [k] or k in lead or k >= n or N[k].kind in ('call', 'tail', 'ret', 'opaque'): break
            x = N[k]
        B.append([[po, {}], kl, [s for s in sx if s], x.succ, None, ko]); stop |= due
    for b in B: b[3] = [ids[s] for s in b[3] if s in ids]
    return mod, int(p.rsplit('_0x', 1)[1][:-4], 16), B, may, con, stop, {int(a, 16): ids[lab[l]] for a, l in resume if l.startswith('label_ent_') and lab[l] in ids}

# the speed test calls these and looks at the result: a float, an integer or none
TOPS = {0x11bd70: 'F', 0x1286d0: 'F', 0x1cbf50: 'F', 0x1450e8: '', 0x11d500: '', 0x16da20: '', 0x1589d0: '', 0x146cb0: 'I', 0x1c1938: '', 0x170188: '', 0x273180: 'I', 0x201ca0: '', 0x1a1aa0: '', 0x1e08c8: '', 0x319930: '', 0x2423a0: '', 0x155e30: 'I', 0x209df0: '', 0x132180: 'I', 0x159dc0: 'I'}
# the game's own task switch (a task has a stack of its own: gate 3 gives it a host stack, too, and writes these four by hand): start or go on with a task, setjmp,
# longjmp, swap. For everybody else they are like a library call: they read their arguments, change what a call may change and come back
NAT = {0x102350, 0x105550, 0x1055b8, 0x105620}
def calls(a):
    mod, p, starts, entries, el = a; t = open(p).read(); m = next(lean.FUNC.finditer(t)); N, resume = lean.parse(t[m.end():t.rindex('\n}') + 1], {}, entries); N = lean.prep(lean.jumps(N, {})); lean.flow(N); lean.unpause(N); e = elide(N, False)
    return a[0], int(p.rsplit('_0x', 1)[1][:-4], 16), {b[4][1] for b in one(a)[2] if b[4] and b[4][0] in ('call', 'tail')}, e and (e[0], [(int(x[0].rsplit('_0x', 1)[1], 16) if x[0] else int(x[1][:-1], 16) if x[1].startswith('0x') else 'IND', d) for x, d in e[1]], e[2])
G31_ = g(31)
def main():
    files = {m: sorted(f for f in glob.glob(f'{R}/generated/{m}/*_0x*.cpp') if 'gap_00367080' not in f) for m in MODS}
    st = {m: {int(f.rsplit('_0x', 1)[1][:-4], 16) for f in fs} for m, fs in files.items()}
    order = {m: sorted(st[m]) for m in MODS}; ents = {}; el = set()
    def find(m, a): return (m, a) if a in st[m] else ('main', a) if a in st['main'] else None
    def inside(m, a):
        """the function of m (or main) that has address a inside"""
        for mm in (m, 'main'):
            i = bisect.bisect_right(order[mm], a) - 1
            if i >= 0 and a < order[mm][i] + 0x20000: return mm, order[mm][i]
    sets = {m: frozenset(st[m] | st['main']) for m in MODS}      # one for all functions: one for each of them took 10 GB
    for rnd in range(2):                                                   # the second time with the addresses inside functions as entries
        with Pool(int(os.environ.get("KH2_JOBS") or 10)) as P: res = P.map(one if rnd else calls, [(m, f, sets[m], tuple(sorted(ents.get((m, int(f.rsplit('_0x', 1)[1][:-4], 16)), ()))), (m, int(f.rsplit('_0x', 1)[1][:-4], 16)) in el) for m, fs in files.items() for f in fs], 60)
        if rnd: break
        for m, a, ts, e in res:
            for t in ts:
                if t != 'IND' and not find(m, t) and (q := inside(m, t)): ents.setdefault(q, set()).add(t)
        # which functions keep saved registers in host variables: a simple frame, entered only at the start, and nothing they call reaches up into it
        fr = {(m, a): e for m, a, ts, e in res if e and (m, a) not in ents and not (m == 'main' and a in NAT)}; up = {(m, a): set(e[2]) for m, a, ts, e in res if e}; ch = True
        to = {k: [(find(k[0], t), d) for t, d in e[1] if t != 'IND'] for (k, e) in (((m, a), e) for m, a, ts, e in res) if e}
        while ch:
            ch = False
            for k, c in to.items():
                for t, d in c:
                    if t and d is not None and t in up and t != k:
                        for a, z in up[t]:
                            if -64 <= a + d + z - 1 < 4096 and a + d + z > 0 and (a + d, z) not in up[k]: up[k].add((a + d, z)); ch = True
        el = set(); deep = 0; keepers = {(l.split()[0], int(l.split()[1], 16)) for l in open(R + '/tools/keep_saves.txt') if l.strip() and l[0] != '#'}      # found by tools/mass_test.py: somebody reads what they leave on the stack
        for k, (slots, c, ab) in fr.items():
            hit = {s for t, d in to[k] if t and d is not None for a, z in up.get(t, ()) for s in slots if a + d < s[0] + s[1] and s[0] < a + d + z}
            odd = [t for t, d in to[k] if t and d is None and up.get(t)]
            if hit or odd or k in keepers: deep += 1
            elif slots: el.add(k)
        print(len(el), 'functions keep their saved registers in host variables;', deep, 'do not because somebody else looks into their frame;', sum(1 for m, a, ts, e in res if not e), 'have an unusual frame')
    F = {(m, a): (B, may, sp) for m, a, B, may, c, sp, en in res}; E = {(m, a, x): i for m, a, B, may, c, sp, en in res for x, i in en.items()}; taken = set()
    for a in NAT: F[('main', a)] = ([[mask(()), 0, [], [1], ('opaque', None), []], [G31_, 0, [], [], ('ret', None), [('ra', 'GM_U32(G(31))')]]], OPW, 0)
    print(len(F), 'functions,', sum(map(len, ents.values())), 'addresses inside functions are called,', len(E), 'found')
    for m, a, B, may, c, sp, en in res: taken |= {find(m, x) for x in c}
    nc = len(taken)
    for m in MODS:
        f = R + '/assets/SLPM_666.75' if m == 'main' else next(x for x in glob.glob(R + '/assets/**/*', recursive=True) if m[4:] in os.path.basename(x).lower() and os.path.isfile(x))
        d = open(f, 'rb').read(); d = d[:len(d) & ~3]
        taken |= {x for v in set(struct.unpack(f'<{len(d)//4}I', d)) if (x := find(m, v))}
    # every call: known function, a function and an address inside it, 'IND' (through a register) or 'UNK' (nothing there)
    callers = {k: set() for k in F}; unk = 0
    for (m, a), (B, may, sp) in F.items():
        for b in B:
            if b[4] and b[4][0] in ('call', 'tail') and b[4][1] != 'IND':
                t = b[4][1]; q = find(m, t); i = None if q else inside(m, t)
                if not q and i and (*i, t) in E: q = (*i, t)
                elif not q:
                    o = [(x, t) for x in MODS if t in st[x]]                # main calls an overlay
                    if o: taken |= set(o); q = 'IND'
                    else: unk += 1; q = 'UNK'
                b[4] = (b[4][0], q)
                if q[:2] in F: callers[q[:2]].add((m, a))
    taken.add(('main', 0x1450e8))                                          # a test function that nothing in the game seems to call
    ind = taken - {None}; ind |= {('main', min(st['main'], key=lambda a: abs(a - 0x100008)))}
    tops = lambda k: {b[4][1][:2] for b in F[k][0] if b[4] and b[4][0] in ('call', 'tail') and type(b[4][1]) is tuple}
    reach = set(ind); w = list(ind)
    while w:
        for t in tops(w.pop()) - reach: reach.add(t); w.append(t)
    print(len(taken), 'addresses found in data or code,', len(reach), 'functions can be reached')
    for k in set(F) - reach: F[k] = (F[k][0], 0, 1); callers[k] = set()
    dead = set(F) - reach; callers = {k: c - dead for k, c in callers.items()}; full = F; F = {k: v for k, v in F.items() if k in reach}; E = {x: i for x, i in E.items() if x[:2] in reach}
    # functions that never return (Exit, abort and what always ends there): the code after a call of one of them is never reached
    back = set(); work = set(F) - {('main', 0x305240)}
    def ways(k):
        """blocks that can be reached, and whether the function can return"""
        B = F[k][0]; w = [0] + [E[x] for x in eofk.get(k, ())]; seen = set(w); r = False
        while w:
            b = w.pop(); e = B[b][4]
            if e and e[0] in ('call', 'tail') and type(e[1]) is tuple and e[1][:2] not in back: continue
            if e and e[0] in ('ret', 'tail'): r = True
            for s in B[b][3]:
                if s not in seen: seen.add(s); w.append(s)
        return seen, r
    eofk = {}
    for x in E: eofk.setdefault(x[:2], []).append(x)
    while work:
        new = {k for k in work if k not in back and ways(k)[1]}; back |= new; work = {c for k in new for c in callers[k]} - back - {('main', 0x305240)}
    cut = 0
    for k in F:
        B = F[k][0]; seen = ways(k)[0]
        for i, b in enumerate(B):
            if i not in seen: cut += 1; B[i] = [[[(0, 0, 0)], {}], 0, [], [], None, []]
            elif b[4] and b[4][0] == 'call' and type(b[4][1]) is tuple and b[4][1][:2] not in back: b[3] = []
    print(len(F) - len(back), 'functions never return:', ' '.join(f'{m[-5:]}:{a:x}' for m, a in sorted(set(F) - back)[:24]), '...', cut, 'blocks after them are never reached')
    # an overlay is loaded into the same place as others: every call from main into an overlay goes through a register or is UNK
    icallers = [k for k, (B, *_) in F.items() if any(b[4] and b[4][1] == 'IND' for b in B)]
    print(nc, 'addresses in code,', len(ind), 'functions that can be called through a register,', unk, 'calls to nothing')
    top = lambda t: t[:2] if type(t) is tuple else t
    mayw = {k: v[1] for k, v in F.items()}; mayw['UNK'] = 0; mayw['IND'] = 0; cal = {k: {top(b[4][1]) for b in v[0] if b[4] and b[4][0] in ('call', 'tail')} for k, v in F.items()}
    for k, v in F.items():
        if any(b[4] and b[4][0] == 'opaque' for b in v[0]): mayw[k] |= OPW
    ch = True
    while ch:
        ch = False; i = mayw['IND']
        for k in ind: i |= mayw[k]
        mayw['IND'] = i & ~KEPT                                            # what the calling rules say: a function called through a pointer gives saved registers back
        for k, c in cal.items():
            o = mayw[k]
            for t in c: o |= mayw[t]
            if o != mayw[k]: mayw[k] = o; ch = True
    # registers a function gives back unchanged. Taken for granted: nobody writes into another function's saved registers on the stack.
    RET = 1 << NR + 40; kept = {k: KEPT | RET for k in F}; kept['UNK'] = kept['IND'] = KEPT      # RET: always returns to its caller's address
    work = set(F); n = 0
    while work:
        nxt = set()
        for k in work:
            n += 1; B = F[k][0]; inn = {0: {x: (x, 0) for r, x in KREG}}; q = [0]; r = KEPT | RET
            while q:
                b = q.pop(); u, kl, sx, su, e, ko = B[b]; st = dict(inn[b])
                if e and e[0] == 'opaque': [st.pop(x, None) for x in list(st) if type(x) is str and x != 'jt' and x[0] != 'S' and IDX[(x[0], x[1:])] & OPW]
                elif e and e[0] in ('call', 'tail'):
                    t = top(e[1]); lost = mayw[t] & ~kept[t] | (g(31) if e[0] == 'call' else 0); [st.pop(x, None) for x in list(st) if type(x) is str and x != 'jt' and x[0] != 'S' and IDX[(x[0], x[1:])] & lost]
                elif not e: kstep(st, ko)
                if e and e[0] in ('ret', 'tail'):
                    for x, y in KREG:
                        if st.get(y) != (y, 0): r &= ~IDX[x]
                    if e[0] == 'tail': r &= kept[top(e[1])] | ~RET if st.get('G31') == ('G31', 0) else ~RET
                    elif not (ko[0][1] == 'jumpTarget' and st.get('jt') == ('G31', 0) or 'G(31)' in str(ko[0][1]) and st.get('G31') == ('G31', 0)): r &= ~RET
                for s in su:
                    if s not in inn: inn[s] = st; q.append(s)
                    else:
                        z = {x: v for x, v in inn[s].items() if st.get(x) == v}
                        if len(z) != len(inn[s]): inn[s] = z; q.append(s)
            if r != kept[k]: kept[k] = r; nxt |= callers[k]
        work = nxt
    print('kept registers', n, 'steps;', sum(kept[k] & mayw[k] & KEPT == mayw[k] & KEPT for k in F), 'functions keep all saved registers,', sum(bool(kept[k] & RET) for k in F), 'always return to the caller; not through a register:', [f'{m}:{a:x}' for m, a in ind if ~kept[(m, a)] & mayw[(m, a)] & KEPT][:12])
    # functions without a safe point in themselves and everything they call
    stop = {k: bool(F[k][2]) or any(b[4] and (b[4][0] == 'opaque' or b[4][1] in ('IND', 'UNK') or b[4][0] != 'ret' and len(b[4][1]) == 3) for b in F[k][0]) for k in F}; ch = True
    while ch:
        ch = False
        for k, c in cal.items():
            if not stop[k] and any(stop.get(t, True) or not kept[t] & RET for t in c): stop[k] = ch = True      # or that may not come back here
    direct = {k for k in F if kept[k] & RET} - {x[:2] for x in E} - {('main', a) for a in NAT}; print(len(direct), 'functions get their arguments in host registers;', sum(not stop[k] for k in F), 'have no safe point;', 'do not always return to the caller:', [f'{m}:{a:x}' for m, a in sorted(k for k in F if not kept[k] & RET)][:40], sum(not kept[k] & RET for k in F))
    keepall = {t: mayw[t] & kept[t] & KEPT for t in mayw}; mayw = {t: m & ~keepall[t] for t, m in mayw.items()}
    G31 = g(31)
    def users(k): return callers[k] | (set(icallers) if k in ind else set())
    def solve(val, step, name):                                            # repeats step(k) for all k whose callees changed
        work = set(F); n = 0
        while work:
            nxt = set(); ic = False
            for k in work:
                n += 1; v = step(k)
                if v != val[k]:
                    val[k] = v; nxt |= callers[k]
                    if k in ind: ic = True
            if ic:
                i = val['IND']; j = fold[name](val[k] for k in ind)
                if j != i: val['IND'] = j; nxt |= set(icallers)
            work = nxt
        print(name, n, 'steps')
    def orall(vs):
        r = 0
        for v in vs: r |= v
        return r
    def andall(vs):
        r = ALL
        for v in vs: r &= v
        return r
    fold = {'mustw': andall, 'reads': lambda vs: (lambda x: (x | shadow(x)) & INDR)(orall(vs))}
    mustw = {k: ALL for k in F}; mustw['UNK'] = ALL; mustw['IND'] = ALL
    mw = lambda t: mustw[t] & ~keepall[t] & ~SREG if type(t) is str or len(t) == 2 else 0      # what a caller sees. A register that the function gives back is not among them: the caller has it in a host variable
    back_ = lambda k: lr[k] & ~(kept[k] & KEPT)
    def smust(k):
        B = F[k][0]; W = [ALL] * len(B); W[0] = 0; r = ALL; ch = True; inn = [ALL] * len(B)
        inn[0] = 0
        work = [0]; seen = set()
        while work:
            b = work.pop(); u, kl, sx, su, e, ko = B[b]; o = inn[b] | kl
            seen.add(b)
            if e and e[0] in ('call', 'tail'): o |= mw(e[1])
            for s in su:
                x = inn[s] & o
                if x != inn[s] or s not in seen: inn[s] = x; work.append(s)
        for b in seen:
            e = B[b][4]
            if e and e[0] == 'ret': r &= inn[b]
            elif e and e[0] == 'tail': r &= inn[b] | mw(e[1])
        return r
    solve(mustw, smust, 'mustw')
    reads = {k: 0 for k in F}; reads['UNK'] = 0; reads['IND'] = 0; lr = {k: 0 for k in F}; lr['UNK'] = lr['IND'] = 0
    rd = lambda t: reads[t] if type(t) is tuple and len(t) == 3 else weak(reads[t])
    def live(k, ret):
        B = F[k][0]; L = [0] * len(B); ch = True
        while ch:
            ch = False
            for b in range(len(B) - 1, -1, -1):
                u, kl, sx, su, e, ko = B[b]; o = 0
                for s in su: o |= L[s]
                if not e: v = flows(u, o)
                elif e[0] == 'ret': v = (0 if k in direct else u | G31) | ret
                elif e[0] == 'opaque': v = weak(OPR) | (o & ALL)
                elif e[0] == 'call': v = u | rd(e[1]) | (o & ALL & ~mw(e[1]))
                else: v = u | rd(e[1]) | (ret & ~mw(e[1])) | (G31 if k not in direct and top(e[1]) in direct else 0)      # such a target does not say where to go on: its caller does
                if v != L[b]: L[b] = v; ch = True
        return L
    def live2(k, ret):
        """live(k, ret), and which of those registers k or its callees read themselves. A value that only ends up in a result counts when the result is needed"""
        B = F[k][0]; L = [(0, 0)] * len(B); ch = True
        while ch:
            ch = False
            for b in range(len(B) - 1, -1, -1):
                u, kl, sx, su, e, ko = B[b]; o = p = 0
                for s in su: o |= L[s][0]; p |= L[s][1]
                if not e: v = flows2(u, o, p)
                elif e[0] == 'ret': w = 0 if k in direct else u | G31; v = (w | ret, w)
                elif e[0] == 'opaque': w = weak(OPR); v = (w | (o & ALL), w | (p & ALL))
                elif e[0] == 'call': w = u | rd(e[1]); m = ALL & ~mw(e[1]); v = (w | (o & m), w | (p & m))
                else: w = u | rd(e[1]) | (G31 if k not in direct and top(e[1]) in direct else 0); v = (w | (ret & ~mw(e[1])), w)
                if v != L[b]: L[b] = v; ch = True
        return L
    for x in E: reads[x] = 0
    eof = {}
    for x in E: eof.setdefault(x[:2], []).append(x)
    def sreads(k):
        L = live(k, 0)
        for x in eof.get(k, ()):
            if reads[x] != L[E[x]]: reads[x] = L[E[x]]; reads[k] = -1      # so that the callers are looked at again
        return L[0]
    solve(reads, sreads, 'reads')
    for x, r in TOPS.items(): lr[('main', x)] = {'F': IDX[('F', '0')], 'I': g(2), '': 0}[r]
    for k in ind: lr[k] = lr.get(k, 0) | g(2)                                             # the runtime reads v0 of callbacks
    work = set(F); n = 0; lind = g(2)
    while work:
        nxt = set()
        for k in work:
            n += 1; B = F[k][0]; L2 = live2(k, back_(k)); L = [x[0] for x in L2]; new = L2[0][1] | reads[k]; grown = False
            for x in eof.get(k, ()):
                if L2[E[x]][1] & ~reads[x]: reads[x] |= L2[E[x]][1]; grown = True
            if new != reads[k]:
                reads[k] = new; grown = True
                if k in ind and (i := fold['reads']([reads['IND'], new]) | reads['IND']) != reads['IND']: reads['IND'] = i; nxt |= set(icallers)
            if grown: nxt |= callers[k]                                     # reads and "needed afterwards" depend on each other: both only grow
            for u, kl, sx, su, e, ko in B:
                if not e or e[0] not in ('call', 'tail'): continue
                o = (back_(k) if e[0] == 'tail' else orall(L[s] for s in su)) & ALL & ~SREG; t = top(e[1])
                if t == 'IND':
                    o &= INDL
                    if o & ~lind:
                        lind |= o
                        for x in ind: lr[x] |= o; nxt.add(x)
                elif t != 'UNK' and o & ~lr[t]: lr[t] |= o; nxt.add(t)
                elif t == 'UNK' and o & ~lind:
                    lind |= o
                    for x in ind: lr[x] |= o; nxt.add(x)
        work = nxt
    print('live at return', n, 'steps')
    sxin = {k: A32 if k in ind or k in eof else GALL for k in F}; sxret = {k: GALL for k in F}; sxret['UNK'] = GALL; sxret['IND'] = GALL
    work = set(F); n = 0
    while work:
        nxt = set(); ic = False
        for k in work:
            n += 1; B = F[k][0]; inn = [GALL] * len(B); inn[0] = sxin[k]; seen = set(); q = [0] + [E[x] for x in eof.get(k, ())]
            for x in q[1:]: inn[x] = A32
            while q:
                b = q.pop(); seen.add(b); u, kl, sx, su, e, ko = B[b]; o = inn[b] | A32
                if e and e[0] == 'opaque': o &= ~OPW
                elif e and e[0] == 'call': o = (o & ~mayw[top(e[1])]) | (sxret[top(e[1])] & mayw[top(e[1])]); o &= GALL
                else:
                    for s in sx: o = sx_step(o, s)
                o |= A32
                for s in su:
                    x = inn[s] & o
                    if x != inn[s] or s not in seen: inn[s] = x; q.append(s)
            r = GALL
            for b in seen:
                e = B[b][4]
                if not e: continue
                if e[0] == 'ret': r &= inn[b]
                elif e[0] in ('call', 'tail'):
                    t = top(e[1])
                    if t in F and sxin[t] & ~inn[b]: sxin[t] &= inn[b]; nxt.add(t)
                    if e[0] == 'tail': r &= (inn[b] & ~mayw[t]) | (sxret[t] & mayw[t])
            if r != sxret[k]:
                sxret[k] = r; nxt |= callers[k]
                if k in ind and sxret['IND'] & ~r: sxret['IND'] &= r; ic = True
        if ic: nxt |= set(icallers)
        work = nxt
    print('sign extension', n, 'steps')
    # registers that k gives back, but whose place in the context may hold something else afterwards: something it calls takes them as an argument or changes them
    spoil = {k: 0 for k in F}; spoil['UNK'] = 0; spoil['IND'] = 0; ch = True
    while ch:
        ch = False; i = orall(spoil[k] for k in ind)
        if i != spoil['IND']: spoil['IND'] = i; ch = True
        for k in F:
            v = 0
            for b in F[k][0]:
                e = b[4]
                if e and e[0] in ('call', 'tail'): t = top(e[1]); v |= (real(reads[e[1]]) | mayw[t] | spoil[t]) & KEPT
                elif e and e[0] == 'opaque': v |= real(OPR) & KEPT
            v &= F[k][1] | KEPT
            if v != spoil[k]: spoil[k] = v; ch = True
    out = {k: (weak(reads[k]), mayw[k], mustw[k] & ~keepall[k] & ~SREG, back_(k), sxin[k], sxret[k], k in direct, kept[k] & KEPT, k not in back, not stop[k], spoil[k]) for k in F}      # the last but one: no safe point inside
    out['IND'] = (reads['IND'], mayw['IND'], mustw['IND'] & ~SREG, 0, 0, sxret['IND'], False, 0, False, False, spoil['IND']); out['UNK'] = (0, 0, ALL & ~SREG, 0, 0, 0, False, 0, False, False, 0)
    for k in full: out.setdefault(k, (ALL & ~SREG, ALL & ~SREG, 0, ALL & ~SREG, 0, 0, False, 0, False, False, KEPT))             # nothing calls these: gm_lookup must stop there
    for x in E: out[x] = (reads[x], mayw[x[:2]], 0, 0, 0, sxret[x[:2]], False, 0, x[:2] not in back, False, spoil[x[:2]])
    pickle.dump((out, ind, ents, el), open(R + '/build/summary.pickle', 'wb'))
    if os.environ.get('DEBUG'): pickle.dump((F, E, lr, reads, mustw, keepall, ind, direct, eof), open(R + '/build/sumdebug.pickle', 'wb'))
    sh = lambda m: ' '.join(''.join(r) for r in sorted(unmask(m)) if r[0] not in 'VA') + (' + vector' if m >> 96 & ((1 << 132) - 1) else '')
    print('read by indirect calls:', sh(real(reads['IND']))); print('needed after indirect calls:', sh(lind))
    odd = {}; keep = dict(reads)                                          # functions that themselves read registers a compiler would not
    for x in reads: reads[x] = 0
    for k in F:
        for r in unmask(live(k, 0)[0] & ALL & ~(OPR | g(18, 19, 20, 21, 22, 23) | mask(('H', str(i)) for i in range(16, 32)) | mask(('F', str(i)) for i in range(20, 32)))): odd.setdefault(r[0] if r[0] in 'VAH' else ''.join(r), set()).add(k)
    for r, ks in sorted(odd.items(), key=lambda x: -len(x[1])): print('  odd', r, len(ks), sum(k in ind for k in ks), [f'{m}:{a:x}' for m, a in sorted(ks, key=lambda k: (k not in ind, len(F[k][0])))[:12]])
    c = {}
    for k in F: c[bin(lr[k] & GALL).count('1')] = c.get(bin(lr[k] & GALL).count('1'), 0) + 1
    print('integer registers needed after return: functions', sorted(c.items()))
if __name__ == '__main__': main()
