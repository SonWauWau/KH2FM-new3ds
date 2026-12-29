"""the main list of a recorded picture in order, from the first draw into frame buffer 140 on (shadows). seq.py GFX PICTURE [SKIP COUNT]"""
import sys, os, struct; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gfx, vif, gs2d
t = [t for t in gfx.load(sys.argv[1]) if t['ch'] == 1 and t['picture'] == int(sys.argv[2])][0]; G = gs2d.GS(); on = False; sk = int(sys.argv[3]) if len(sys.argv) > 3 else 0; cn = int(sys.argv[4]) if len(sys.argv) > 4 else 200; k = 0; frm = int(os.environ.get('FRAME', '140'), 16); last = None
for n, op, imm, num, d, at, dat in vif.commands(t):
    s = None
    if n.startswith('DIRECT'):
        G.out = []; b = dict(G.r); G.feed(d); G.flush(); ch = {f'{r:x}={v:x}' for r, v in G.r.items() if b.get(r) != v and r in (0, 1, 6, 0x42, 0x47, 0x4c, 0x4e, 0x18, 0x40, 0x14, 8, 0x3d)}; s = f'DIRECT {len(d) // 16} qw: ' + ' '.join(sorted(ch)) + ''.join('\n     ' + x for x in G.out)
        if G.r.get(0x4C, 0) & 0x1FF == frm: on = True
    elif n == 'UNPACK':
        a = imm & 0x3FF; f = {0x6C: '<4f', 0x6D: '<4h', 0x6E: '<4b', 0x65: '<2h', 0x6E: '<4B', 0x62: '<b'}.get(op & 0x6F); v = ''
        if op & 0x6F == 0x6C and num <= 16:
            v = ' | '.join(' '.join(f'{x:.5g}' if 1e-6 < abs(x) < 1e9 or x == 0 else hex(struct.unpack('<I', struct.pack('<f', x))[0]) if x == x else 'nan' for x in struct.unpack_from('<4f', d, 16 * i)) for i in range(min(num, len(d) // 16)))
        s = f'UNPACK {op:x} at {a:x}{" top" if imm & 0x8000 else ""} num {num} data {dat:x}: {v}'
    elif n in ('MSCAL', 'MSCNT', 'MSCALF', 'BASE', 'OFFSET', 'ITOP', 'MPG', 'STMOD', 'STMASK', 'STROW', 'STCOL'): s = f'{n} {imm:x} num {num}' + (' ' + d[:16].hex() if n in ('STMASK', 'STROW', 'STCOL') else '') + (f' data {dat:x}' if n == 'MPG' else '')
    if on and s:
        k += 1
        if k > sk + cn: break
        if k > sk: print(s[:700])
