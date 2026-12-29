#!/usr/bin/env python3
"""What the steering app needs, into build/walk/romfs: every file of the disc that an explorer play (build/steer/*.sec) or the way there touched before the story leaves for the next district (tt13), whole files, the program, the script of the way, and the converted models of all figures and rooms in there (gate6/pack7.py).
usage: pack.py   (game files: never share the result or an app made with it)"""
import os, sys, struct, glob, bisect, shutil, collections, subprocess
R = os.path.expanduser('~/kh2-3ds/'); sys.path.insert(0, R + 'gate3'); import kh2fs as K
O = R + 'build/walk/romfs/'; shutil.rmtree(O, ignore_errors=True); os.makedirs(O + 'ovl'); os.makedirs(O + 'm')
img = K.root['KH2.IMG'][0] // 2048; F = []; name = {}
for n in K.names(): name[K.h32(n), K.h16(n)] = n
for k, (bd, off, ln) in K.idx.items(): F.append((img + off, max((bd & 0x3fff) + 1, (ln + 2047) // 2048 if not bd & 0x4000 else 0), name.get(k, '?%08x' % k[0])))
F.sort(); st = [f[0] for f in F]
def find(s):
    i = bisect.bisect_right(st, s) - 1; return F[i] if i >= 0 and s < F[i][0] + F[i][1] else None
STOP = {'map/jp/tt13.map', 'ard/tt13.ard'}; s = set(); files = {}; new = collections.OrderedDict(); logs = sorted(glob.glob(R + 'build/steer/[0-9]*.sec')); loose = 0
for fn in logs:
    cut = False
    for l in open(fn):
        v = l.split()
        if len(v) != 3: continue
        a, n, p = map(int, v)
        for x in (a, a + n - 1):
            f = find(x)
            if f and f[2] in STOP: cut = True
        if cut: break
        for x in range(a, a + n):
            if x in s: continue
            f = find(x)
            if f: files[f[2]] = f; s.update(range(f[0], f[0] + f[1])); new.setdefault(os.path.basename(fn), []).append(f[2])
            else: s.add(x); loose += 1
print(len(logs), 'plays,', len(files), 'files; new files by play:', {k: len(v) for k, v in new.items()}); print('found late:', [(k, v[:6]) for k, v in list(new.items())[1:]][-6:])
s = sorted(s); ext = []
for x in s:
    if ext and ext[-1][0] + ext[-1][1] == x: ext[-1][1] += 1
    else: ext.append([x, 1])
off = (4 + 12 * len(ext) + 2047) // 2048
with open(K.ISO, 'rb') as d, open(O + 'disc.bin', 'wb') as o:
    head = struct.pack('<I', len(ext)); at = off
    for a, n in ext: head += struct.pack('<III', a, n, at); at += n
    o.write(head.ljust(off * 2048, b'\0'))
    for a, n in ext: d.seek(a * 2048); o.write(d.read(n * 2048).ljust(n * 2048, b'\0'))
shutil.copy(R + 'assets/SLPM_666.75', O + 'SLPM_666.75')
for m in ('title', 'shop', 'movie', 'gumibattle', 'gumimenu'): open(O + f'ovl/ovl_{m}.x', 'wb').write(open(R + f'assets/ovl/ovl_{m}.x', 'rb').read(64))
open(O + 'keys.txt', 'w').write(''.join(' '.join(l.split()) + '\n' for l in open(R + 'gate4/steer.keys') if len(l.split()) == 5)); open(O + 'warp.txt', 'w').write('')
G = R + 'build/gate6w/'; os.makedirs(G, exist_ok=True); objs = sorted(f[4:-5] for f in files if f.startswith('obj/') and f.endswith('.mdlx')); rooms = sorted(f[7:-4] for f in files if f.startswith('map/jp/') and len(f) == 15 and f[7:9] == 'tt'); rooms = [r for r in rooms if r not in ('tt01', 'tt02')]; objs = [o for o in objs if 'PAJAMAS' not in o]      # only on the way there, which is not drawn
src = max(os.path.getmtime(R + x) for x in ('gate6/pack7.py', 'gate6/pack6.py', 'gate6/texa.py', 'gate3/kh2tex.py', 'gate3/kh2geo.py', 'gate3/conv.py'))
done = {l.split()[0]: l.split()[1:] for l in open(G + 'done.txt')} if os.path.exists(G + 'done.txt') and os.path.getmtime(G + 'done.txt') > src else {}      # file -> its models
for kind, L in (('room', rooms), ('char', objs)):
    for n in L:
        if n in done: continue
        r = subprocess.run([sys.executable, R + 'gate6/pack7.py', kind, n], capture_output=True, text=True); done[n] = [eval(l)['name'] for l in r.stdout.splitlines() if l.startswith('{')]
        if r.returncode: print('NOT CONVERTED', n, r.stderr.strip().splitlines()[-1][:160]); done[n] = []
open(G + 'done.txt', 'w').write(''.join(' '.join([n] + v) + '\n' for n, v in done.items())); names = [m for n in rooms + objs for m in done[n]]; open(G + 'models.txt', 'w').write('\n'.join(names) + '\n')
for n in ['models.txt'] + [m + '.k6' for m in names]: shutil.copy(G + n, O + 'm/' + n)
print(len(names), 'models,', sum(os.path.getsize(G + m + '.k6') for m in names) >> 10, 'KB; rooms', rooms)
open(R + 'build/walk/files.txt', 'w').write('\n'.join(f'{f[0]} {f[1]} {f[2]}' for f in sorted(files.values())) + '\n')
print(f'{len(s) * 2048 / 1e6:.1f} MB of the disc in {len(ext)} pieces ({loose} sectors outside of the big file)')
