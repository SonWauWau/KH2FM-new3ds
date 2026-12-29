"""Compares the memory of the emulator with ours. cmp.py PICTURE [PICTURE_OF_OURS]: build/play/data/ram_N against build/gate4/ram_N, by what the memory is used for"""
import sys, os, array
R = os.path.expanduser('~/kh2-3ds/'); p = sys.argv[1]; q = sys.argv[2] if len(sys.argv) > 2 else p
a = array.array('I', open(R + f'build/play/data/ram_{p}', 'rb').read()); b = array.array('I', open(R + f'build/gate4/ram_{q}', 'rb').read())
parts = [('kernel, not used by us', 0, 0x100000), ('program code', 0x100000, 0x31a000), ('data of the program', 0x31a000, 0x37a000), ('variables', 0x37a000, 0x1e4c868), ('after the program', 0x1e4c868, 0x1f18000), ('overlay', 0x1f18000, 0x1f90000), ('top', 0x1f90000, 0x2000000)]
for n, s, e in parts:
    d = [i for i in range(s // 4, e // 4) if a[i] != b[i]]; u = sum(1 for i in range(s // 4, e // 4) if a[i] or b[i]); r = []
    for i in d:
        if r and i - r[-1][1] <= 64: r[-1][1] = i; r[-1][2] += 1
        else: r.append([i, i, 1])
    r.sort(key=lambda x: -x[2]); print(f'{n:24} in use {u:8} words, different {len(d):7} ({100 * len(d) / max(u, 1):.2f} %) in {len(r)} places; largest:', ' '.join(f'{x * 4:x}-{y * 4 + 3:x}:{c}' for x, y, c in r[:9]))
