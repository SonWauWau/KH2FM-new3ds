#!/usr/bin/env python3
"""Models with the same pieces but other pictures (recoloured enemies, chests, screens): the translator recognises a model by its pieces and would mix them up. For each of them up to 12 samples (64 bytes)
of its textures in the game's own file, at places where its twins differ; written behind the table in build/game/models.idx (h[3] = how many; model, place from the model's start, number). After pack.py.
usage: twins.py      (game files: never share the result)"""
import os, sys, struct, collections, numpy as np
R = os.path.expanduser('~/kh2-3ds/'); sys.path.insert(0, R + 'gate3'); import kh2fs as K; sys.path.insert(0, R + 'gate6'); from pack7 import FILE, models
MOST = 12
def sample(b):      # the same as sample() in gate6/lists.h
    h = 2166136261
    for w in struct.unpack('<16I', b): h = (h ^ w)*16777619 & 0xFFFFFFFF; h ^= h >> 15
    return h
d = open(R + 'build/game/models.idx', 'rb').read(); magic, nf, ne, _ = struct.unpack_from('<4I', d); end = 16 + 12*nf + 32*ne
E = [struct.unpack_from('<II24s', d, 16 + 12*nf + 32*i) for i in range(ne)]; names = [e[2].split(b'\0')[0].decode() for e in E]; big = open(R + 'build/game/models.bin', 'rb'); num = {}; i = 0; raw = [None]*ne; bad = 0
for kind, L in (('room', open(R + 'build/all_rooms.txt').read().split()), ('char', open(R + 'build/all_objs.txt').read().split()), ('gumi', [f'gm{i:02d}' for i in range(9)]), ('npack', ['worldobj']), ('gumimenu', ['gumiobj'])):      # the order of pack.py
    for n in L:
        f = f'{R}build/conv/{kind}_{n}.ok'
        if not os.path.exists(f): continue
        ok = [eval(l)['name'] for l in open(f) if l.startswith('{')]
        if not ok: continue
        have = {}
        for j, s, nm, m, tim, at in models(K.read(FILE[kind] % n)): have[(f'{n}_{nm}{j if nm == "BOB" else ""}' if kind in ('room', 'gumi') else n + (f'_{j}' if j or kind in ('npack', 'gumimenu') else '')) + s] = (tim, at)
        for m in ok:
            assert names[i] == m[:23], (names[i], m); raw[i] = have.get(m); bad += raw[i] is None; i += 1
assert i == ne; g = collections.defaultdict(list)
for i, (at, size, _) in enumerate(E):
    big.seek(at*128); b = big.read(size); h = struct.unpack_from('<32I', b); t = np.frombuffer(b, '<u4', h[10]*6, h[11]).reshape(-1, 6); g[(h[10], t[:, [0, 1, 2, 3]].tobytes())].append(i)
out = []; groups = 0; unsure = 0
for v in g.values():
    v = [i for i in v if raw[i] and len(raw[i][0]) >= 64]; kinds = {(raw[i][1], bytes(raw[i][0])) for i in v}
    if len(kinds) < 2: continue
    groups += 1; done = {}
    for me in kinds:
        A, T = me; T = np.frombuffer(T, 'u1'); lo = (A + 15) & ~15; n = (A + len(T) - lo)//64; places = []
        mine = T[lo - A:lo - A + n*64].reshape(n, 64); flat = (mine == mine[:, :1]).all(1); score = np.zeros(n, int); need = []
        for ax, tx in kinds - {me}:
            tx = np.frombuffer(tx, 'u1'); other = np.zeros(n*64, 'u1'); valid = np.zeros(n*64, bool); a = max(lo, ax); e = min(lo + n*64, ax + len(tx))
            if e > a: other[a - lo:e - lo] = tx[a - ax:e - ax]; valid[a - lo:e - lo] = True
            need.append((mine != other.reshape(n, 64)).any(1) & valid.reshape(n, 64).all(1))
        left = [k for k in range(len(need)) if need[k].any()]; unsure += len(need) - len(left)
        for turn in range(2):      # every twin is told apart by two samples, if there are two
            todo = list(left)
            while todo and len(places) < MOST:
                s = sum(need[k].astype(int) for k in todo)*2 - flat; s[places] = -1; p = int(s.argmax())
                if s[p] <= 0: break
                places.append(p); todo = [k for k in todo if not need[k][p]]
        done[me] = [(lo + p*64, sample(mine[p].tobytes())) for p in places]
    for i in v: out += [(i, a, h) for a, h in done[(raw[i][1], bytes(raw[i][0]))]]
out.sort(); open(R + 'build/game/models.idx.new', 'wb').write(struct.pack('<4I', magic, nf, ne, len(out)) + d[16:end] + b''.join(struct.pack('<IiI', *x) for x in out)); os.rename(R + 'build/game/models.idx.new', R + 'build/game/models.idx')
print(f'{groups} groups of twins, {len({x[0] for x in out})} models with samples, {len(out)} samples, {unsure} pairs that cannot be told apart, {bad} models without a place')
