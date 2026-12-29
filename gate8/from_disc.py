"""a copy of the game with the German patch already in it (build/german/de.iso) -> the same six .kh2patch files the patch consists of, without packing (build/german/patch/): the rest of the build reads those and does not need to know where they came from. Contains game files: never share them"""
import os, sys, struct, collections
H = os.path.expanduser('~/kh2-3ds/'); sys.path[:0] = [H + 'gate8', H + 'gate3']; import kh2fs as K, diff_iso as DI, fill as F
OUT = H + 'build/german/patch/'; ALL = ['German_RevFinal', 'Title_RevFinal', 'GermanBattle1_RevFinal', 'GermanMap_RevFinal', 'GermanBattle2_RevFinal', 'German_RevUndubFinal']
NEED = {'msg/jp/%s.bar' % w for w in {*F.TEXT, *(t[0] for T in F.TEXT.values() for t in T.values() if isinstance(t, tuple)), 'sys'}}      # german.py looks things up in these, changed or not
def main():
    names = {K.h32(l.strip()): l.strip() for l in open(K.NAMES, encoding='utf-8') if l.strip()}; E = DI.Disc(H + 'build/german/de.iso'); os.makedirs(OUT, exist_ok=True); L = {n: [] for n in ALL}; f = {n: open(OUT + n + '.kh2patch', 'wb') for n in ALL}; say = collections.Counter()
    for o in f.values(): o.write(bytes(16))
    hashes = collections.Counter(k[0] for k in K.idx)
    for k, e in E.T.items():
        nm = names.get(k[0], '%08x' % k[0])
        if k not in K.idx or nm.startswith('000') and nm.endswith('.idx'): say['left out'] += 1; continue
        o = K.idx[k]; text = nm.startswith('msg/jp/'); need = nm in NEED
        if not need and (e[0], e[2]) == (o[0], o[2]) and E.raw(e) == K.rd(K.root['KH2.IMG'][0] + o[1]*2048, len(E.raw(e))): continue
        d = bytes(E.get(e))
        old = bytes(K._open(o))
        if not need and d == old: continue
        if old[:4] == b'BAR\1' and d[:4] != b'BAR\1': say['broken on that disc, ours kept'] += 1; print('broken on that disc, ours kept:', nm); continue      # seen: a weapon with a sound in its place
        assert hashes[k[0]] == 1, nm; n = 'German_RevFinal' if text else 'GermanMap_RevFinal' if nm.startswith('map/') else 'GermanBattle2_RevFinal'      # which one matters only for texts and rooms (gate8/german.py)
        L[n].append((k[0], f[n].tell(), len(d), len(d), 0, 0, 0, 0)); f[n].write(d); say[n] += 1
    for n, o in f.items():
        at = o.tell(); o.write(struct.pack('<I', len(L[n])) + b''.join(struct.pack('<8I', *x) + bytes(60) for x in L[n])); o.seek(0); o.write(b'KH2P' + struct.pack('<3I', 16, at, 1)); o.close()
    print(dict(say))
if __name__ == '__main__': main()
