#!/usr/bin/env python3
"""Plays a walk of the 3DS again on the PC and compares: the lists of the models and everything of the general layer (windows, letters, effects; one number over all of it, every 128 pictures) and the memory at the end.
usage: check.py FOLDER [REC]    (FOLDER has play.bin and, from the emulator, steps.bin; REC: the recording that steered instead of the controller)"""
import sys, os, struct, subprocess, tempfile, shutil, numpy as np
R = os.path.expanduser('~/kh2-3ds/'); D = sys.argv[1] + '/'; b = np.fromfile(D + 'play.bin', '<u4'); assert b[0] == 0x4B4C4157 and b[1] == 2; end, ni, nc, steps, chain, full = (int(x) for x in b[2:8]); o = 8
I = b[o:o + 2 * ni].reshape(-1, 2); o += 2 * ni; C = b[o:o + 2 * nc].reshape(-1, 2); o += 2 * nc; H = b[o:o + 8192]
st = lambda k, n: 255 if k == n else 0 if k == -n else 128 + int(k * 127 / n)      # as in walk.cpp: C cuts towards zero
rec = D + 'walk.rec'
if len(sys.argv) > 2: shutil.copy(sys.argv[2], rec)
else:
    with open(rec, 'wb') as f:
        for fr, w in I: w = int(w); s = w >> 16; f.write(struct.pack('<IHBBBBH', int(fr), w & 0xFFFF, st((s >> 10 & 7) - 3, 3), st(3 - (s >> 13 & 7), 3), st((s & 31) - 15, 15), st(15 - (s >> 5 & 31), 15), 0))
last = end or int(C[-1][0]) + 256; card = tempfile.mkdtemp(dir=R + 'build/steer'); hb = R + 'build/gate4/hash.bin'
if os.path.exists(hb): os.remove(hb)
env = dict(os.environ, SUN=D + 'sun.bin', MODELS='gate6w', KEYS='gate4/steer.keys', REPLAY=rec, LIVE=f'18400 {last - 1}', LISTS=D + 'pc.lists', FLATS=D + 'pc.flats', HASH=str(end), DUMP=' '.join(map(str, [*range(18500, end, 500), end])), CARD=card); r = subprocess.run([R + 'build/gate4fast/kh2pc', '-n', str(last + 20)], env=env, cwd=R, capture_output=True, text=True); shutil.rmtree(card)
L = np.fromfile(D + 'pc.lists', '<u4').reshape(-1, 3); F = np.fromfile(D + 'pc.flats', '<u4').reshape(-1, 4); a = {int(p): int(n) for p, n, _ in L}; q = {int(p): int(n) for p, n, _, _ in F}; L = np.array([(p, a.get(p, 0), q.get(p, 2166136261)) for p in sorted(set(a) | set(q))], '<u4')
print('\n'.join(l[:200] for l in r.stdout.split('\n') if l.startswith(('LIVE:', 'FLATS'))) if 'LIVE:' in r.stdout else r.stdout[-300:]); bad = 0
print(f'walk: {ni} inputs{" (TOO LONG, not all written down)" if full else ""}, end in picture {end}, {steps} steps = {steps / 30:.0f} s, places in the PC\'s list: {len(L)}')
if os.path.exists(D + 'steps.bin'):
    S = np.fromfile(D + 'steps.bin', '<u4').reshape(-1, 4); n = min(len(S), len(L)); d = np.nonzero((S[:n, :3] != L[:n, :3]).any(1))[0]; m = int((S[:n, 1] != L[:n, 1]).sum()); print(f'single pictures: {n - len(d)} of {n} the same (models {n - m}, windows and effects {n - int((S[:n, 2] != L[:n, 2]).sum())})' + (f', first other one in picture {S[d[0], 0]} / {L[d[0], 0]}' if len(d) else '')); bad += len(d) > 0 or n < steps - 2 and n < 54000
c = 2166136261; k = 0; ok = 0; first = None
for i in range(min(steps, len(L))):
    c = (((c ^ int(L[i, 1])) * 16777619 & 0xffffffff) ^ int(L[i, 2])) * 16777619 & 0xffffffff
    if (i + 1) % 128 == 0 and k < nc:
        same = int(C[k][0]) == int(L[i, 0]) and int(C[k][1]) == c; ok += same
        if not same and first is None: first = int(C[k][0])
        k += 1
print(f'numbers over all lists: {ok} of {nc} the same' + (f', first other one at picture {first}' if first else '') + f'; at the end {"the same" if c == chain and len(L) >= steps else "NOT THE SAME"}'); bad += ok < nc or c != chain or len(L) < steps
if end:      # 0x2b6708 keeps arguments that nobody set in its caller's stack: whatever the console had in its registers. Its mark: "bar" 12 bytes before the two words
    h = np.fromfile(hb, '<u4'); assert h[0] == end; df = np.nonzero(h[1:8193] != H)[0]; rf = R + f'build/gate4/ram_{end}'; ram = np.fromfile(rf, '<u4'); os.remove(rf); mark = lambda m: [int(i) * 4 + 12 + k for i in np.nonzero(m[0x380000//4:0x3A0000//4] == 0x726162)[0] for k in (0, 4)]; words = {0x380000 + a for a in mark(ram)}; late = 0
    for q in range(18500, end, 500):      # the mark can be written over later while the two words stay: they count if the PC still has the same there as when the mark was seen
        qf = R + f'build/gate4/ram_{q}'; m = np.fromfile(qf, '<u4', 0x3A0000//4); os.remove(qf); new = {0x380000 + a for a in mark(m) if m[(0x380000 + a)//4] == ram[(0x380000 + a)//4]} - words; late += len(new); words |= new
    pages = {w >> 12 for w in words}
    left = [hex(int(x) * 4096) for x in df if int(x) not in pages]; print('memory at the end:', len(df), 'of 8192 parts differ', [hex(int(x) * 4096) for x in df[:12]], '-> not explained:', len(left), left[:6]); bad += len(left) > 0
    if os.path.exists(D + 'ram_end.bin'): e = np.fromfile(D + 'ram_end.bin', '<u4'); d = [int(i) * 4 for i in np.nonzero(e != ram)[0]]; n = [hex(a) for a in d if a not in words]; print(f'word by word: {len(d)} of 8388608 differ, not explained: {len(n)} {n[:6]}'); bad += len(n) > 0
print('THE SAME GAME AS ON THE PC' if not bad else 'NOT THE SAME'); sys.exit(bool(bad))
