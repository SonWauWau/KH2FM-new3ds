"""every file of another (patched) ISO against the owner's disc -> list of the changed ones. usage: diff_iso.py ISO OUT.json"""
import sys, os, struct, collections, json; sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate8'), os.path.expanduser('~/kh2-3ds/gate3')]; import kh2fs as K, iso as I
class Disc:
    def __init__(s, path):
        s.f = open(path, 'rb'); s.R = I.root(s.f); s.img = s.R['KH2.IMG'][0]; s.f.seek(s.R['KH2.IDX'][0]); s.first = s.table(s.f.read(s.R['KH2.IDX'][1])); s.T = dict(s.first)
        for w in 'al bb ca dc di eh es gumi hb he lk lm mu nm po tr tt wi wm zz'.split():
            k = (K.h32('000%s.idx' % w), K.h16('000%s.idx' % w))
            if k in s.T: s.T.update(s.table(s.get(s.T[k])))
    @staticmethod
    def table(b): return {struct.unpack_from('<IH', b, 4+16*k): struct.unpack_from('<HII', b, 10+16*k) for k in range(struct.unpack_from('<I', b)[0])}
    def raw(s, e): bd, off, ln = e; s.f.seek(s.img + off*2048); return s.f.read(((bd & 0x3fff)+1)*2048 if bd & 0x4000 else ln)
    def get(s, e): b = s.raw(e); return K.decompress(b) if e[0] & 0x4000 else b
if __name__ == '__main__':
    D = Disc(sys.argv[1]); names = {K.h32(l.strip()): l.strip() for l in open(K.NAMES, encoding='utf-8') if l.strip()}; ch = []; new = [names.get(k[0], '%08x' % k[0]) for k in D.T if k not in K.idx]; gone = [names.get(k[0], '%08x' % k[0]) for k in K.idx if k not in D.T]
    for k, e in D.T.items():
        if k not in K.idx: continue
        o = K.idx[k]
        if (e[0], e[2]) == (o[0], o[2]) and D.raw(e) == K.rd(K.root['KH2.IMG'][0] + o[1]*2048, len(D.raw(e))): continue
        a, b = D.get(e), K._open(o)
        if a != b: ch.append((names.get(k[0], '%08x' % k[0]), k[0], k[1], len(b), len(a)))
    json.dump(ch, open(sys.argv[2], 'w')); c = collections.Counter((n.split('/')[0] + '/' + (n.split('/')[1] if n.count('/') > 1 else '')) + ' ' + n.rsplit('.', 1)[-1] for n, *_ in ch)
    print('files', len(D.T), 'on our disc', len(K.idx), 'new', new[:20], 'gone', gone[:20]); print('changed', len(ch)); [print('  ', v, k) for k, v in c.most_common(40)]
