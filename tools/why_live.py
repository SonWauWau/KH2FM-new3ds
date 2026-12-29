"""why does lean_sum think a register is needed after function X returns? why_live.py ADDR REG..."""
import sys, os, pickle, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import lean_sum as S
F, E, lr, reads, mustw, keepall, ind, direct, eof = pickle.load(open(S.R + '/build/sumdebug.pickle', 'rb'))
top = lambda t: t[:2] if type(t) is tuple else t; mw = lambda t: mustw[t] & ~keepall[t] if type(t) is str or len(t) == 2 else 0
sites = collections.defaultdict(list)
for k, (B, *_) in F.items():
    for i, b in enumerate(B):
        if b[4] and b[4][0] in ('call', 'tail'): sites[top(b[4][1])].append((k, i, b[4][0]))
nm = lambda k: k if type(k) is str else f'{k[0]}:{k[1]:x}'
def trace(f, r):
    bit = S.IDX[r]; seen = {f}; q = collections.deque([(f, ())]); out = []
    while q and len(out) < 6:
        f, path = q.popleft()
        for k, i, kind in sites[f] + (sites['IND'] if f in ind else []):
            B = F[k][0]
            if kind == 'tail':
                if k not in seen: seen.add(k); q.append((k, path + (f'tail from {nm(k)}',)))
                continue
            w = collections.deque(B[i][3]); vis = set(w)                   # forward through the caller until something reads it
            while w:
                b = w.popleft(); u, kl, sx, su, e, ko = B[b]
                why = None
                if not e and S.flows(u, 0) & bit or e and u & bit: why = f'read in {nm(k)} block {b}'
                elif e and e[0] in ('call', 'tail') and (reads[e[1]] if len(e[1]) == 3 and type(e[1]) is tuple else S.weak(reads[e[1]])) & bit: why = f'{nm(k)} calls {nm(e[1])} which reads it'
                elif e and e[0] == 'opaque' and S.OPR & bit: why = f'library call in {nm(k)}'
                if why: out.append(path + (why,)); break
                if not e and not S.flows(u, bit) & bit or e and (e[0] in ('call', 'tail') and mw(e[1]) & bit): continue
                if e and e[0] in ('ret', 'tail'):
                    if k not in seen: seen.add(k); q.append((k, path + (f'returned by {nm(k)}',)))
                    continue
                for s in su:
                    if s not in vis: vis.add(s); w.append(s)
    return out
if __name__ == '__main__':
    k = ('main', int(sys.argv[1], 16))
    for r in sys.argv[2:]:
        print(r); [print('   ', ' <- '.join(x)[:400]) for x in trace(k, (r[0], r[1:]) if r[0] in 'GHF' and r[1:].isdigit() else (r,))]
