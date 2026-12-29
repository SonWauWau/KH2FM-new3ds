"""the extra lists (effects) of a recorded picture, step by step: extra.py GFX PICTURE [HOW MANY]"""
import sys, os, struct; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gfx, vif, gs2d
G = gs2d.GS(); P = int(sys.argv[2]); n0 = 0; mx = int(sys.argv[3]) if len(sys.argv) > 3 else 4; first = True
def fl(d, i): return ' '.join(f'{x:.5g}' if x == 0 or 1e-5 < abs(x) < 1e9 else hex(struct.unpack('<I', struct.pack('<f', x))[0]) if x == x else 'nan' for x in struct.unpack_from('<4f', d, 16 * i))
for t in gfx.load(sys.argv[1]):
    if t['picture'] != P: continue
    if t['ch'] == 2:
        for p in t['pieces']: G.feed(p[2])
        G.flush(); 
        if not first: [print('  2:', x[:260]) for x in G.out]
        G.out = []; continue
    if first: first = False; continue
    n0 += 1
    if n0 > mx: break
    print(f"== list {t['tadr']:x}: " + ', '.join(f'{len(p[2])} at {p[0]:x}' for p in t['pieces']))
    for n, op, imm, num, d, at, dat in vif.commands(t):
        if n == 'NOP': continue
        if n == 'UNPACK':
            print(f'  UNPACK {op:x} at {imm & 0x3FF:x}{" top" if imm & 0x8000 else ""}{" u" if imm & 0x4000 else ""} num {num or 256} data {dat:x}'); k = num or 256
            for i in range(min(k, 12)):
                if op & 0x6F == 0x6C: print('      ', fl(d, i))
                elif op & 0x6F == 0x6D: print('      ', *struct.unpack_from('<4h', d, 8 * i))
                elif op & 0x6F == 0x6E: print('      ', *struct.unpack_from('<4B', d, 4 * i))
        elif n.startswith('DIRECT'): G.out = []; G.feed(d); G.flush(); print(f'  DIRECT {len(d) // 16}: ' + ' '.join(f'{r:x}={v:x}' for r, v in sorted(G.r.items()) if r in (6, 0x42, 0x47, 0x4c, 0x4e, 0x14, 8))); [print('     ', x[:250]) for x in G.out]
        else: print(f'  {n} {imm:x} num {num}' + (f' data {dat:x} {len(d)} bytes' if d else ''))
