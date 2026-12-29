"""The five parts of the game's program that are loaded when needed (title, shop, movies, Gummi ship), unpacked from the disc -> assets/ovl, and checked"""
import os, sys, struct, hashlib
R = os.path.expanduser('~/kh2-3ds/'); sys.path.insert(0, R + 'gate3'); import kh2fs as K
WANT = {'gumibattle': 'd89e29ffa5f02d033df31d6f0e467cbdb428fb01cfb17077aee311ce05dddb49', 'gumimenu': '1345947e5dade3ad94677f1a66d30a4463695297903a39d0ef928d8cdecee0a9', 'movie': '55ac8b8d99e704fd2f0017d805fcb92474ee44f49edd2156c5cc39df7612380c', 'shop': '55559ae6ad393fe3727e6015306c1c47b49787dc1a6394c40530ce27b0a57de7', 'title': '27c862b1342d4c8a166fbce5a176b998c35273aa6bea7d8b3336c30000fa4212'}
b = K.rd(*K.root['OVL.IDX']); at = K.root['OVL.IMG'][0]; T = {(h, c): (n, o, z) for h, c, n, o, z in (struct.unpack_from('<IHHII', b, 4 + 16*k) for k in range(struct.unpack_from('<I', b)[0]))}; os.makedirs(R + 'assets/ovl', exist_ok=True)
for m, want in WANT.items():
    f = f'ovl_{m}.x'; n, o, z = T[K.h32(f), K.h16(f)]; d = bytes(K.decompress(K.rd(at + o*2048, ((n & 0x3fff) + 1)*2048))) if n & 0x4000 else K.rd(at + o*2048, z)
    if hashlib.sha256(d).hexdigest() != want: sys.exit(f'{f} is not the one of Final Mix')
    open(R + 'assets/ovl/' + f, 'wb').write(d); print(f, len(d))
