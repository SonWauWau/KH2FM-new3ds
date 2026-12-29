"""Rewrites PS2Recomp's C++ (generated/*/NAME_0xADDR.cpp) into lean C++ that uses gate2/lean_rt.h.
Kept exactly: results in registers and memory, and the program counter wherever the runtime reads it (return, safe point, call, system
call, exception). Dropped: program counter per instruction, delay slot flags (only used for error reports and exceptions).
The text names registers through macros: read G(4), full write WG(4). lean_rt.h maps them to the context (GM_LOCALS=0) or to local
variables (GM_LOCALS=1); for the latter LD../ST.. load and write back what a data flow pass finds needed around calls and exits.
No assumption about the calling convention is made: every changed register is written back.
usage: lean.py OUT.inc FILE.cpp...      translate(paths) -> text, ranges"""
import re, sys, os

LANE = 'xyzw'
FUNC = re.compile(r'^void (\w+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime ?\*runtime\) \{$', re.M)
SHUF = re.compile(r'_mm_shuffle_ps\(ctx->vu0_vf\[(\d+)\], ctx->vu0_vf\[(\d+)\], _MM_SHUFFLE\((\d),(\d),(\d),(\d)\)\)')
MASK = r'_mm_set_epi32\((-1|0), (-1|0), (-1|0), (-1|0)\)'

def V(n, l): return ('0.0f' if l < 3 else '1.0f') if int(n) == 0 else f'V({n},{l})'
def vec(e):
    """four lane expressions of a vector operand, or None"""
    e = e.strip()
    m = re.fullmatch(r'ctx->vu0_vf\[(\d+)\]', e)
    if m: return [V(m[1], l) for l in range(4)]
    if e == 'ctx->vu0_acc': return [f'A({l})' for l in range(4)]
    if e == '_mm_set1_ps(ctx->vu0_q)': return ['Q'] * 4
    m = SHUF.fullmatch(e)
    if m and m[1] == m[2]: return [V(m[1], int(m[k])) for k in (6, 5, 4, 3)]
    if m: return [V(m[1], int(m[6])), V(m[1], int(m[5])), V(m[2], int(m[4])), V(m[2], int(m[3]))]
def dest(e, l):
    if e == 'ctx->vu0_acc': return f'WA({l})'
    n = re.fullmatch(r'ctx->vu0_vf\[(\d+)\]', e)[1]
    return f'WV({n},{l})' if n != '0' else None
def lanes(m, k): return [l for l in range(4) if m[k + 3 - l] == '-1']      # _mm_set_epi32(w, z, y, x)

BL = r'(?:_mm_blendv_ps|PS2_VBLEND)'
REG = r'(ctx->vu0_acc|ctx->vu0_vf\[\d+\])'
END = r' (?:__m128i mask = ' + MASK + r'; )?' + REG + ' = ' + BL + r'\(\S+, res, _mm_castsi128_ps\((?:mask|' + MASK + r')\)\); \}'
OPS = {'PS2_VADD': 'ADD', 'PS2_VSUB': 'SUB', 'PS2_VMUL': 'MUL', '_mm_max_ps': 'MAX', '_mm_min_ps': 'MIN'}
P1 = re.compile(r'\{ (?:__m128 fs_yzx = (.+?); __m128 ft_zxy = (.+?); )?__m128 res = (\w+)\((.+?)\);' + END)
P2 = re.compile(r'\{ (?:__m128 fs_yzx = (.+?); __m128 ft_zxy = (.+?); )?__m128 mul_res = PS2_VMUL\((.+?)\); __m128 res = (PS2_VADD|PS2_VSUB)\(ctx->vu0_acc, mul_res\);' + END)
P3 = re.compile(r'\{ __m128i mask = ' + MASK + r'; (ctx->vu0_vf\[\d+\]) = _mm_blendv_ps\(\S+, (ctx->vu0_vf\[\d+\]), _mm_castsi128_ps\(mask\)\); \}')
P4 = re.compile(r'\{ __m128 res = (_mm_shuffle_ps\(.+?\)\));' + END)
ITOF = re.compile(r'\{ __m128i src = _mm_castps_si128\((ctx->vu0_vf\[\d+\])\); __m128 res = _mm_cvtepi32_ps\(src\); res = _mm_mul_ps\(res, _mm_set1_ps\((\S+?)\)\);' + END)
FTOI = re.compile(r'\{ __m128 src = (ctx->vu0_vf\[\d+\]); src = _mm_mul_ps\(src, _mm_set1_ps\((\S+?)\)\); __m128i res_i = _mm_cvttps_epi32\(src\); __m128 res = _mm_castsi128_ps\(res_i\);' + END)

def endmask(m, k):                                                        # groups k..k+3 mask, k+4 dest, k+5..k+8 inline mask
    return lanes(m, k) if m[k] is not None else lanes(m, k + 5), m[k + 4]
def two(s):
    d = 0
    for i, c in enumerate(s):
        d += (c == '(') - (c == ')')
        if c == ',' and d == 0: return s[:i], s[i+1:]
def put(ls, d, ex):
    ws = [(dest(d, l), l) for l in ls]
    return ' '.join(f'{w} = r_.{LANE[l]};' for w, l in ws if w) if ex is None else ex
def vop(op, a, b, ls, d, acc=None):
    if len(ls) >= 3:
        f = lambda v: ', '.join(v[l] if l in ls else '0.0f' for l in range(4))
        return '{ const V4 r_ = GM_V' + op + '(' + (f(acc) + ', ' if acc else '') + f(a) + ', ' + f(b) + '); ' + put(ls, d, None) + ' }'
    t = ' '.join(f'const float {LANE[l]}_ = GM_S{op}({(acc[l] + ", ") if acc else ""}{a[l]}, {b[l]});' for l in ls)
    return '{ ' + t + ' ' + ' '.join(f'{dest(d, l)} = {LANE[l]}_;' for l in ls if dest(d, l)) + ' }'

def vector(s):
    """vector instruction as lane code, or None"""
    m = P2.fullmatch(s)
    if m:
        a, b = (m[1], m[2]) if m[1] else two(m[3]); a, b = vec(a), vec(b); ls, d = endmask(m, 5)
        if a and b: return vop({'PS2_VADD': 'MADD', 'PS2_VSUB': 'MSUB'}[m[4]], a, b, ls, d, [f'A({l})' for l in range(4)])
    m = P1.fullmatch(s)
    if m and m[3] in OPS:
        a, b = (m[1], m[2]) if m[1] else two(m[4]); a, b = vec(a), vec(b); ls, d = endmask(m, 5)
        if a and b: return vop(OPS[m[3]], a, b, ls, d)
    m = P4.fullmatch(s) or P3.fullmatch(s)
    if m:
        if m.re is P4: a = vec(m[1]); ls, d = endmask(m, 2)
        else: a = vec(m[6]); ls, d = lanes(m, 1), m[5]
        if a: return '{ ' + ' '.join(f'const float {LANE[l]}_ = {a[l]};' for l in ls) + ' ' + ' '.join(f'{dest(d, l)} = {LANE[l]}_;' for l in ls if dest(d, l)) + ' }'
    m = ITOF.fullmatch(s) or FTOI.fullmatch(s)
    if m:
        a = vec(m[1]); ls, d = endmask(m, 3); f = 'GM_ITOF' if m.re is ITOF else 'GM_FTOI'
        return '{ ' + ' '.join(f'const float {LANE[l]}_ = {f}({a[l]}, {m[2]});' for l in ls) + ' ' + ' '.join(f'{dest(d, l)} = {LANE[l]}_;' for l in ls if dest(d, l)) + ' }'
    m = re.fullmatch(r'ctx->vu0_vf\[([1-9]\d*)\] = _mm_castsi128_ps\((?:READ128|FAST_READ128)\((.+)\)\);', s)
    if m: return 'GM_LQV(' + ', '.join(f'WV({m[1]},{l})' for l in range(4)) + f', {m[2]});'
    m = re.fullmatch(r'WRITE128\((.+), _mm_castps_si128\(ctx->vu0_vf\[(\d+)\]\)\);', s)
    if m: return f'GM_SQV({m[1]}, ' + ', '.join(V(m[2], l) for l in range(4)) + ');'
    m = re.fullmatch(r'SET_GPR_VEC\(ctx, ([1-9]\d*), _mm_castps_si128\(ctx->vu0_vf\[(\d+)\]\)\);', s)
    if m: return f'GM_QMF(WG({m[1]}), WH({m[1]}), ' + ', '.join(V(m[2], l) for l in range(4)) + ');'
    m = re.fullmatch(r'ctx->vu0_vf\[([1-9]\d*)\] = _mm_castsi128_ps\(GPR_VEC\(ctx, ([1-9]\d*)\)\);', s)
    if m: return 'GM_QMT(' + ', '.join(f'WV({m[1]},{l})' for l in range(4)) + f', G({m[2]}), H({m[2]}));'

def scalar(s):
    s = re.sub(r'\(ctx,(?=\d)', '(ctx, ', s)
    s = re.sub(r'_mm_cvtss_f32\(_mm_shuffle_ps\(ctx->vu0_acc, ctx->vu0_acc, _MM_SHUFFLE\(0,0,0,(\d)\)\)\)', r'A(\1)', s)      # tools/fix_ops.py
    s = re.sub(r'_mm_cvtss_f32\(' + SHUF.pattern + r'\)', lambda m: V(m[1], int(m[6])), s)
    s = re.sub(r'\{ uint32_t bits = (READ32|FAST_READ32)\((.+)\); float f; std::memcpy\(&f, &bits, sizeof\(f\)\); ctx->f\[(\d+)\] = f; \}', r'WF(\3) = GM_LF(\2);', s)
    s = re.sub(r'\{ float f = ctx->f\[(\d+)\]; uint32_t bits; std::memcpy\(&bits, &f, sizeof\(bits\)\); WRITE32\((.+), bits\); \}', r'GM_SF(\2, F(\1));', s)
    s = re.sub(r'std::memcpy\(&ctx->(f\[\d+\]|vu0_q), &(\w+), sizeof\(\w+\)\);', r'ctx->\1 = gm_b2f(\2);', s)
    s = re.sub(r'std::memcpy\(&(\w+), &ctx->(f\[\d+\]|vu0_q), sizeof\(\w+\)\);', r'\1 = gm_f2b(ctx->\2);', s)
    s = re.sub(r'SET_GPR_VEC\(ctx, ([1-9]\d*), READ128\((.+)\)\);', r'GM_LQ(WG(\1), WH(\1), \2);', s)
    s = re.sub(r'WRITE128\((.+), GPR_VEC\(ctx, ([1-9]\d*)\)\);', r'GM_SQ(\1, G(\2), H(\2));', s)
    s = re.sub(r'SET_GPR_\w+\(ctx, 0, ', 'GM_NONE(', s)
    s = re.sub(r'SET_GPR_VEC\(ctx, (\d+), ', r'GM_SETVEC(WG(\1), WH(\1), ', s)
    for a, b in (('S32', 'S32'), ('U32', 'S32'), ('ZE32', 'Z32'), ('U64', 'U64'), ('S64', 'U64')): s = re.sub(rf'SET_GPR_{a}\(ctx, (\d+), ', rf'GM_SET{b}(WG(\1), ', s)
    s = s.replace('GPR_U32(ctx, 0)', '0u').replace('GPR_S32(ctx, 0)', '0').replace('GPR_U64(ctx, 0)', '0ull').replace('GPR_S64(ctx, 0)', '0ll').replace('GPR_VEC(ctx, 0)', '_mm_setzero_si128()')
    s = re.sub(r'\bGPR_VEC\(ctx, (\d+)\)', r'GM_VEC(G(\1), H(\1))', s)
    s = re.sub(r'\bGPR_(U32|S32|U64|S64)\(ctx, (\d+)\)', r'GM_\1(G(\2))', s)
    s = re.sub(r'FPU_SET_ACC\(ctx, ', 'WFA = (', s)
    s = re.sub(r'(ps2_f\w+_flags\()ctx->fcr31', r'\1WFC /*FC*/', s)
    s = re.sub(r'ctx->vu0_vf\[([1-9]\d*)\] = (.+?);', lambda m: 'GM_PUTV(' + ', '.join(f'WV({m[1]},{l})' for l in range(4)) + ', ' + m[2] + ');', s)
    s = re.sub(r'ctx->vu0_acc = (.+?);', lambda m: 'GM_PUTV(' + ', '.join(f'WA({l})' for l in range(4)) + ', ' + m[1] + ');', s)
    s = re.sub(r'ctx->vu0_vf\[(\d+)\]', lambda m: 'GM_GETV(' + ', '.join(V(m[1], l) for l in range(4)) + ')', s)
    s = s.replace('ctx->vu0_acc', 'GM_GETV(A(0), A(1), A(2), A(3))')
    s = re.sub(r'ctx->fcr31 = \((FPU_C_\w+\(.+?\))\) \? \(ctx->fcr31 \| 0x800000\) : \(ctx->fcr31 & ~0x800000\);', r'WCC = (\1) ? 1 : 0;', s)
    s = s.replace('(!(ctx->fcr31 & 0x800000))', '(!CC)').replace('((ctx->fcr31 & 0x800000))', '(CC)')
    s = re.sub(r'ctx->fcr31 = (.+?);', r'{ const uint32_t t_ = \1; WFC = t_ & ~0x800000u; WCC = t_ >> 23 & 1; }', s)
    s = re.sub(r'(?<!WFC /\*FC\*/)ctx->fcr31\b', '(FC | CC << 23)', s)
    for a, b in (('f_acc', 'FA'), ('vu0_q', 'Q'), ('lo1', 'LO1'), ('hi1', 'HI1'), ('lo', 'LO'), ('hi', 'HI'), ('sa', 'SA')):
        s = re.sub(rf'ctx->{a}\b(?= = )', 'W' + b, s); s = re.sub(rf'ctx->{a}\b', b, s)
    s = re.sub(r'ctx->f\[(\d+)\](?= = )', r'WF(\1)', s); s = re.sub(r'ctx->f\[(\d+)\]', r'F(\1)', s)
    s = re.sub(r'GM_SETVEC\(WG\((\d+)\), WH\((\d+)\), PS2_PCPYLD\(GM_VEC\(G\((\d+)\), H\(\d+\)\), GM_VEC\(G\((\d+)\), H\(\d+\)\)\)\);', r'{ const uint64_t t_ = G(\3); WG(\1) = G(\4); WH(\1) = t_; }', s)
    s = re.sub(r'PS2_PMFHL_(\w+)\(ctx\)', r'GM_PMFHL(LO, HI, LO1, HI1, \1)', s)
    if 'PS2_PEXTL' in s or 'PS2_PCPYLD' in s: s = re.sub(r'GM_VEC\((G\(\d+\)), H\(\d+\)\)', r'GM_VEC(\1, 0ull)', s)      # these only read the low halves
    return re.sub(r'runtime->(Load|Store)(\d+)\(rdram, ctx, ', r'gm_slow_\1\2(rdram, ctx, ', s)

RREG = re.compile(r'(?<!\w)(W?)(?:(S?[GHF])\((\d+)\)|(V)\((\d+),(\d)\)|(A)\((\d)\)|(FC|CC|FA|Q|LO1|HI1|LO|HI|SA)(?!\w))')
def regs(s):
    use, df = set(), set()
    for m in RREG.finditer(s):
        r = (m[2], m[3]) if m[2] else ('V', m[5], m[6]) if m[4] else ('A', m[8]) if m[7] else (m[9],)
        (df if m[1] else use).add(r)
    return use, df
def rtext(p, r): return f'{p}{r[0]}' + (f'({",".join(r[1:])})' if len(r) > 1 else ';')
def rlist(p, rs): return ' '.join(rtext(p, r) for r in sorted(rs, key=lambda r: (r[0], [int(x) for x in r[1:]])))

class Node:
    __slots__ = 'kind text use df may succ args nu'.split()
    def __init__(n, kind, text='', args=None): n.kind, n.text, n.args, n.use, n.df, n.may, n.succ = kind, text, args, set(), set(), False, []; n.nu = set()

# With abi=True a return writes back only what the PS2 calling convention keeps: v0, v1, s0-s7, gp, sp, fp, ra, f0, f20-f31, and all vector
# registers. NOT proven for the whole game (hand-written routines may pass values in other registers); only to measure what it is worth.
KEEP = {('G', str(i)) for i in (2, 3, *range(16, 24), 28, 29, 30, 31)} | {('F', str(i)) for i in (0, *range(20, 32))}
VR = re.compile(r'// 0x\w+: 0x\w+ +(vrnext|vrget|vrinit|vrxor)(?:\.(\w+))? +(.*)\n(?: *ctx->pc = \w+;\n)?( *\{\n)')
def randoms(body):
    """VU0's random numbers. PS2Recomp's vrnext never hands over its number, and its generator is not the PS2's: written new, as the hardware does it"""
    while m := VR.search(body):
        e = m.end(); d = 1
        while d: d += (body[e] == '{') - (body[e] == '}'); e += 1
        v = re.search(r'\$vf(\d+)([xyzw]?)', m[3]); k = m[1]; assert ('ctx->vu0_r' in body[m.start():e]) and v, body[m.start():e]
        if k in ('vrnext', 'vrget'): t = ('ctx->vu0_rr = gm_rnext(ctx->vu0_rr);\n' if k == 'vrnext' else '') + ''.join(f'WV({v[1]},{"xyzw".index(l)}) = gm_b2f(ctx->vu0_rr);\n' for l in m[2] or 'xyzw')
        else: t = f'ctx->vu0_rr = 0x3F800000u | (({"ctx->vu0_rr ^ " if k == "vrxor" else ""}gm_f2b(V({v[1]},{"xyzw".index(v[2])}))) & 0x7FFFFFu);\n'
        body = body[:m.start()] + t + body[e:]
    return body
def parse(body, names, entries=()):
    """the function as a list of Nodes, and its resume points. entries: other addresses inside it that some code calls or jumps to"""
    ent = []
    for a in entries:
        body, k = re.subn(rf'^ *// {a:#x}: (?!.*\(Delay Slot\)).*$', f'label_ent_{a:x}:', body, count=1, flags=re.M)
        if k: ent.append((f'{a:x}', f'label_ent_{a:x}'))
    body = re.sub(r'#ifdef PS2_FUNCTION_LOG_TRACKER.*?#endif\n', '', body, flags=re.S)
    body = re.sub(r' *#if defined\(PS2X_STRICT.*?#else\n(.*?) *#endif\n', r'\1', body, flags=re.S)
    body = randoms(body)
    L = [l.strip() for l in body.split('\n')]
    L = [l for l in L if l and not l.startswith('//') and not re.match(r'ctx->(in_delay_slot|branch_pc) = ', l)]
    resume = []
    if L and L[0] == 'switch (ctx->pc) {':
        e = L.index('}'); resume = re.findall(r'case 0x(\w+)u: goto (\w+);', '\n'.join(L[:e])); L = L[e+1:]
    N = []; i = 0; pc = None                                              # pc: the pending store, written only where something reads it
    while i < len(L):
        s = L[i]; i += 1
        m = re.fullmatch(r'ctx->pc = (.+?);', s)
        if m: pc = m[1]; continue
        if s.startswith('if (runtime->eeCheckpointDue()'):
            assert L[i:i+2] == ['return;', '}'] and pc, s
            N.append(Node('due', args=pc)); i += 2; continue
        m = re.match(r'(?:if \(!|\(void\))runtime->dispatchGuestBranch\(rdram, ctx, (\w+), \w+, (\w+), PS2Runtime::GuestBranchKind::(\w+),', s)
        if m:
            assert L[i:i+2] == ['return;', '}'], s
            i += 2; t = m[1]; k = names.get(int(t[:-1], 16)) if t.startswith('0x') else None
            N.append(Node('call' if 'Call' in m[3] else 'tail', args=(k, t, m[2]))); pc = None; continue
        m = re.fullmatch(r'(\w+)\(rdram, ctx, runtime\); return;', s)
        if m: N.append(Node('tail', args=(m[1], None, None))); pc = None; continue
        if s == 'return;': N.append(Node('ret', args=pc and pc.replace('getRegU32(ctx, 31)', 'GM_U32(G(31))'))); pc = None; continue
        s = s.replace('runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW)', f'gm_overflow(ctx, {pc})')      # stops the program
        if re.search(r'runtime->(?!Load|Store)|ps2_(stubs|syscalls)::', s):
            assert 'getRegU32(ctx' not in s, s
            N.append(Node('opaque', s, pc)); continue
        if s.endswith(':') and re.fullmatch(r'label_\w+:', s): N.append(Node('label', s)); pc = pc if N[-2:-1] else None; continue
        m = re.fullmatch(r'if \(ctx->pc == 0x(\w+)u\) \{', s)
        if m:                                                             # a delay slot that is also jumped to: whoever comes from above passes it by
            l = f'label_{m[1].lower()}:'; assert N[-1].kind == 'label' and N[-1].text == l, s
            sk = f'label_pass_{m[1].lower()}'; N.insert(-1, Node('goto', f'goto {sk};', sk)); depth = 1; q = i
            while depth: depth += L[q].count('{') - L[q].count('}'); q += 1
            L.insert(q, sk + ':'); N.append(Node('brace', '{')); pc = None; continue
        m = re.fullmatch(r'(?:case (\S+): )?goto (\w+);', s)
        if m and not m[1] and i < len(L) and (q := re.fullmatch(r'ctx->pc = (0x\w+u);', L[i])) and any(x.kind == 'op' and x.text == f'GM_SETS32(WG(31), {q[1]});' for x in N[-40:]):      # jal to an address inside this function (it calls itself): PS2Recomp jumps there. A real call here
            assert pc and pc.lower() == f'0x{m[2][6:]}u', (s, pc, q[1])
            N.append(Node('call', args=(names.get(int(pc[:-1], 16)), pc, q[1]))); pc = None; continue
        if m: N.append(Node('case' if m[1] else 'goto', s, m[2])); continue
        if s in '{}' or s.startswith(('switch (', 'default:')) or re.fullmatch(r'if \(.*\) \{', s): N.append(Node('brace', scalar(s))); continue
        if s.startswith('} else {'): N.append(Node('brace', scalar(s))); continue
        if s.startswith('#'): continue
        assert not s.startswith('}'), s
        N.append(Node('op', scalar(vector(s) or s)))
    if pc and (not N or N[-1].kind not in ('ret', 'tail')): N.append(Node('ret', args=pc.replace('getRegU32(ctx, 31)', 'GM_U32(G(31))')))
    al = {m[1] for n in N if n.kind == 'op' and (m := re.fullmatch(r'const bool (\w+) = \(0ull == 0ull\);', n.text))}
    for n in N:
        if n.kind == 'brace' and (m := re.fullmatch(r'if \((\w+)\) \{', n.text)) and m[1] in al: n.text = 'if (1) {'
    N = fuse(N)
    return N, [r for r in resume if int(r[0], 16) not in entries] + ent

def flow(N):
    """successors, registers used and set"""
    lab = {n.text[:-1]: k for k, n in enumerate(N) if n.kind == 'label'}; stack = []; close = {}
    for k, n in enumerate(N):
        if n.kind == 'brace':
            if n.text.startswith('} else {'): close[stack.pop()] = k         # both ways out of the if lead here, and from here into or past the else: wider than the truth, so safe
            if n.text.endswith('{'): stack.append(k)
            elif n.text == '}': close[stack.pop()] = k
    for k, n in enumerate(N):
        nx = [k + 1] if k + 1 < len(N) else []
        n.succ = [] if n.kind in ('ret', 'tail') or n.text.startswith('gm_break(') else [lab[n.args]] if n.kind == 'goto' else nx + [lab[n.args]] if n.kind == 'case' else nx + ([close[k]] if k in close and n.text.startswith(('if ', '} else')) and n.text != 'if (1) {' else [])
        if n.kind in ('op', 'brace', 'opaque'):
            n.use, n.df = regs(n.text); n.may = bool(re.search(r'\bif \(|\belse\b|WFC /\*', n.text)) and not re.match(r'\{ *u?int32_t divisor = ', n.text)
            if n.may: n.use |= n.df
            if n.kind == 'op': n.use = n.use - n.nu
        assert n.kind not in ('op', 'brace') or not re.search(r'\bctx\b(?!->(vu0_r|vu0_i|vi|vu0_\w+|cop0_\w+|llbit|lladdr)\b)', re.sub(r'rdram, ctx, |gm_overflow\(ctx, |ps2TraceGuestWrite\(.*?\);', '', n.text)), n.text
    for n in N:
        if n.kind == 'ret' and n.args: n.use = regs(n.args)[0]
    return lab

def function(name, body, names, abi=False):
    N, resume = parse(body, names); lab = flow(N)
    at = lambda k: {r for r in dirty[k] if r in KEEP or r[0] in 'VA'} if abi and N[k].kind == 'ret' else dirty[k]
    dirty = [set() for _ in N]; work = list(range(len(N)))
    while work:
        k = work.pop(0); n = N[k]; o = set() if n.kind in ('call', 'opaque') else dirty[k] | n.df
        for x in n.succ:
            if not o <= dirty[x]: dirty[x] |= o; work.append(x)
    live = [set() for _ in N]; out = [set() for _ in N]; ch = True
    while ch:
        ch = False
        for k in range(len(N) - 1, -1, -1):
            n = N[k]; o = set().union(*(live[x] for x in n.succ)) if n.succ else set(); out[k] = o
            v = at(k) | n.use if n.kind in ('call', 'opaque', 'ret', 'tail') else (o | dirty[k] if n.kind == 'due' else n.use | (o - (n.df if not n.may else set())))
            if v != live[k]: live[k] = v; ch = True
    T = []; R = set()
    for k, n in enumerate(N): R |= live[k] | n.df | n.use
    T.append(f'uint32_t {name}(uint8_t* rdram, LCtx* ctx, uint32_t resume)\n{{')
    if R: T.append(rlist('D', R))
    if resume:
        T.append('if (__builtin_expect(resume, 0)) switch (resume) {')
        T += [f'case 0x{a}u: {rlist("LD", live[lab[l]])} goto {l};' for a, l in resume if l in lab]; T.append('default: break; }')
    if N: T.append(rlist('LD', live[0]))
    for k, n in enumerate(N):
        st = rlist('ST', at(k))
        if n.kind == 'due': T.append(f'if (GM_DUE(32)) {{ {st} return {n.args}; }}')
        elif n.kind == 'ret': T.append(f'{{ {st} ' + f'return {n.args}; }}')
        elif n.kind == 'call':
            f, t, r = n.args; T.append(f'{{ {st} ' + (f'GM_CALL({f}, {r});' if f else f'GM_ICALL({t}, {r});') + f' }} {rlist("LD", out[k])}')
        elif n.kind == 'tail':
            f, t, r = n.args; T.append(f'{{ {st} ' + (f'return {f}(rdram, ctx, 0);' if f else f'GM_TAIL({t});') + ' }')
        elif n.kind == 'opaque': T.append(f'{{ {st} ' + (f'PC = {n.args}; ' if n.args else '') + f'GM_OPAQUE({n.text}) {rlist("ST", n.df)} }} {rlist("LD", out[k])}')
        else: T.append(n.text + (';' if n.kind == 'label' else ''))
    T.append('}'); return '\n'.join(t for t in T if t)

MUL = re.compile(r'\{ const V4 r_ = GM_V(MUL|MADD)\((.+)\); (.+) \}')
def fuse(N):
    """MULAx MADDAy MADDAz MADDw over four lanes: matrix times vector in one step (GM_MAT4)"""
    o = []; k = 0
    while k < len(N):
        q = N[k:k+4]; h = [MUL.fullmatch(n.text) if n.kind == 'op' else None for n in q]
        if len(q) == 4 and all(h) and [x[1] for x in h] == ['MUL', 'MADD', 'MADD', 'MADD'] and all(x[3].startswith('WA(0) = r_.x; WA(1) = r_.y; WA(2) = r_.z; WA(3)') for x in h[:3]) and 'WV' in h[3][3] and h[3][3].count('=') == 4:
            a = [x[2].split(', ') for x in h]; a = [x[-8:] for x in a]
            if all(len(set(x[4:])) == 1 for x in a):
                o.append(Node('op', f'GM_MAT4({", ".join(re.findall(r"WV.[0-9,]*.", h[3][3]))}, ' + ', '.join(', '.join(x[:4]) for x in a) + ', ' + ', '.join(x[4] for x in a) + ');'
                              + ' /*' + ' '.join(f'WA({l})' for l in range(4)) + '*/')); k += 4; continue
        o.append(N[k]); k += 1
    return o

# unaligned pairs
AD = r'ADD32\(GM_U32\(G\((\d+)\)\), (\d+)\)'; _a = r'\{ uint32_t addr = ' + AD + r'; uint32_t aligned_addr = addr & ~(7|3)u; '
U = {
 'l': re.compile(_a + r'.*? mem = .*? shift = \(\3u - offset\) << 3; uint(?:64|32)_t keepMask = .*?GM_SET(?:U64|S32)\(WG\((\d+)\), (?:\(GM_U64\(G\(\4\)\) & keepMask\) \| \(mem << shift\)|\(int32_t\)merged)\); \}'),
 'r': re.compile(_a + r'.*? mem = .*? shift = offset << 3; uint(?:64|32)_t keepMask = .*?GM_SETU64\(WG\((\d+)\), (?:\(GM_U64\(G\(\4\)\) & keepMask\) \| \(mem >> shift\)|merged64)\); \}'),
 'sl': re.compile(_a + r'.*? shift = \(\3u - offset\) << 3; uint(?:64|32)_t mask = .*? val = GM_U(?:64|32)\(G\((\d+)\)\); .*?WRITE(?:64|32)\(aligned_addr, new_data\); \}'),
 'sr': re.compile(_a + r'.*? shift = offset << 3; uint(?:64|32)_t mask = .*? val = GM_U(?:64|32)\(G\((\d+)\)\); .*?WRITE(?:64|32)\(aligned_addr, new_data\); \}'),
}
FDIV = re.compile(r'\{ (ps2_f\w+_flags\(WFC /\*FC\*/, .*?\);) (WF\(\d+\) = \(?FPU_\w+\(.*\)?;) \}')
VZERO = re.compile(r'\{ const V4 r_ = GM_VSUB\((V\(\d+,0\), V\(\d+,1\), V\(\d+,2\), V\(\d+,3\)), (V\(\d+,0\), V\(\d+,1\), V\(\d+,2\), V\(\d+,3\))\); ([^}]*)\}')
QF = re.compile(r'GM_QMF\(WG\((\d+)\), WH\(\1\), (.*)\);'); QT = re.compile(r'GM_QMT\((.*), G\((\d+)\), H\(\2\)\);')
FB = re.compile(r'\{ uint32_t bits; bits = gm_f2b\(([FVA]\([\d,]+\)|Q)\); GM_SETS32\(WG\((\d+)\), bits\); \}'); BF = re.compile(r'\{ uint32_t bits = GM_U32\(G\((\d+)\)\); (WF\(\d+\)) = gm_b2f\(bits\); \}')
W32 = re.compile(r'WRITE32\((ADD32\(GM_U32\(G\(\d+\)\), \d+\)), GM_U32\(G\((\d+)\)\)\);'); SQ = re.compile(r'GM_SQ\((ADD32\(GM_U32\(G\(\d+\)\), \d+\)), G\((\d+)\), H\(\2\)\);')
SQRT = re.compile(r'\{ float ft = [VF]\([\d,]+\); WQ = sqrtf\(fabsf\(ft\)\); \}'); ADDQ = re.compile(r'\{ const float x_ = GM_SADD\(0\.0f, Q\); (WV\([\d,]+\)) = x_; \}')
def moves(N):
    """floats that only pass through an integer register go straight; 128 bit moves in four (two) parts, so that a part nobody needs is seen"""
    o = []; src = {}; root = False
    for n in N:
        if n.kind != 'op': 
            if n.kind != 'brace' or n.text == '}' or n.text.startswith('}'): src = {}; root = False
            o.append(n); continue
        t = n.text; new = None; put = None
        if m := QF.fullmatch(t):
            a = m[2].split(', '); assert len(a) == 4; new = [f'GM_QML(WG({m[1]}), {a[0]}, {a[1]});', f'GM_QML(WH({m[1]}), {a[2]}, {a[3]});']; put = (m[1], a)
        elif m := QT.fullmatch(t):
            d = m[1].split(', '); r = m[2]; s = src.get(r, [None] * 4); own = {x[1:] for x in d}; assert len(d) == 4
            raw = [f'GM_U32(G({r}))', f'(uint32_t)(GM_U64(G({r})) >> 32)', f'(uint32_t)H({r})', f'(uint32_t)(H({r}) >> 32)']
            new = [f'{{ const float x_ = {s[i]}; {d[i]} = x_; }}' if s[i] and (s[i] not in own or s[i] == d[i][1:]) else f'{{ uint32_t bits = {raw[i]}; {d[i]} = gm_b2f(bits); }}' for i in range(4)]
        elif m := FB.fullmatch(t): put = (m[2], [m[1], None] + src.get(m[2], [None] * 4)[2:])
        elif (m := BF.fullmatch(t)) and (e := src.get(m[1], [None])[0]): new = [f'{m[2]} = FPU_MOV_S({e});']
        elif (m := W32.fullmatch(t)) and (e := src.get(m[2], [None])[0]): new = [f'GM_SF({m[1]}, {e});']
        elif (m := SQ.fullmatch(t)) and all(e := src.get(m[2], [None])): new = [f'GM_SQV({m[1]}, {", ".join(e)});']
        elif root and (m := ADDQ.fullmatch(t)): new = [f'{{ const float x_ = Q; {m[1]} = x_; }}']      # 0 + a square root: the root is never -0
        df = regs(t)[1]
        if ('Q',) in df: root = bool(SQRT.fullmatch(t))
        for r in df:
            if r[0] in 'GH' and r[1:] and r[1] in src: s = src[r[1]]; src[r[1]] = [None, None] + s[2:] if r[0] == 'G' else s[:2] + [None, None]
            elif r[0] not in 'GH': x = rtext('', r).rstrip(';'); src = {k: [None if e == x else e for e in s] for k, s in src.items()}
        if put: src[put[0]] = put[1]
        if new is None: o.append(n)
        else: o += [Node('op', x) for x in new]
    return o
# add and sub that raise an exception when the result does not fit 32 bits. On the PS2 the game ends there (it has no handler for it), so in a game that works it never happens: an ordinary add
OVF = re.compile(r'\{ uint32_t tmp; bool ov; (ADD|SUB)32_OV\((GM_U32\(G\(\d+\)\)|0u), (?:\(int32_t\)(\d+)|(GM_U32\(G\(\d+\)\))), tmp, ov\); if \(ov\) gm_overflow\(ctx, 0x[0-9A-Fa-f]+u\); else GM_SETS32\(WG\((\d+)\), \(int32_t\)tmp\); \}')
OVR = re.compile(r'\{\s*int32_t rs_val = (?:GM_S32\((G\(\d+\))\)|0);\s*int32_t rt_val = (?:GM_S32\((G\(\d+\))\)|0);\s*int64_t result = \(int64_t\)rs_val \+ \(int64_t\)rt_val;\s*if \(result > INT32_MAX \|\| result < INT32_MIN\) \{\s*gm_overflow\(ctx, 0x[0-9A-Fa-f]+u\);\s*\} else \{\s*GM_SETS32\(WG\((\d+)\), \(int32_t\)result\);\s*\}\s*\}')
def prep(N):
    """for lean_fast and lean_sum: two halves of an unaligned load or store as one access; a division's flags apart from its result"""
    o = []
    for i, n in enumerate(N):
        if n.kind == 'tail' and n.args[1] == 'jumpTarget' and i > 1 and N[i-1].text == '}' and N[i-2].text.startswith('default:'): n = Node('op', 'gm_break(jumpTarget);')      # a switch whose table PS2Recomp has read: no other target is possible, stop loudly
        if n.kind == 'opaque' and n.text.startswith('runtime->handleBreak('): n = Node('op', f'gm_break({n.args or 0});')      # division by 0 and the like: on a PS2 the program ends here
        if n.kind == 'op' and (z := OVF.fullmatch(n.text)): n = Node('op', f'GM_SETS32(WG({z[5]}), (int32_t){z[1]}32({z[2]}, {z[3] or z[4]}));')
        if n.kind == 'op' and (z := OVR.fullmatch(n.text)): x, y = (f'GM_U32({z[i]})' if z[i] else '0u' for i in (1, 2)); n = Node('op', f'GM_SETS32(WG({z[3]}), (int32_t)ADD32({x}, {y}));')
        m = FDIV.fullmatch(n.text) if n.kind == 'op' else None
        if n.kind == 'op' and (z := VZERO.fullmatch(n.text)) and z[1] == z[2]: n = Node('op', ' '.join(f'{x} = 0.0f;' for x in re.findall(r'W[VA]\([\d,]+\)', z[3])))      # x - x: the usual way to get 0
        o += [Node('op', m[1]), Node('op', m[2])] if m else [n]
    N = o; gone = set()
    for i, a in enumerate(N):
        if i in gone or a.kind != 'op' or 'aligned_addr' not in a.text: continue
        x = {k: r.fullmatch(a.text) for k, r in U.items()}; k = next((k for k in x if x[k]), None)
        if not k: continue
        p = k[:-1] + ('r' if k[-1] == 'l' else 'l'); x = x[k]; base, off, w, d = x[1], int(x[2]), int(x[3]), x[4]; clean = True
        if p in ('l', 'r') and d == base: continue
        for j in range(i + 1, min(i + 16, len(N))):
            b = N[j]
            if b.kind != 'op': break
            y = U[p].fullmatch(b.text) if 'aligned_addr' in b.text else None
            if y and (y[1], int(y[3]), y[4]) == (base, w, d) and (int(y[2]) - off - (w if p[-1] == 'l' else -w)) & 0xFFFFFFFF == 0:
                lo = int(x[2] if k[-1] == 'r' else y[2])
                if clean:                                                  # nothing in between touches memory: one access
                    t = f'ADD32(GM_U32(G({base})), {lo})'; z = 8 * (w + 1); s = 'GM_SETU64' if w == 7 else 'GM_SETS32'
                    N[j] = Node('op', f'{s}(WG({d}), {"" if w == 7 else "(int32_t)"}READ{z}U({t}));' if p in ('l', 'r') else f'WRITE{z}U({t}, GM_U{z}(G({d})));'); gone.add(i)
                elif p in ('l', 'r'): a.nu = {('G', d)}                    # what the first half keeps of the old value, the second one replaces
                break
            u, df = regs(b.text)
            if ('G', d) in u | df or ('G', base) in df: break
            if re.search(r'READ|WRITE|GM_[LS][FQ]|Load|Store|if \(|gm_overflow', b.text): clean = False
    return moves([n for i, n in enumerate(N) if i not in gone])
_x = r'(?:\((?:u?int64_t)\))?(?:GM_[USX][^()]*\(G\((\d+)\)\)|0ull|\(?(?:\(u?int(?:16|32|64)_t\))+-?\w+\)?|-?\d+)'
CMP = re.compile(r'\(?' + _x + r' (<|>=|>|<=|!=|==) ' + _x + r'\)?'); BR = re.compile(r'const bool (\w+) = \((.*)\);'); SLT = re.compile(r'GM_SETU64\(WG\((\d+)\), \((.*)\) \? 1 : 0\);')
RD = re.compile(r'(?:READ\d+|GM_LF|gm_slow_Load\d+|GM_LQV?)\([^;]*?(?:G\((\d+)\)|0x)')
INC = re.compile(r'GM_SETS32\(WG\((\d+)\), \(int32_t\)ADD32\(GM_U32\(G\(\1\)\), (\d+)\)\);')
LEVELS = int(os.environ.get('LEVELS', 1))                                   # counted loops inside each other without a safe point
def loops(N, sub):
    """the loops in a set of nodes: sets in which every node can be reached from every other"""
    num = {}; low = {}; on = set(); st = []; out = []; c = 0
    for r in sub:
        if r in num: continue
        w = [(r, iter(N[r].succ))]; num[r] = low[r] = c; c += 1; st.append(r); on.add(r)
        while w:
            v, it = w[-1]
            for x in it:
                if x not in sub: continue
                if x not in num: num[x] = low[x] = c; c += 1; st.append(x); on.add(x); w.append((x, iter(N[x].succ))); break
                if x in on: low[v] = min(low[v], num[x])
            else:
                w.pop()
                if w: low[w[-1][0]] = min(low[w[-1][0]], low[v])
                if low[v] == num[v]:
                    S = set()
                    while True:
                        x = st.pop(); on.discard(x); S.add(x)
                        if x == v: break
                    if len(S) > 1 or v in N[v].succ: out.append(S)
    return out
TURN = {'<': '>', '>': '<', '<=': '>=', '>=': '<=', '!=': '!=', '==': '=='}; NOT = {'<': '>=', '>=': '<', '>': '<=', '<=': '>', '!=': '==', '==': '!='}
def fresh(N, S, pred, f, defs):
    """does the condition at f depend on something that is new every time round (a register the loop counts, or memory at such an address)?"""
    q = re.fullmatch(r'(?:\} else )?if \((\w+)\) \{', N[f].text); w = [(p, r) for p in pred[f] for r in ({('!', q[1])} if q else N[f].use)]; seen = set()
    while w:
        x, r = w.pop()
        if x not in S or (x, r) in seen: continue
        seen.add((x, r)); n = N[x]; hit = r in n.df or r[0] == '!' and n.kind == 'op' and f'const bool {r[1]} = ' in n.text
        if hit:
            m = INC.fullmatch(n.text) if n.kind == 'op' else None
            if m and int(m[2]) and len(defs[m[1]]) == 1: return True
            w += [(p, u) for p in pred[x] for u in n.use]
        if not hit or n.may: w += [(p, r) for p in pred[x]]
    return False
def ends(N, S, pred, depth):
    """does the loop S end by itself? No calls; a register r that only one statement d in S changes, by a constant; a comparison x of r with
    something S does not change, one way of which leaves S. Every way round that misses d or x must be such a loop too: then an endless
    run would pass d and x for ever, and r runs into the limit."""
    if depth == 0 or any(N[x].kind in ('call', 'tail', 'opaque', 'ret') for x in S): return False
    defs = {}
    for x in S:
        for r in N[x].df:
            if r[0] == 'G': defs.setdefault(r[1], []).append(x)
    step = {}
    for r, d in defs.items():
        m = INC.fullmatch(N[d[0]].text) if len(d) == 1 and N[d[0]].kind == 'op' else None
        if m and int(m[2]): step[r] = int(m[2]) - (1 << 32) * (int(m[2]) >> 31)
    if not step: return False
    # a loop that reads the same place again and again and has another way out may be waiting for an interrupt, with a time limit
    if any(N[x].kind in ('op', 'brace') and RD.search(N[x].text) and not all(b in defs for b in RD.findall(N[x].text)) for x in S) and \
        not all(fresh(N, S, pred, x, defs) for x in S if any(y not in S for y in N[x].succ)): return False
    def inner(x): return all(ends(N, T, pred, depth - 1) for T in loops(N, S - {x}))
    for f in S:
        n = N[f]
        if n.kind != 'brace' or len(n.succ) != 2 or (n.succ[0] in S) == (n.succ[1] in S): continue
        q = re.fullmatch(r'if \((\w+)\) \{', n.text)
        if not q: continue
        x = f; c = None; seen = {f}                                         # the comparison: straight above it
        while c is None and len(pred[x]) == 1 and pred[x][0] in S and pred[x][0] not in seen:
            x = pred[x][0]; seen.add(x); b = BR.fullmatch(N[x].text) if N[x].kind == 'op' else None
            if b and b[1] == q[1]: c = b[2]
        if c is None: continue
        neg = False; t = re.fullmatch(r'\(?GM_[USX][^()]*\(G\((\d+)\)\) (!=|==) (?:0ull|0)\)?', c)
        if t and t[1] not in step:
            y = x; hit = None
            while len(pred[y]) == 1 and pred[y][0] in S and pred[y][0] not in seen:
                y = pred[y][0]; seen.add(y)
                if ('G', t[1]) in N[y].df: hit = SLT.fullmatch(N[y].text) if N[y].kind == 'op' and not N[y].may else None; break
            if hit: c = hit[2]; neg = t[2] == '=='; x = y
        m = CMP.fullmatch(c)
        if not m: continue
        l, o, r = m[1], m[2], m[3]
        if (l in step) == (r in step): continue
        if l not in step: l, r = r, l; o = TURN[o]
        if r is not None and r in defs: continue                            # compared with something that changes
        if (n.succ[1] in S) != neg: o = NOT[o]                              # what has to hold to go round again
        if o not in ('!=', '==') and o[0] != ('<' if step[l] > 0 else '>'): continue
        if inner(defs[l][0]) and inner(x): return True
    return False
def unpause(N):
    """takes out the safe points (after flow) that no loop needs, and those of at most two counted loops inside each other (ends). returns how many"""
    due = [k for k, n in enumerate(N) if n.kind == 'due']
    if not due: return 0
    pred = [[] for _ in N]
    for k, n in enumerate(N):
        for x in n.succ: pred[x].append(k)
    stay = set(due); base = set(range(len(N)))
    while True:
        was = len(stay)
        for k in due:
            if k in stay and all(ends(N, S, pred, LEVELS) for S in loops(N, base - (stay - {k})) if k in S): stay.discard(k)
        if len(stay) == was: break
    for k in due:
        if k not in stay: N[k].kind = 'op'; N[k].args = None
    return len(due) - len(stay)
IMPURE = re.compile(r'gm_break|gm_slow_|READ|WRITE|Write|GM_[LS][FQ]|gm_overflow|runtime|ctx->|\bPC\b')
def pure(n): return n.kind == 'op' and bool(n.df) and not IMPURE.search(n.text)      # only sets registers: without a use of them it can go

def jumps(N, names):
    """a return to a fixed address is a jump into another function: as Node 'tail'"""
    for n in N:
        if n.kind == 'ret' and n.args and re.fullmatch(r'0x\w+u', n.args): n.kind = 'tail'; n.args = (names.get(int(n.args[:-1], 16)), n.args, '0x0u')
    return N

def name_of(p):
    b = os.path.basename(p)[:-4]
    return b if len(b) < 80 else FUNC.search(open(p).read())[1]            # PS2Recomp cuts long file names, but not the function's name inside
def names_of(paths): return {int(p.rsplit('_0x', 1)[1][:-4], 16): name_of(p) for p in paths if '_0x' in p}
def translate(paths, names=None, abi=False):
    names = names or names_of(paths); out = []; rng = []
    for p in paths:
        t = open(p).read(); fs = list(FUNC.finditer(t))
        for m in fs:                               # some instructions put a brace in the first column
            e = t.rindex('\n}') if len(fs) == 1 else t.index('\n}', m.end()); out.append(function(m[1], t[m.end():e+1], names, abi))
            r = re.search(r'// Address: (0x\w+) - (0x\w+)\n' + re.escape(m[0]), t)
            rng.append((m[1], r[1] if r else '0x' + p.rsplit('_0x', 1)[1][:-4]))
    decl = '\n'.join(f'uint32_t {n}(uint8_t*, LCtx*, uint32_t);' for n in sorted(set(names.values()) | {r[0] for r in rng}))
    return decl, '\n\n'.join(out), rng
if __name__ == '__main__':
    d, t, r = translate(sys.argv[2:]); open(sys.argv[1], 'w').write(d + '\n\n' + t + '\n'); print(len(r), 'functions')
