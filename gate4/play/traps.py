"""Where the emulator must stop so that my test can play the part of library code, the kernel and calls through a register, as it does for PS2Recomp's text (func.cpp).
Reads build/mass (made by tools/mass_test.py for the main program or, MOD=ovl_shop, an overlay) and the game's program; writes build/play/traps.txt"""
import os, re, glob, struct
R = os.path.expanduser('~/kh2-3ds/'); elf = open(R + 'assets/SLPM_666.75', 'rb').read(); MOD = os.environ.get('MOD', 'main'); ovl = open(R + f'assets/ovl/{MOD}.x', 'rb').read() if MOD != 'main' else b''
word = lambda a: struct.unpack_from('<I', elf, a - 0x100000 + 0x1000)[0] if a < 0x1F18000 else struct.unpack_from('<I', ovl, a - 0x1F18000)[0]
every = sorted(int(p.rsplit('_0x', 1)[1][:-4], 16) for m in {'main', MOD} for p in glob.glob(R + f'generated/{m}/*_0x*.cpp') if 'gap_00367080' not in p)
use = [int(x, 16) for x in re.findall(r'^\{0x([0-9a-f]+),', open(R + 'build/mass/table.cpp').read(), re.M)]; inuse = set(use); out = []; lib = {}
for p in glob.glob(R + 'build/mass/o*.cpp'):
    for a, b in re.findall(r'^void \w+_0x([0-9a-f]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime ?\* ?runtime\) \{(.*?)(?=^void \w+_0x|\Z)', open(p).read(), re.M | re.S):
        n = re.findall(r'mass_library\(ctx, "([^"]+)"', b)
        if n: assert len(set(n)) == 1, (a, n); lib[int(a, 16)] = n[0]
def writes(w):      # the register an instruction in a delay slot may set
    op = w >> 26; return {w >> 11 & 31} if op in (0, 28) else {w >> 16 & 31} if op >= 8 else set()
nxt = {a: min(b, a + 0x8000) for a, b in zip(every, every[1:] + [every[-1] + 4])}; odd = 0
for a in use:
    if a in lib: out.append(f'L {a:x} {lib[a]}'); continue
    for p in range(a, nxt[a], 4):
        w = word(p); op = w >> 26; rs = w >> 21 & 31
        if op in (2, 3):
            t = (w & 0x3FFFFFF) << 2
            if t not in inuse and (op == 3 or not a <= t < nxt[a]): out.append(f'{"J" if op == 3 else "T"} {p:x} {t:x}')
        elif w & 0xFC1FFFFF == 8 and rs != 31 or w & 0xFC1FFFFF == 0xF809:
            if rs in writes(word(p + 4)): odd += 1; continue
            out.append(f'{"R" if w & 63 == 8 else "C"} {p:x} {rs} {a:x} {nxt[a]:x}')
        elif w & 0xFC00003F == 12: out.append(f'S {p:x}')
        elif w & 0xFC00003F == 9: odd += 1
open(R + 'build/play/traps.txt', 'w').write('\n'.join(out) + '\n'); print(len(use), 'functions,', len(lib), 'library,', len(out), 'places,', odd, 'left as they are')
