"""reads messages of the English disc as plain text. usage: read_en.py BAR ID.. ; or: read_en.py BAR find WORD"""
import sys, os; sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate8'), os.path.expanduser('~/kh2-3ds/gate3')]; import kh2fs as K, fill as F, diff_iso as DI
INV = {v: k for k, v in F.CODE.items()}; INV[2] = '|'; ISO = os.path.expanduser('~/kh2-3ds/build/english/en.iso')
def plain(m):
    o = ''; i = 0
    while i < len(m):
        c = m[i]
        if not c: break
        if c in INV and c != 0x10 or c == 0x10: o += INV.get(c, '/'); i += 1
        elif c in F.ARGS: o += '{' + m[i:i+1+F.ARGS[c]].hex(' ') + '}'; i += 1 + F.ARGS[c]
        else: o += '<%02x>' % c; i += 1
    return o
if __name__ == '__main__':
    D = DI.Disc(ISO); n = 'msg/jp/%s.bar' % sys.argv[1]; k = K.h32(n), K.h16(n); new = F.text(D.get(D.T[k])); old = F.text(K._open(K.idx[k])); A = dict(F.table(new)); B = dict(F.table(old))
    print(len(A), len(B), 'only English', [hex(i) for i in sorted(set(A) - set(B))][:60], 'only on the disc', [hex(i) for i in sorted(set(B) - set(A))][:20])
    if sys.argv[2:3] == ['find']: ids = [i for i in A if sys.argv[3].lower() in plain(new[A[i]:A[i]+400]).lower()]
    else: ids = [int(x, 16) for x in sys.argv[2:]]
    for i in ids[:40]: print(hex(i), plain(new[A[i]:A[i]+600]) if i in A else '-')
