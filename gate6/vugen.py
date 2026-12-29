#!/usr/bin/env python3
"""The programs of the PS2's second vector unit, translated ahead of time: vugen.py FOLDER OUT.h
FOLDER: programs as gate6/vu1.h writes them with VUDUMP=folder (*.vu: start, count, then address + 8 bytes for each instruction).
What the interpreter in vu1.h works out for every instruction while running - which result of the divider, which flags can be seen already - is the same each time a program passes a place in the same way.
So every program is followed once with all delays (states), states that behave the same are put together, and what is left is plain C++. Compared with the interpreter by VUCHECK=1 on the PC."""
import sys, os, struct, glob
X = 'xyzw'
def f32(u): return struct.unpack('<f', struct.pack('<I', u))[0]
class Op: pass
def decode(l, u):
    o = Op(); o.raw = l; o.end = u >> 30 & 1; o.um = u >> 21 & 15; o.ut = u >> 16 & 31; o.us = u >> 11 & 31; o.ud = u >> 6 & 31; o.lm = l >> 21 & 15; o.lt = l >> 16 & 31; o.ls = l >> 11 & 31; o.ld = l >> 6 & 31; o.lf = l >> 21 & 3; o.lg = l >> 23 & 3
    im = l & 0x7FF; o.imm = im - 2048 * (im >> 10); f = u & 63; A = ['ADD', 'SUB', 'MADD', 'MSUB', 'MAX', 'MINI', 'MUL']; S = ['ADDA', 'SUBA', 'MADDA', 'MSUBA', 'MULA']; o.b = 'v'
    if f < 0x1C: o.u = A[f >> 2]; o.b = f & 3
    elif f < 0x3C:
        T = {0x1C: ('MUL', 'q'), 0x1D: ('MAX', 'i'), 0x1E: ('MUL', 'i'), 0x1F: ('MINI', 'i'), 0x20: ('ADD', 'q'), 0x21: ('MADD', 'q'), 0x22: ('ADD', 'i'), 0x23: ('MADD', 'i'), 0x24: ('SUB', 'q'), 0x25: ('MSUB', 'q'), 0x26: ('SUB', 'i'), 0x27: ('MSUB', 'i'), 0x28: ('ADD', 'v'), 0x29: ('MADD', 'v'), 0x2A: ('MUL', 'v'), 0x2B: ('MAX', 'v'), 0x2C: ('SUB', 'v'), 0x2D: ('MSUB', 'v'), 0x2E: ('OPMSUB', 'v'), 0x2F: ('MINI', 'v')}
        o.u, o.b = T[f]
    else:
        k = (f & 3) | (u >> 4 & 0x7C)
        if k < 16: o.u = S[k >> 2]; o.b = k & 3
        elif k < 0x14: o.u = 'ITOF'; o.b = k & 3
        elif k < 0x18: o.u = 'FTOI'; o.b = k & 3
        elif k < 0x1C: o.u = 'MULA'; o.b = k & 3
        else:
            T = {0x1C: ('MULA', 'q'), 0x1D: ('ABS', 'v'), 0x1E: ('MULA', 'i'), 0x1F: ('CLIP', 'v'), 0x20: ('ADDA', 'q'), 0x21: ('MADDA', 'q'), 0x22: ('ADDA', 'i'), 0x23: ('MADDA', 'i'), 0x24: ('SUBA', 'q'), 0x25: ('MSUBA', 'q'), 0x26: ('SUBA', 'i'), 0x27: ('MSUBA', 'i'), 0x28: ('ADDA', 'v'), 0x29: ('MADDA', 'v'), 0x2A: ('MULA', 'v'), 0x2C: ('SUBA', 'v'), 0x2D: ('MSUBA', 'v'), 0x2E: ('OPMULA', 'v'), 0x2F: ('NOP', 'v')}
            o.u, o.b = T[k]
    if u >> 31: o.l = 'LOI'; return o
    if l == 0x8000033C or not l: o.l = 'NOP'; return o
    c = l >> 25; i15 = (l >> 10 & 0x7800) | (l & 0x7FF)
    L = {0: 'LQ', 1: 'SQ', 4: 'ILW', 5: 'ISW', 8: 'IADDIU', 9: 'IADDIU', 0x11: 'FCSET', 0x12: 'FCAND', 0x1A: 'FMAND', 0x20: 'B', 0x21: 'BAL', 0x24: 'JR', 0x25: 'JALR', 0x28: 'IBEQ', 0x29: 'IBNE', 0x2C: 'IBLTZ', 0x2D: 'IBGTZ', 0x2E: 'IBLEZ', 0x2F: 'IBGEZ'}
    if c == 8: o.imm = i15
    if c == 9: o.imm = -i15
    if c in L: o.l = L[c]; return o
    if c != 0x40: raise KeyError('lower %x' % c)
    g = l & 63
    if g < 0x3C:
        o.l = {0x30: 'IADD', 0x31: 'ISUB', 0x32: 'IADDI', 0x34: 'IAND', 0x35: 'IOR'}[g]
        if g == 0x32: o.imm = o.ld - 32 * (o.ld >> 4)
        return o
    k = (g & 3) | (l >> 4 & 0x7C)
    if 0x70 <= k <= 0x7E and k != 0x7B: o.l = 'EFU'; o.imm = k; return o
    o.l = {0x30: 'MOVE', 0x31: 'MR32', 0x34: 'LQI', 0x35: 'SQI', 0x36: 'LQD', 0x37: 'SQD', 0x38: 'DIV', 0x39: 'SQRT', 0x3A: 'RSQRT', 0x3B: 'WAITQ', 0x3C: 'MTIR', 0x3D: 'MFIR', 0x3E: 'ILWR', 0x3F: 'ISWR', 0x64: 'MFP', 0x68: 'XTOP', 0x69: 'XITOP', 0x6C: 'XGKICK', 0x7B: 'WAITP'}[k]
    if o.l == 'MOVE' and (not o.lm or not o.lt): o.l = 'NOP'
    return o
CONST = ('ITOF', 'FTOI', 'ABS'); TOACC = ('ADDA', 'SUBA', 'MULA', 'MADDA', 'MSUBA', 'OPMULA'); NOFLAG = ('MAX', 'MINI', 'ABS', 'ITOF', 'FTOI', 'CLIP', 'NOP')
JUMP = ('B', 'BAL', 'JR', 'JALR'); IF = ('IBEQ', 'IBNE', 'IBLTZ', 'IBGTZ', 'IBLEZ', 'IBGEZ')
def comps(m): return [i for i in range(4) if m >> (3 - i) & 1]
def sets_vi(o):
    """the number register that is changed so that a jump right behind it still sees the old value"""
    if o.l in ('ILW', 'ILWR', 'IADDIU', 'IADDI', 'FMAND', 'BAL', 'JALR', 'MTIR', 'XTOP', 'XITOP'): return o.lt & 15
    if o.l in ('IADD', 'ISUB', 'IAND', 'IOR'): return o.ld & 15
    if o.l in ('LQI', 'LQD'): return o.ls & 15
    if o.l in ('SQI', 'SQD'): return o.lt & 15
    return 0
class Prog:
    def __init__(s, key, start, code):
        s.key, s.start, s.words = key, start, code; s.op = {a: decode(l, u) for a, l, u in code}; back = {o.ls & 15 for o in s.op.values() if o.l in ('JR', 'JALR')}; s.links = sorted({a + 2 for a, o in s.op.items() if o.l in ('BAL', 'JALR')} | {o.imm & 2047 for o in s.op.values() if o.l in ('IADDIU', 'IADDI') and not o.ls & 15 and o.lt & 15 in back});      # a program may also set the way back itself
        s.follow(); s.join(); s.live_consts()
    def step(s, st):
        """one instruction with everything that is still under way: st = (pc, jump, stop, old, q, p, ready, clips, macs), times counted from now. Returns what is special here, and the next states"""
        pc, jump, stop, old, qa, pa, ready, clips, macs = st; o = s.op[pc]; R = dict(ready); t = 1; info = []
        def need(r):
            nonlocal t
            if r and R.get(r, 0) > t: t = R[r]
        if o.u != 'NOP':
            if o.us: need(o.us)
            if (o.b == 'v' or o.b in (0, 1, 2, 3)) and o.u not in CONST: need(o.ut)
            if o.b == 'q': info.append(('q', qa > t))
            if o.u == 'CLIP': clips = (t,) + clips
            if o.u not in NOFLAG: macs = (t,) + macs
        l = o.l
        if l in ('SQ', 'SQI', 'SQD', 'MOVE', 'MR32', 'MTIR', 'EFU'): need(o.ls)
        if l in ('DIV', 'RSQRT', 'SQRT'):
            if l != 'SQRT': need(o.ls)
            need(o.lt); t = max(t, qa); qa = t + (13 if l == 'RSQRT' else 7)
        if l == 'WAITQ': t = max(t, qa)
        if l == 'MFP': info.append(('p', pa > t))
        if l == 'WAITP': t = max(t, pa)
        if l == 'EFU': t = max(t, pa); pa = t + 24
        if l == 'FCAND': info.append(('c', sum(a + 4 > t for a in clips)))
        if l == 'FMAND': info.append(('m', sum(a + 4 > t for a in macs)))
        if l == 'FCSET': clips = ()
        if l in ('LQ', 'LQI', 'LQD', 'MOVE', 'MR32', 'MFIR', 'MFP') and o.lt: R[o.lt] = t + 4
        if o.u != 'NOP' and o.u not in TOACC and o.u != 'CLIP':
            d = o.ut if o.u in CONST else o.ud
            if d: R[d] = t + 4
        if l in IF: info.append(('old', old if old and old == (o.ls & 15) else 0, old if old and l in ('IBEQ', 'IBNE') and old == (o.lt & 15) else 0))
        def norm(npc, nj, ns): return (npc, nj, ns, sets_vi(o), max(0, qa - t), max(0, pa - t), tuple(sorted((r, v - t) for r, v in R.items() if v > t)), tuple(a - t for a in clips if a + 4 > t), tuple(a - t for a in macs if a + 4 > t))
        n = (pc + 1) & 2047
        if stop: return tuple(info), [('end', n)]
        ns = o.end
        if jump is not None:
            if l in JUMP: raise KeyError('jump behind a jump at %x' % pc)
            if l in IF:      # some programs begin with a jump that has the end of a loop behind it: its counter is 0 there. If not, it is reported
                if jump == 'r': raise KeyError('jump behind a return at %x' % pc)
                return tuple(info), [('no', norm(jump, None, ns)), ('yes', norm(4096 + pc, None, 0))]
            if jump == 'r': return tuple(info), [(k, norm(k, None, ns)) for k in s.links]
            return tuple(info), [(None, norm(jump, None, ns))]
        if l in ('JR', 'JALR'): return tuple(info), [(None, norm(n, 'r', ns))]
        if l in ('B', 'BAL'): return tuple(info), [(None, norm(n, (pc + 1 + o.imm) & 2047, ns))]
        if l in IF: return tuple(info), [('no', norm(n, None, ns)), ('yes', norm(n, (pc + 1 + o.imm) & 2047, ns))]
        return tuple(info), [(None, norm(n, None, ns))]
    def follow(s):
        first = (s.start, None, 0, 0, 0, 0, (), (), ()); s.st = {first: 0}; s.lab, s.next = [], []; todo = [first]; i = 0
        while i < len(todo):
            st = todo[i]; i += 1
            if st[0] not in s.op: s.lab.append((st[0], 'lost')); s.next.append([]); continue
            info, nx = s.step(st); out = []
            for k, x in nx:
                if k == 'end': out.append((('end', x), None)); continue
                if x not in s.st: s.st[x] = len(todo); todo.append(x)
                out.append((k, s.st[x]))
            s.lab.append((st[0], info, st[1], st[2])); s.next.append(out)
            if len(todo) > 400000: raise KeyError('too many states')
        s.states = len(todo)
    def join(s):
        """states that cannot be told apart become one"""
        c = {}; cls = [c.setdefault(l, len(c)) for l in s.lab]; n = len(c)
        while True:
            c = {}; new = [c.setdefault((cls[i], tuple((k, None if x is None else cls[x]) for k, x in s.next[i])), len(c)) for i in range(len(cls))]; cls = new
            if len(c) == n: break
            n = len(c)
        s.node = [None] * n
        for i, k in enumerate(cls):
            if s.node[k] is None: s.node[k] = (s.lab[i], [(a, None if x is None else cls[x]) for a, x in s.next[i]])
        s.first = cls[0]
    # what every node reads and writes. Names: f3x a.x (ACC) i5 q Q (the newest result of the divider) p P I; c0..c7 the last clippings (6 bits each), m0..m7 the last flags
    def rw(s, k):
        lab, nx = s.node[k]
        if lab[1] == 'lost': return [], [], []
        o = s.op[lab[0]]; info = dict((i[0], i[1:]) for i in lab[1]); R, W = [], []; F = lambda r, i: 'f%d%s' % (r, X[i])
        if o.u != 'NOP':
            cs = comps(o.um)
            if o.u == 'CLIP': cs = [0, 1, 2]
            if o.u in ('OPMULA', 'OPMSUB'): R += [F(o.us, i) for i in range(3)] + [F(o.ut, i) for i in range(3)] + (['a' + X[i] for i in cs] if o.u == 'OPMSUB' else [])
            else:
                R += [F(o.us, i) for i in cs]
                if o.u in CONST: pass
                elif o.u == 'CLIP': R += [F(o.ut, 3)]
                elif o.b == 'v': R += [F(o.ut, i) for i in cs]
                elif o.b == 'q': R += ['q' if info['q'][0] else 'Q']
                elif o.b == 'i': R += ['I']
                else: R += [F(o.ut, o.b)]
                if o.u in ('MADD', 'MSUB', 'MADDA', 'MSUBA'): R += ['a' + X[i] for i in cs]
            if o.u in TOACC: W += ['a' + X[i] for i in cs]
            elif o.u != 'CLIP':
                d = o.ut if o.u in CONST else o.ud
                if d: W += [F(d, i) for i in cs]
        l = o.l; vi = lambda r: ['i%d' % (r & 15)] if r & 15 else []
        if l in ('LQ', 'LQI', 'LQD', 'ILW', 'ILWR'): R += vi(o.ls)
        if l in ('LQ', 'LQI', 'LQD') and o.lt: W += [F(o.lt, i) for i in comps(o.lm)]
        if l in ('SQ', 'SQI', 'SQD'): R += vi(o.lt) + [F(o.ls, i) for i in comps(o.lm)]
        if l in ('ISW', 'ISWR'): R += vi(o.ls) + vi(o.lt)
        if l in ('IADDIU', 'IADDI', 'FMAND', 'JR', 'JALR', 'XGKICK', 'MFIR'): R += vi(o.ls)
        if l in ('IADD', 'ISUB', 'IAND', 'IOR'): R += vi(o.ls) + vi(o.lt)
        if l in IF:
            a, b = info['old']; R += [] if a else vi(o.ls); R += [] if b or l not in ('IBEQ', 'IBNE') else vi(o.lt); R += ['old'] if a or b else []
        if l == 'MOVE': R += [F(o.ls, i) for i in comps(o.lm)]
        if l == 'MR32': R += [F(o.ls, (i + 1) & 3) for i in comps(o.lm)]
        if l in ('MOVE', 'MR32', 'MFIR', 'MFP') and o.lt: W += [F(o.lt, i) for i in comps(o.lm)]
        if l in ('DIV', 'RSQRT'): R += [F(o.ls, o.lf)]
        if l in ('DIV', 'SQRT', 'RSQRT'): R += [F(o.lt, o.lg), 'Q']; W += ['q', 'Q']
        if l == 'MTIR': R += [F(o.ls, o.lf)]
        if l == 'MFP': R += ['p' if info['p'][0] else 'P']
        if l == 'EFU': R += [F(o.ls, i) for i in ((0, 1, 2) if o.imm < 0x74 else (0, 1) if o.imm == 0x74 else (0, 2) if o.imm == 0x75 else (0, 1, 2, 3) if o.imm == 0x76 else (o.lf,))] + ['P']; W += ['p', 'P']
        if l == 'LOI': W += ['I']
        if l == 'FCAND': W += ['i1']
        w = sets_vi(o)
        if w: W += ['i%d' % w]; R += ['i%d' % w]       # the old value may be needed by a jump behind it
        R = [r for r in R if not r.startswith('f0')]; return R, W, w
    def live_consts(s):
        """numbers that are known (a constant): the mask of the flags"""
        n = len(s.node); s.vals = [None] * n; s.vals[s.first] = {}; todo = [s.first]
        while todo:
            k = todo.pop(); lab, nx = s.node[k]
            if lab[1] == 'lost': continue
            o = s.op[lab[0]]; v = dict(s.vals[k]); get = lambda r: 0 if not r & 15 else v.get(r & 15); w = sets_vi(o) or (1 if o.l == 'FCAND' else 0); x = None
            if o.l in ('IADDIU', 'IADDI') and get(o.ls) is not None: x = (get(o.ls) + o.imm) & 0xFFFF
            elif o.l == 'IADD' and None not in (get(o.ls), get(o.lt)): x = (get(o.ls) + get(o.lt)) & 0xFFFF
            elif o.l == 'IOR' and None not in (get(o.ls), get(o.lt)): x = get(o.ls) | get(o.lt)
            if w: v.pop(w, None)
            if w and x is not None: v[w] = x
            for a, m in nx:
                if m is None: continue
                if s.vals[m] is None: s.vals[m] = dict(v); todo.append(m)
                else:
                    j = {a_: b for a_, b in s.vals[m].items() if v.get(a_) == b}
                    if j != s.vals[m]: s.vals[m] = j; todo.append(m)
        for i in range(n):
            if s.vals[i] is None: s.vals[i] = {}
    def liveness(s, at_end):
        """backwards: which names are still needed before every node; for the clippings and flags which bits (at_end: names -> bits needed after the program)"""
        n = len(s.node); s.io = [s.rw(k) for k in range(n)]; before = [{} for _ in range(n)]; pred = [[] for _ in range(n)]
        for k in range(n):
            for a, m in s.node[k][1]:
                if m is not None: pred[m].append(k)
        todo = list(range(n)); inq = [True] * n; s.after = [None] * n
        while todo:
            k = todo.pop(); inq[k] = False; lab, nx = s.node[k]
            if lab[1] == 'lost': continue
            o = s.op[lab[0]]; info = dict((i[0], i[1:]) for i in lab[1]); out = {}
            for a, m in nx:
                for x, b in (at_end if m is None else before[m]).items(): out[x] = out.get(x, 0) | b
            s.after[k] = dict(out); R, W, w = s.io[k]; live = dict(out)
            if o.l == 'FCSET':
                for j in range(8): live.pop('c%d' % j, None)
            # the lower instruction looks at the flags after the upper one has pushed its own in
            if o.l == 'FCAND':
                for j in range(4):
                    b = o.raw >> (6 * j) & 63
                    if b: live['c%d' % (info['c'][0] + j)] = live.get('c%d' % (info['c'][0] + j), 0) | b
            if o.l == 'FMAND':
                c = s.vals[k].get(o.ls & 15) if o.ls & 15 else 0; j = 'm%d' % info['m'][0]; live[j] = live.get(j, 0) | (0xFF if c is None else c & 0xFF)
            s.mid = None
            if o.u == 'CLIP': s.need_c = getattr(s, 'need_c', {}); s.need_c[k] = live.pop('c0', 0); live = {('c%d' % (int(x[1:]) - 1) if x[0] == 'c' else x): b for x, b in live.items()}
            if o.u != 'NOP' and o.u not in NOFLAG: s.need_m = getattr(s, 'need_m', {}); s.need_m[k] = live.pop('m0', 0); live = {('m%d' % (int(x[1:]) - 1) if x[0] == 'm' else x): b for x, b in live.items()}
            old = live.pop('old', 0)
            for x in W: live.pop(x, None)
            for x in R:
                if x == 'i%d' % w and w and x not in [r for r in R if r == x][1:] and not old and R.count(x) == 1: continue      # only the old value for a jump that is not there
                live[x] = live.get(x, 0) | 1
            if live != before[k]:
                before[k] = live
                for m in pred[k]:
                    if not inq[m]: inq[m] = True; todo.append(m)
        s.before = before; return before[s.first]
    def written(s):
        w = set()
        for k in range(len(s.node)):
            w |= set(s.io[k][1]); o = s.op.get(s.node[k][0][0])
            if o and o.u == 'CLIP' or o and o.l == 'FCSET': w |= {'c%d' % j for j in range(8)}
            if o and o.u != 'NOP' and o.u not in NOFLAG: w |= {'m%d' % j for j in range(8)}
        return w
    # ---- C++
    def text(s, k):
        lab, nx = s.node[k]; pc = lab[0]
        if lab[1] == 'lost': return ['LOST(0x%x);' % pc]
        o = s.op[pc]; info = dict((i[0], i[1:]) for i in lab[1]); after = s.after[k]; T = []; F = lambda r, i: ('1.f' if i == 3 else '0.f') if r == 0 else 'f%d%s' % (r, X[i]); V = lambda r: 'i%d' % (r & 15) if r & 15 else '0'; late = []
        if o.u == 'CLIP':
            b = s.need_c.get(k, 0); sh = [j for j in range(7, 0, -1) if 'c%d' % j in s.after_upper(k, 'c')]
            if b: T.append('const s32 w_ = bits(%s) & 0x7FFFFFFF; const u32 c_ = %s;' % (F(o.ut, 3), ' | '.join('(u32)((s32)%s > w_) << %d' % ('bits(%s)' % F(o.us, j >> 1) if not j & 1 else '(bits(%s) ^ 0x80000000u)' % F(o.us, j >> 1), j) for j in range(6) if b >> j & 1)))
            for j in sh: T.append('c%d = c%d;' % (j, j - 1))
            if b: T.append('c0 = c_;')
        elif o.u != 'NOP':
            cs = comps(o.um); b = lambda i: F(o.ut, i) if o.b == 'v' else ('q' if info['q'][0] else 'Q') if o.b == 'q' else 'I' if o.b == 'i' else F(o.ut, o.b); a = lambda i: F(o.us, i); C = lambda i: 'a' + X[i]; u = o.u.rstrip('A') if o.u in ('ADDA', 'SUBA', 'MULA', 'MADDA', 'MSUBA') else o.u
            E = {'ADD': lambda i: 'TAME(%s + %s)' % (a(i), b(i)), 'SUB': lambda i: 'TAME(%s - %s)' % (a(i), b(i)), 'MUL': lambda i: 'TAME(%s * %s)' % (a(i), b(i)), 'MADD': lambda i: 'TAME(%s + %s * %s)' % (C(i), a(i), b(i)), 'MSUB': lambda i: 'TAME(%s - %s * %s)' % (C(i), a(i), b(i)), 'MAX': lambda i: 'larger(%s, %s)' % (a(i), b(i)), 'MINI': lambda i: 'smaller(%s, %s)' % (a(i), b(i)), 'ABS': lambda i: 'fabsf(%s)' % a(i), 'ITOF': lambda i: 'itof(%s) * %s' % (a(i), ('1.f', '(1 / 16.f)', '(1 / 4096.f)', '(1 / 32768.f)')[o.b]), 'FTOI': lambda i: 'ftoi(%s * %s)' % (a(i), ('1.f', '16.f', '4096.f', '32768.f')[o.b]),
                 'OPMULA': lambda i: '%s * %s' % (F(o.us, (i + 1) % 3), F(o.ut, (i + 2) % 3)), 'OPMSUB': lambda i: 'TAME(%s - %s * %s)' % (C(i), F(o.us, (i + 1) % 3), F(o.ut, (i + 2) % 3))}[u]
            d = o.ut if o.u in CONST else o.ud; m = s.need_m.get(k, 0) if o.u not in NOFLAG else 0; name = (lambda i: C(i)) if o.u in TOACC else (lambda i: F(d, i)); keep = [i for i in cs if (o.u in TOACC or d) and name(i) in after or m >> (3 - i) & 1 or m >> (7 - i) & 1]
            if o.u in TOACC: keep = [i for i in cs if name(i) in after or m >> (3 - i) & 1 or m >> (7 - i) & 1]
            for i in keep: T.append('const float r%s = %s;' % (X[i], E(i)))
            if m: T.append('const u32 m_ = %s;' % (' | '.join(['(bits(r%s) >> 31) << %d' % (X[i], 7 - i) for i in cs if m >> (7 - i) & 1] + ['(u32)!(bits(r%s) << 1) << %d' % (X[i], 3 - i) for i in cs if m >> (3 - i) & 1]) or '0'))
            if o.u not in NOFLAG:
                for j in range(7, 0, -1):
                    if 'm%d' % j in s.after_upper(k, 'm'): T.append('m%d = m%d;' % (j, j - 1))
                if m: T.append('m0 = m_;')
            for i in keep:
                if (o.u in TOACC or d) and name(i) in after: late.append('%s = r%s;' % (name(i), X[i]))
        l = o.l; w = sets_vi(o); L = []; up = {x.split(' ')[0] for x in late}
        if w and 'old' in after: L.append('old = i%d;' % w)
        at = lambda r, im: 'AT(%s + %d)' % (V(r), im) if r & 15 else 'AT(%d)' % (im & 1023)
        def load(src): return ' '.join('%s = g_[%d];' % (F(o.lt, i), i) for i in comps(o.lm) if F(o.lt, i) in after and o.lt)
        if l in ('LQ', 'LQI', 'LQD'):
            if l == 'LQD' and o.ls & 15: L.append('%s = (%s - 1) & 0xFFFF;' % (V(o.ls), V(o.ls)))
            x = load(0)
            if x: L.append('{ const float* g_ = %s; %s }' % (at(o.ls, o.imm if l == 'LQ' else 0), x))
            if l == 'LQI' and o.ls & 15: L.append('%s = (%s + 1) & 0xFFFF;' % (V(o.ls), V(o.ls)))
        elif l in ('SQ', 'SQI', 'SQD'):
            if l == 'SQD' and o.lt & 15: L.append('%s = (%s - 1) & 0xFFFF;' % (V(o.lt), V(o.lt)))
            if o.lm: L.append('{ float* g_ = %s; %s }' % (at(o.lt, o.imm if l == 'SQ' else 0), ' '.join('g_[%d] = %s;' % (i, F(o.ls, i)) for i in comps(o.lm))))
            if l == 'SQI' and o.lt & 15: L.append('%s = (%s + 1) & 0xFFFF;' % (V(o.lt), V(o.lt)))
        elif l in ('ILW', 'ILWR'):
            if o.lt & 15 and o.lm: L.append('%s = LOW(%s + %d);' % (V(o.lt), at(o.ls, o.imm if l == 'ILW' else 0), comps(o.lm)[-1]))
        elif l in ('ISW', 'ISWR'): L.append('{ float* g_ = %s; %s }' % (at(o.ls, o.imm if l == 'ISW' else 0), ' '.join('PUT(g_ + %d, %s);' % (i, V(o.lt)) for i in comps(o.lm))))
        elif l in ('IADDIU', 'IADDI'):
            if o.lt & 15: L.append('%s = (%s + %d) & 0xFFFF;' % (V(o.lt), V(o.ls), o.imm))
        elif l in ('IADD', 'ISUB', 'IAND', 'IOR'):
            if o.ld & 15: L.append('%s = (%s %s %s) & 0xFFFF;' % (V(o.ld), V(o.ls), {'IADD': '+', 'ISUB': '-', 'IAND': '&', 'IOR': '|'}[l], V(o.lt)))
        elif l == 'FCAND': L.append('i1 = (%s) != 0;' % (' | '.join('(c%d & %d)' % (info['c'][0] + j, o.raw >> (6 * j) & 63) for j in range(4) if o.raw >> (6 * j) & 63) or '0'))
        elif l == 'FCSET':
            for j in range(8):
                if 'c%d' % j in after: L.append('c%d = %d;' % (j, o.raw >> (6 * j) & 63 if j < 4 else 0))
        elif l == 'FMAND':
            if o.lt & 15: L.append('%s = m%d & %s;' % (V(o.lt), info['m'][0], V(o.ls)))
        elif l in ('BAL', 'JALR', 'JR'):
            if l != 'BAL': L.append('to = %s & 2047;' % V(o.ls))
            if l != 'JR' and o.lt & 15: L.append('%s = %d;' % (V(o.lt), pc + 2))
        elif l in IF:
            a, b = info['old']; a = 'old' if a else V(o.ls); b = 'old' if b else V(o.lt); L.append('yes = %s;' % {'IBEQ': '%s == %s' % (a, b), 'IBNE': '%s != %s' % (a, b), 'IBLTZ': '(s16)%s < 0' % a, 'IBGTZ': '(s16)%s > 0' % a, 'IBLEZ': '(s16)%s <= 0' % a, 'IBGEZ': '(s16)%s >= 0' % a}[l])
        elif l in ('MOVE', 'MR32'):
            z = [i for i in comps(o.lm) if F(o.lt, i) in after]; L.append('{ %s %s }' % (' '.join('const float g%s = %s;' % (X[i], F(o.ls, i if l == 'MOVE' else (i + 1) & 3)) for i in z), ' '.join('%s = g%s;' % (F(o.lt, i), X[i]) for i in z)))
        elif l == 'MFIR': L.append('{ const float g_ = num((u32)(s32)(s16)%s); %s }' % (V(o.ls), ' '.join('%s = g_;' % F(o.lt, i) for i in comps(o.lm) if F(o.lt, i) in after)))
        elif l == 'MFP': L.append(' '.join('%s = %s;' % (F(o.lt, i), 'p' if info['p'][0] else 'P') for i in comps(o.lm) if F(o.lt, i) in after))
        elif l == 'MTIR':
            if o.lt & 15: L.append('%s = bits(%s) & 0xFFFF;' % (V(o.lt), F(o.ls, o.lf)))
        elif l == 'DIV': L.append('{ const float g_ = divide(%s, %s); q = Q; Q = g_; }' % (F(o.ls, o.lf), F(o.lt, o.lg)))
        elif l == 'SQRT': L.append('{ const float g_ = sqrtf(fabsf(%s)); q = Q; Q = g_; }' % F(o.lt, o.lg))
        elif l == 'RSQRT': L.append('{ const float g_ = rsqrt(%s, %s); q = Q; Q = g_; }' % (F(o.ls, o.lf), F(o.lt, o.lg)))
        elif l == 'EFU':
            x, y, z, v = (F(o.ls, i) for i in range(4)); S = '(%s * %s + %s * %s + %s * %s)' % (x, x, y, y, z, z); e = F(o.ls, o.lf); L.append('{ const float g_ = %s; p = P; P = g_; }' % {0x70: S, 0x71: 'one_by(%s)' % S, 0x72: 'sqrtf(%s)' % S, 0x73: 'one_by_root(%s)' % S, 0x74: 'atan2f(%s, %s)' % (y, x), 0x75: 'atan2f(%s, %s)' % (z, x), 0x76: '%s + %s + %s + %s' % (x, y, z, v), 0x78: 'sqrtf(fabsf(%s))' % e, 0x79: 'one_by_root(fabsf(%s))' % e, 0x7A: 'one_by(%s)' % e, 0x7C: 'sinf(%s)' % e, 0x7D: 'atanf(%s)' % e, 0x7E: 'expf(-%s)' % e}[o.imm])
        elif l == 'LOI': late.append('I = num(0x%xu);' % o.raw)
        elif l == 'XTOP': L.append('%s = u.top & 0xFFFF;' % V(o.lt)) if o.lt & 15 else None
        elif l == 'XITOP': L.append('%s = u.itop & 0xFFFF;' % V(o.lt)) if o.lt & 15 else None
        elif l == 'XGKICK': late.append('u.send(%s & 1023);' % V(o.ls))
        body = T + [x for x in L if x.strip()] + late; return ['{ ' + ' '.join(body) + ' }'] if body else []
    def after_upper(s, k, c):
        """the older clippings / flags that are needed once the upper instruction has pushed: what the lower one of the same pair reads, and what is needed later"""
        o = s.op[s.node[k][0][0]]; info = dict((i[0], i[1:]) for i in s.node[k][0][1]); out = {x for x in s.after[k] if x[0] == c and x[1:].isdigit()}
        if c == 'c' and o.l == 'FCSET': out = set()
        if c == 'c' and o.l == 'FCAND': out |= {'c%d' % (info['c'][0] + j) for j in range(4) if o.raw >> (6 * j) & 63}
        if c == 'm' and o.l == 'FMAND': out.add('m%d' % info['m'][0])
        return out
    def cpp(s, at_end):
        live = s.liveness(at_end); wr = s.written(); n = len(s.node); deg = [0] * n; deg[s.first] = 2
        for lab, nx in s.node:
            for a, m in nx:
                if m is not None: deg[m] += 1 if len(nx) == 1 else 2
        used = set()
        for k in range(n):
            if s.node[k][0][1] == 'lost': continue
            used |= {x for x in s.io[k][0] + s.io[k][1] if x != 'old'} | set(s.before[k]) | set(s.after[k])
        used -= {'old'}; fl = sorted(x for x in used if x[0] in 'fa' or x in 'qQpPI'); it = sorted(x for x in used if x[0] in 'icm' or x == 'old'); place = lambda x: 'u.vf[%s].f[%d]' % (x[1:-1], X.index(x[-1])) if x[0] == 'f' else 'u.acc.f[%d]' % X.index(x[1]) if x[0] == 'a' else {'q': 'u.qn', 'Q': 'u.qn', 'p': 'u.pn', 'P': 'u.pn', 'I': 'u.imm_i'}[x] if x in 'qQpPI' else 'u.vi[%s]' % x[1:] if x[0] == 'i' else '(u.clip >> %d & 63)' % (6 * int(x[1:])) if x[0] == 'c' and int(x[1:]) < 4 else '0' if x[0] == 'c' else 'u.mac' if x == 'm0' else '0'
        o = ['template <class U> void p_%s(U& u)' % s.key, '{', '    float* const mem = (float*)u.mem; (void)mem; u32 to = 0, old = 0; bool yes = false; (void)to; (void)old; (void)yes;']
        if fl: o.append('    float ' + ', '.join('%s = %s' % (x, place(x) if x in live else '0') for x in fl) + ';')
        if it: o.append('    u32 ' + ', '.join('%s = %s' % (x, place(x) if x in live else '0') for x in it) + ';')
        back = [];
        for x in sorted(at_end):
            if x in wr and x in used:
                if x[0] == 'c' or x[0] == 'm': continue
                back.append('%s = %s;' % (place(x), x))
        if any(x[0] == 'c' and x[1:].isdigit() for x in at_end) and 'c0' in wr: raise KeyError('clippings are needed by the next program')
        if any(x[0] == 'm' and x[1:].isdigit() for x in at_end) and 'm0' in wr: raise KeyError('flags are needed by the next program')
        o.append('#define BACK ' + ' '.join(back)); done = set(); todo = [s.first]; lines = 0
        while todo:
            k = todo.pop()
            if k in done: continue
            while True:
                done.add(k)
                if deg[k] > 1: o.append('L%d: __attribute__((unused));' % k)
                T = s.text(k); o += ['    ' + x for x in T]; lines += 1; lab, nx = s.node[k]
                if not nx: break
                if nx[0][0] and nx[0][0] != 'no' and isinstance(nx[0][0], tuple): o.append('    BACK u.pc = %d; return;' % nx[0][0][1]); break
                if nx[0][0] == 'no':
                    y = nx[1][1]; o.append('    if (yes) goto L%d;' % y); todo.append(y); deg[y] = max(deg[y], 2); m = nx[0][1]
                elif nx[0][0] is not None:
                    o.append('    switch (to) { %s default: LOST(to); }' % ' '.join('case %d: goto L%d;' % (a, m) for a, m in nx)); todo += [m for a, m in nx]; break
                else: m = nx[0][1]
                if m in done: o.append('    goto L%d;' % m); break
                k = m
        o += ['#undef BACK', '}']; s.lines = lines; return o
def main():
    P = []
    for fn in sorted(glob.glob(sys.argv[1] + '/*.vu')):
        b = open(fn, 'rb').read(); start, n = struct.unpack_from('<2I', b); code = [struct.unpack_from('<3I', b, 8 + 12 * i) for i in range(n)]; P.append(Prog(os.path.basename(fn)[:-3], start, code))
    need = {}
    for p in P:
        for x, b in p.liveness({}).items(): need[x] = need.get(x, 0) | b
    need.pop('old', None); o = ['/* made by gate6/vugen.py from the programs of the game: not to be edited, not to be shared. What a program leaves for the next one: %s */' % ' '.join(sorted(need)), '#pragma once', 'namespace vu {']
    for p in P: o += p.cpp({x: b for x, b in need.items()}); print('%s: start %x, %d instructions, %d states, %d left, %d written' % (p.key, p.start, len(p.op), p.states, len(p.node), p.lines))
    print('left for the next program:', ' '.join(sorted(need)))
    place = lambda x: 'u.vf[%s].f[%d]' % (x[1:-1], X.index(x[-1])) if x[0] == 'f' else 'u.acc.f[%d]' % X.index(x[1]) if x[0] == 'a' else {'Q': 'u.qn', 'P': 'u.pn', 'I': 'u.imm_i'}[x] if x in 'QPI' else 'num(u.vi[%s])' % x[1:]
    o.append('/* what the next program may read: for the comparison */ template <class U> inline u32 left_over(const U& u, float* o) { const float v[] = {%s}; memcpy(o, v, sizeof(v)); return sizeof(v) / 4; }' % ', '.join(place(x) for x in sorted(need)))
    for p in P: o.append('static const u32 w_%s[] = {%s};' % (p.key, ', '.join('0x%x, 0x%x, 0x%x' % w for w in p.words)))
    o.append('template <class U> struct Known { u32 start, count; const u32* words; void (*run)(U&); u32 key; };'); o.append('template <class U> inline const Known<U>* known_programs(u32& n) { static const Known<U> K[] = {%s}; n = %d; return K; }' % (', '.join('{0x%x, %d, w_%s, p_%s<U>, 0x%su}' % (p.start, len(p.words), p.key, p.key, p.key) for p in P), len(P))); o.append('}'); open(sys.argv[2], 'w').write('\n'.join(o) + '\n')
main()
