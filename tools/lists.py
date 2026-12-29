"""Names of all rooms and all characters on the disc -> build/all_rooms.txt, build/all_objs.txt"""
import os, sys; R = os.path.expanduser('~/kh2-3ds/'); sys.path.insert(0, R + 'gate3'); import kh2fs as K
have = [n for n in {(K.h32(n), K.h16(n)): n for n in K.names()}.values() if (K.h32(n), K.h16(n)) in K.idx]; os.makedirs(R + 'build', exist_ok=True)
for f, a, b in (('rooms', 'map/jp/', '.map'), ('objs', 'obj/', '.mdlx')):
    L = sorted(n[len(a):-len(b)] for n in have if n.startswith(a) and n.endswith(b)); open(R + 'build/all_%s.txt' % f, 'w').write('\n'.join(L) + '\n'); print(f, len(L))
