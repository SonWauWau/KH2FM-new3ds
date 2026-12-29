"""Corrects the instructions that PS2Recomp writes wrongly, in its C++ (generated/*). Part of tools/regenerate.sh, once per run of PS2Recomp. What is right: gate2/ee_ops.h.
fix_ops.py [folder, default generated]. Stops if a text is not the one it knows."""
import re, glob, os, sys, collections
G = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser('~/kh2-3ds/generated'); C = collections.Counter()
INS = re.compile(r'^\s*// (0x\w+): (0x\w+)  (.*)$')
def lane(n, l): return f'_mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[{n}], ctx->vu0_vf[{n}], _MM_SHUFFLE(0,0,0,{l})))'
def acc(l): return f'_mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_acc, ctx->vu0_acc, _MM_SHUFFLE(0,0,0,{l})))'
def f(w): return w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
def body(L, i):
    """lines of the instruction's own text, without the program counter"""
    j = i + 1; o = []
    while j < len(L) and not re.match(r'\s*// 0x|label_|\s*ctx->in_delay_slot|\s*goto |}$', L[j]):
        if L[j].strip() and not re.match(r'\s*ctx->pc = \w+;$', L[j]): o.append(j)
        j += 1
    return o
def name(w):
    """the instructions to correct, by their bits"""
    op = w >> 26; rs, rt, rd, sa, fn = f(w)
    if op == 28: return {(9, 8): 'pmfhi', (9, 9): 'pmflo', (41, 8): 'pmthi', (41, 9): 'pmtlo', (9, 16): 'pmaddh', (9, 12): 'pmultw', (9, 13): 'pdivw', (9, 2): 'psllvw', (41, 30): 'pexcw', (9, 30): 'pexew', (9, 31): 'prot3w'}.get((fn, sa))
    if op == 18 and rs >= 16 and fn >= 60: return {31: 'vclip', 56: 'vdiv', 57: 'vsqrt', 58: 'vrsqrt'}.get((w >> 4 & 0x7C) | w & 3)
def flagged(w):
    """vector instructions that set the flags"""
    if w >> 26 != 18 or not w >> 25 & 1: return False
    fn = w & 63; k = (w >> 4 & 0x7C) | w & 3
    return fn < 16 or 24 <= fn <= 28 or fn in (30, *range(32, 43), 44, 45, 46) if fn < 60 else k < 16 or 24 <= k <= 28 or k in (30, *range(32, 43), 44, 45, 46)
def sub(L, at, old, new):
    t = '\n'.join(L[j] for j in at); assert t.count(old) == 1, (old, t); t = t.replace(old, new)
    L[at[0]] = t; [L.__setitem__(j, None) for j in at[1:]]
def whole(L, at, new): L[at[0]] = '    ' + new; [L.__setitem__(j, None) for j in at[1:]]
def fix(L, i, w, k):
    rs, rt, rd, sa, fn = f(w); at = body(L, i); t = '\n'.join(L[j] for j in at); S = f'GPR_VEC(ctx, {rs})'; T = f'GPR_VEC(ctx, {rt})'; D = f'SET_GPR_VEC(ctx, {rd}, '
    if not at: raise SystemExit(f'no text: {L[i]}')
    if k == 'vclip': assert 'vu0_clip_flags2' not in t and t.count('ctx->vu0_clip_flags = ') == 1 and f'fs = ctx->vu0_vf[{rd}]' in t and f'ctx->vu0_vf[{rt}], _MM_SHUFFLE(3,3,3,3)' in t, t; whole(L, at, f'ctx->vu0_clip_flags = vu_clip(ctx->vu0_clip_flags, {lane(rd, 0)}, {lane(rd, 1)}, {lane(rd, 2)}, {lane(rt, 3)});')
    elif k == 'vsqrt': sub(L, at, 'sqrtf(std::max(0.0f, ft))', 'sqrtf(fabsf(ft))')
    elif k == 'vdiv': sub(L, at, '(ft != 0.0f) ? (fs / ft) : 0.0f;', '(ft != 0.0f) ? (fs / ft) : vu_max(fs, ft);')
    elif k == 'vrsqrt': assert rd == 0 and w >> 21 & 3 == 3; sub(L, at, '(ft > 0.0f) ? (1.0f / sqrtf(ft)) : 0.0f;', '(ft != 0.0f) ? (1.0f / sqrtf(fabsf(ft))) : vu_max(1.0f, ft);')
    elif k == 'prot3w': sub(L, at, '_MM_SHUFFLE(0,3,2,1)', '_MM_SHUFFLE(3,0,2,1)')
    elif k == 'pexcw': sub(L, at, '_MM_SHUFFLE(1,0,3,2)', '_MM_SHUFFLE(3,1,2,0)')
    elif k == 'pexew': assert t.count(f'PS2_PEXEW({T})') == 1, t; whole(L, at, D + f'_mm_shuffle_epi32({T}, _MM_SHUFFLE(3,0,1,2)));')      # words 0 and 2 change places
    elif k == 'pmfhi': assert 'ctx->hi)' in t; whole(L, at, D + 'EE_VEC(ctx->hi, ctx->hi1));')
    elif k == 'pmflo': assert 'ctx->lo)' in t; whole(L, at, D + 'EE_VEC(ctx->lo, ctx->lo1));')
    elif k in ('pmthi', 'pmtlo'): r = k[3:]; r = {'hi': 'hi', 'lo': 'lo'}[r]; assert t.strip().startswith(f'ctx->{r} = ') and len(at) == 1, t; whole(L, at, f'{{ const uint64_t t_ = ee_hi64({S}); ctx->{r} = GPR_U64(ctx, {rs}); ctx->{r}1 = t_; }}')
    elif k == 'psllvw': assert 'PS2_PSLLVW(' in t; whole(L, at, D + f'ee_psllvw({T}, {S}));')
    elif k == 'pdivw': assert 'rs0 / rt0' in t; whole(L, at, f'{{ const int32_t a_ = GPR_S32(ctx, {rs}), b_ = GPR_S32(ctx, {rt}), c_ = (int32_t)ee_hi64({S}), d_ = (int32_t)ee_hi64({T}); ctx->lo = ee_quot(a_, b_); ctx->hi = ee_rem(a_, b_); ctx->lo1 = ee_quot(c_, d_); ctx->hi1 = ee_rem(c_, d_); }}')
    else: assert ('_mm_madd_epi16' if k == 'pmaddh' else '_mm_mul_epu32') in t; whole(L, at, f'{{ uint64_t t_[4] = {{ctx->lo, ctx->hi, ctx->lo1, ctx->hi1}}; const __m128i v_ = ee_{k}(t_, {S}, {T}); ctx->lo = t_[0]; ctx->hi = t_[1]; ctx->lo1 = t_[2]; ctx->hi1 = t_[3]; {D}v_); }}')
    C[k] += 1
def flags(L):
    """MAC and status flags, at the instructions whose flags the game reads. All reads are in straight pieces of code; anything else stops"""
    at = [(i, int(m[1], 16), int(m[2], 16)) for i, l in enumerate(L) if l and (m := INS.match(l))]; put = {}
    for n, (i, a, w) in enumerate(at):
        if w >> 26 != 18 or w >> 21 & 31 != 2 or w >> 11 & 31 not in (16, 17): continue
        r = w >> 11 & 31; m = next(x & 0xFFFF for _, _, x in at[n+1:n+4] if x >> 26 == 12); src = []; k = n - 1                 # andi: the bits it wants
        while True:
            j, b, x = at[k]; assert b == a - 4 * (n - k) and not (x >> 26 in (1, 2, 3, 4, 5, 6, 7, 20, 21, 22, 23) or x >> 26 == 0 and x & 63 in (8, 9)), (hex(a), L[j])
            assert not any(l and l.startswith('label_') for l in L[at[k][0]:at[k+1][0]]), (hex(a), 'a label in between')
            if r == 16 and x >> 26 == 18 and x >> 21 & 31 == 6 and x >> 11 & 31 == 16: assert x >> 16 & 31 == 0; break           # ctc2 $zero, status
            if flagged(x):
                src.append((j, x))
                if r == 17: break
            k -= 1
        for j, x in src:
            de, ft, fs, fd, fn = f(x); ls = [l for l in range(4) if de >> (3 - l) & 1]; o = body(L, j)[0]
            if r == 16:
                assert m & ~0xC0 == 0 and fn == 44; put[j] = (o, '    ' + ' '.join(f'ctx->vu0_status = vu_sticky(ctx->vu0_status, FPU_SUB_S({lane(fs, l)}, {lane(ft, l)}));' for l in ls) + '      // sticky flags')
            else:
                want = [l for l in range(4) if m & 0x11 << (3 - l)]; assert m & ~0xFF == 0 and set(want) <= set(ls)
                if fn == 0x2E: e = [(l, f'FPU_SUB_S({acc(l)}, FPU_MUL_S({lane(fs, (l + 1) % 3)}, {lane(ft, (l + 2) % 3)}))') for l in want]
                else: assert 8 <= fn < 12, L[j]; e = [(l, f'FPU_ADD_S({acc(l)}, FPU_MUL_S({lane(fs, l)}, {lane(ft, fn & 3)}))') for l in want]
                put[j] = (o, '    ctx->vu0_mac_flags = ' + ' | '.join(f'vu_mac({l}, {x})' for l, x in e) + ';      // MAC flags ' + hex(sum(0x11 << (3 - l) for l in want)))
        C['reads of flags'] += 1
    for o, t in put.values(): L[o] = t + '\n' + L[o]; C['flags'] += 1                                                         # before the instruction: it may overwrite what it reads
for m in ('main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title'):
    for p in sorted(glob.glob(f'{G}/{m}/*_0x*.cpp')):
        if 'gap_00367080' in p: continue
        t = open(p).read(); assert 'vu_max' not in t and 'vu_clip' not in t and 'ee_hi64' not in t, 'already corrected: ' + p
        L = t.split('\n'); I = [(i, int(q[2], 16)) for i, l in enumerate(L) if (q := INS.match(l))]; hit = [(i, w, k) for i, w in I if (k := name(w))]
        if any(w >> 26 == 18 and w >> 21 & 31 == 2 and w >> 11 & 31 in (16, 17) for _, w in I): flags(L)
        for i, w, k in hit: fix(L, i, w, k)
        n = '\n'.join(l for l in L if l is not None)
        if n != t: open(p, 'w').write(n); C['files'] += 1
print(', '.join(f'{k} {n}' for k, n in C.items()))
