"""what the patch changes inside the files, compared with the owner's disc. usage: diff.py PATCH"""
import sys, os, struct, collections; sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate8')); import patch as P, kh2fs as K
names = {K.h32(l.strip()): l.strip() for l in open(K.NAMES, encoding='utf-8') if l.strip()}; byhash = {}
for (a, c), e in K.idx.items(): byhash.setdefault(a, []).append(e)
def pairs(name):
    b = P.load(P.D + name + '.kh2patch'); base = struct.unpack('<I', bytes(b[8:12]))[0]
    for h, o, cs, us, parent, link, packed, new in P.entries(b):
        e = byhash[h][0]; yield names.get(h, '%08x' % h), b, o, cs, us, packed, e
if __name__ == '__main__':
    n = same = 0; kinds = collections.Counter(); ex = {}; bigger = 0; add = 0; shape = collections.Counter()
    for nm, b, o, cs, us, packed, e in pairs(sys.argv[1]):
        new = bytes(b[o:o+cs]); old = K._open(e); n += 1
        if n == 1: print('first:', nm, 'at', o, new[:16].hex(' '), '| ours', old[:16].hex(' '), len(new), len(old))
        if new == old: same += 1; continue
        bigger += len(new) > len(old); add += len(new) - len(old)
        if new[:4] == b'BAR\1' == old[:4]:
            A, B = K.bar(old), K.bar(new); shape['same parts' if [x[:2] for x in A] == [x[:2] for x in B] else 'other parts'] += 1; k = {}
            for i, x in enumerate(A): k.setdefault((x[0], x[1], sum(y[:2] == x[:2] for y in A[:i])), [None, None])[0] = x[2]
            for i, x in enumerate(B): k.setdefault((x[0], x[1], sum(y[:2] == x[:2] for y in B[:i])), [None, None])[1] = x[2]
            for (t, m, _), (x, y) in k.items():
                if x != y: d = ('gone' if y is None else 'added' if x is None else 'changed, same size' if len(x) == len(y) else 'changed, other size'); kinds[t, d] += 1; ex.setdefault((t, d), []).append(nm + ':' + m)
        else: kinds['whole file ' + new[:4].hex(), 'same size' if len(new) == len(old) else 'other size'] += 1; ex.setdefault(('whole file ' + new[:4].hex(), 'same size' if len(new) == len(old) else 'other size'), []).append(nm)
    print(sys.argv[1], n, 'files,', same, 'the same as ours,', bigger, 'bigger, together %+.1f MB' % (add/1e6), dict(shape))
    for k, c in kinds.most_common(20): print('  %5d  type %s, %s   %s' % (c, k[0], k[1], ' '.join(ex[k][:4])[:150]))
