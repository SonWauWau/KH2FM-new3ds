#!/usr/bin/env python3
"""All converted models (gate6/pack7.py -> build/gate6w/*.k6, results in build/conv) into two files: build/game/models.idx, build/game/models.bin (read by gate7/store.h).
usage: pack.py      (game files: never share the result)"""
import os, sys, glob, struct
R = os.path.expanduser('~/kh2-3ds/'); sys.path.insert(0, R + 'gate3'); import kh2fs as K; sys.path.insert(0, R + 'gate6'); from pack7 import FILE, models
O = R + 'build/game/'; os.makedirs(O, exist_ok=True); img = K.root['KH2.IMG'][0]//2048; files = []; entries = []; at = 0; none = 0
def lsn(n): return img + K.idx[K.h32(n), K.h16(n)][1]
with open(O + 'models.bin.new', 'wb') as o:
    for kind, L in (('room', open(R + 'build/all_rooms.txt').read().split()), ('char', open(R + 'build/all_objs.txt').read().split()), ('gumi', [f'gm{i:02d}' for i in range(9)]), ('npack', ['worldobj']), ('gumimenu', ['gumiobj'])):
        for n in L:
            f = f'{R}build/conv/{kind}_{n}.ok'
            if not os.path.exists(f): print('not converted:', n); continue
            names = [eval(l)['name'] for l in open(f) if l.startswith('{')]
            if not names: none += 1; continue
            files.append((lsn(FILE[kind] % n), len(entries), len(names)))
            have = {}
            for j, s, nm, _, tim, a in models(K.read(FILE[kind] % n)): have[(f'{n}_{nm}{j if nm == "BOB" else ""}' if kind in ('room', 'gumi') else n + (f'_{j}' if j or kind in ('npack', 'gumimenu') else '')) + s] = a if len(tim) >= 4 else 0; assert len(tim) < 4 or tim[:4] == bytes(4), (n, nm, tim[:4])      # where the textures are, counted from the model (lists.h: paper); the game marks them there when it takes the colours out
            for m in names: b = open(f'{R}build/gate6w/{m}.k6', 'rb').read(); b = b[:120] + struct.pack('<I', have[m]) + b[124:]; b += bytes(-len(b) % 128); entries.append((at//128, len(b), m[:23].encode())); o.write(b); at += len(b)
os.rename(O + 'models.bin.new', O + 'models.bin'); files.sort(); assert len({f[0] for f in files}) == len(files)
open(O + 'models.idx', 'wb').write(struct.pack('<4I', 0x31304D4B, len(files), len(entries), 0) + b''.join(struct.pack('<III', *f) for f in files) + b''.join(struct.pack('<II24s', *e) for e in entries))
print(f'{len(files)} files with models, {none} without, {len(entries)} models, {at/1e6:.0f} MB, largest {max(e[1] for e in entries)/1e6:.1f} MB')
os.system(sys.executable + ' ' + R + 'gate7/twins.py')      # samples for models with the same pieces
