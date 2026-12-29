"""which statement reads a register before the function (or a call in it) set it? early.py MODULE:ADDR REG [after: also values that crossed a call]"""
import sys, os, re, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import lean, lean_sum as S
def early(m, a, r):
    p = glob.glob(f'{S.R}/generated/{m}/*_0x{a:x}.cpp')[0]; t = open(p).read(); q = next(lean.FUNC.finditer(t)); N, res = lean.parse(t[q.end():t.rindex('\n}') + 1], {}); N = S.prep(N) if hasattr(S, 'prep') else N; lean.jumps(N, {}); lean.flow(N)
    # forward: may the value be one the function did not set itself
    st = [None] * len(N); w = [(0, 1)]; out = []
    while w:
        k, v = w.pop()
        if st[k] is not None and st[k] >= v: continue
        st[k] = max(v, st[k] or 0); n = N[k]
        if n.kind in ('call', 'opaque'): v = 1
        elif r in n.df and not n.may: v = 0
        w += [(s, v) for s in n.succ]
    return [(k, n.kind, n.text[:170]) for k, n in enumerate(N) if st[k] and r in n.use]
if __name__ == '__main__':
    m, a = sys.argv[1].split(':'); r = sys.argv[2]; r = (r[0], r[1:]) if r[0] in 'GHF' and r[1:].isdigit() else tuple(r.split(',')) 
    for x in early(m, int(a, 16), r)[:4]: print(sys.argv[1], sys.argv[2], *x)
