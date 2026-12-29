#!/usr/bin/env python3
"""What the app of Gate 5 needs, into build/gate5/romfs: the disc's sectors that a run on the PC read, the program, the heads of the overlays, the button script, and the PC's results to compare with.
usage: pack.py KEYS LAST_PICTURE "PICTURES TO COMPARE" [WARP FILE] (game files: never share the result or an app made with it)"""
import os, sys, struct, subprocess, shutil
R = os.path.expanduser('~/kh2-3ds/'); O = R + (os.environ.get('ROMFS') or 'build/gate5/romfs') + '/'; keys, last, points = sys.argv[1:4]; warp = open(sys.argv[4]).read().strip() if len(sys.argv) > 4 else ''; shutil.rmtree(O, ignore_errors=True); os.makedirs(O + 'ovl')
ISO = os.path.expanduser('~/KDH2 new 3ds port/KH2FM_clean.iso.iso'); card = R + 'build/gate5/card'; shutil.rmtree(card, ignore_errors=True); os.makedirs(card)
env = dict(os.environ, KEYS=keys, SECTORS=R + 'build/gate5/sectors.txt', HASH=points, PLACES=O + 'places.bin', CARD=card, STAT='1', WARP=warp)
with open(R + 'build/gate5/pc.txt', 'w') as o: r = subprocess.run([R + 'build/gate4fast/kh2pc', '-n', last], env=env, cwd=R, stdout=o, stderr=subprocess.STDOUT)
t = open(R + 'build/gate5/pc.txt').read(); assert 'end of this run' in t, t[-600:]
os.replace(R + 'build/gate4/hash.bin', O + 'hash.bin'); s = set()
for l in open(R + 'build/gate5/sectors.txt'): a, n, _ = map(int, l.split()); s.update(range(a, a + n))
s = sorted(s); ext = []
for x in s:
    if ext and ext[-1][0] + ext[-1][1] == x: ext[-1][1] += 1
    else: ext.append([x, 1])
off = (4 + 12 * len(ext) + 2047) // 2048
with open(ISO, 'rb') as d, open(O + 'disc.bin', 'wb') as o:
    head = struct.pack('<I', len(ext)); at = off
    for a, n in ext: head += struct.pack('<III', a, n, at); at += n
    o.write(head.ljust(off * 2048, b'\0'))
    for a, n in ext: d.seek(a * 2048); b = d.read(n * 2048); o.write(b.ljust(n * 2048, b'\0'))
shutil.copy(R + 'assets/SLPM_666.75', O + 'SLPM_666.75')
for m in ('title', 'shop', 'movie', 'gumibattle', 'gumimenu'): open(O + f'ovl/ovl_{m}.x', 'wb').write(open(R + f'assets/ovl/ovl_{m}.x', 'rb').read(64))
open(O + 'keys.txt', 'w').write(''.join(' '.join(l.split()) + '\n' for l in open(keys) if len(l.split()) == 5)); open(O + 'last.txt', 'w').write(last); open(O + 'warp.txt', 'w').write(warp)
print(f'{len(s) * 2048 / 1e6:.1f} MB of the disc in {len(ext)} pieces, {os.path.getsize(O + "hash.bin") // 32772} pictures to compare, {os.path.getsize(O + "places.bin") // 16} places')
