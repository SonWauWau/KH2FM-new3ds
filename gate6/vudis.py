"""the vector unit programs in recorded lists: vudis.py GFX... -> how often each instruction is used; -d ADDRESS lists one program"""
import sys, os, struct, collections; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gfx, vif
UP = {0x1C: 'MULq', 0x1D: 'MAXi', 0x1E: 'MULi', 0x1F: 'MINIi', 0x20: 'ADDq', 0x21: 'MADDq', 0x22: 'ADDi', 0x23: 'MADDi', 0x24: 'SUBq', 0x25: 'MSUBq', 0x26: 'SUBi', 0x27: 'MSUBi', 0x28: 'ADD', 0x29: 'MADD', 0x2A: 'MUL', 0x2B: 'MAX', 0x2C: 'SUB', 0x2D: 'MSUB', 0x2E: 'OPMSUB', 0x2F: 'MINI'}
for i, n in enumerate(('ADD', 'SUB', 'MADD', 'MSUB', 'MAX', 'MINI', 'MUL')):
    for k in range(4): UP[4 * i + k] = n + 'xyzw'[k]
US = {0x10: 'ITOF0', 0x11: 'ITOF4', 0x12: 'ITOF12', 0x13: 'ITOF15', 0x14: 'FTOI0', 0x15: 'FTOI4', 0x16: 'FTOI12', 0x17: 'FTOI15', 0x1C: 'MULAq', 0x1D: 'ABS', 0x1E: 'MULAi', 0x1F: 'CLIP', 0x20: 'ADDAq', 0x21: 'MADDAq', 0x22: 'ADDAi', 0x23: 'MADDAi', 0x24: 'SUBAq', 0x25: 'MSUBAq', 0x26: 'SUBAi', 0x27: 'MSUBAi', 0x28: 'ADDA', 0x29: 'MADDA', 0x2A: 'MULA', 0x2C: 'SUBA', 0x2D: 'MSUBA', 0x2E: 'OPMULA', 0x2F: 'NOP'}
for b, n in ((0, 'ADDA'), (4, 'SUBA'), (8, 'MADDA'), (12, 'MSUBA'), (0x18, 'MULA')):
    for k in range(4): US[b + k] = n + 'xyzw'[k]
LO = {0: 'LQ', 1: 'SQ', 4: 'ILW', 5: 'ISW', 8: 'IADDIU', 9: 'ISUBIU', 0x10: 'FCEQ', 0x11: 'FCSET', 0x12: 'FCAND', 0x13: 'FCOR', 0x14: 'FSEQ', 0x15: 'FSSET', 0x16: 'FSAND', 0x17: 'FSOR', 0x18: 'FMEQ', 0x1A: 'FMAND', 0x1B: 'FMOR', 0x1C: 'FCGET', 0x20: 'B', 0x21: 'BAL', 0x24: 'JR', 0x25: 'JALR', 0x28: 'IBEQ', 0x29: 'IBNE', 0x2C: 'IBLTZ', 0x2D: 'IBGTZ', 0x2E: 'IBLEZ', 0x2F: 'IBGEZ'}
L6 = {0x30: 'IADD', 0x31: 'ISUB', 0x32: 'IADDI', 0x34: 'IAND', 0x35: 'IOR'}
LS = {0x30: 'MOVE', 0x31: 'MR32', 0x34: 'LQI', 0x35: 'SQI', 0x36: 'LQD', 0x37: 'SQD', 0x38: 'DIV', 0x39: 'SQRT', 0x3A: 'RSQRT', 0x3B: 'WAITQ', 0x3C: 'MTIR', 0x3D: 'MFIR', 0x3E: 'ILWR', 0x3F: 'ISWR', 0x40: 'RNEXT', 0x41: 'RGET', 0x42: 'RINIT', 0x43: 'RXOR', 0x64: 'MFP', 0x68: 'XTOP', 0x69: 'XITOP', 0x6C: 'XGKICK', 0x70: 'ESADD', 0x71: 'ERSADD', 0x72: 'ELENG', 0x73: 'ERLENG', 0x74: 'EATANxy', 0x75: 'EATANxz', 0x76: 'ESUM', 0x78: 'ESQRT', 0x79: 'ERSQRT', 0x7A: 'ERCPR', 0x7B: 'WAITP', 0x7C: 'ESIN', 0x7D: 'EATAN', 0x7E: 'EEXP'}
def up(w): return UP.get(w & 63) if (w & 63) < 0x3C else US.get((w & 3) | (w >> 4 & 0x7C))
def lo(w): return LO.get(w >> 25) if w >> 25 != 0x40 else L6.get(w & 63) if (w & 63) < 0x3C else LS.get((w & 3) | (w >> 4 & 0x7C))
def text(pc, l, u):
    f = lambda x: ''.join(c for c, b in zip('xyzw', (24, 23, 22, 21)) if x >> b & 1); a = f'{up(u) or "?%x" % u}.{f(u)} d{u >> 6 & 31} s{u >> 11 & 31} t{u >> 16 & 31}' if up(u) != 'NOP' else 'NOP'; e = ('[I]' if u >> 31 else '') + ('[E]' if u >> 30 & 1 else '')
    if u >> 31: b = 'LOI %g' % struct.unpack('<f', struct.pack('<I', l))
    elif l == 0x8000033C: b = '-'
    else: n = lo(l); im = l & 0x7FF; im -= 2048 * (im >> 10); b = f'{n or "?%x" % l}.{f(l)} t{l >> 16 & 31} s{l >> 11 & 31} d{l >> 6 & 31} imm {im}' + (f' -> {pc + 1 + im:x}' if n and (n[0] == 'B' or n[:2] == 'IB') else '') + (f' u{(l >> 10 & 0x7800) | l & 0x7FF:x}' if n in ('IADDIU', 'ISUBIU') else '') + (f' i24 {l & 0xFFFFFF:x}' if n and n[:2] == 'FC' else '')
    return f'{pc:4x}{e:4} {a:34} {b}'
if __name__ == '__main__':
    P = {}; A = [a for a in sys.argv[1:] if not a.startswith('-')]; use = collections.Counter()
    for fn in A if '-d' not in sys.argv else A[:-1]:
        for t in gfx.load(fn):
            if t['ch'] != 1: continue
            for n, op, imm, num, d, at, dat in vif.commands(t):
                if n == 'MPG': P.setdefault(dat, {})[imm] = d; use[dat, imm, len(d) // 8] += 1
    if '-d' in sys.argv:
        for imm, d in P[int(A[-1], 16)].items():
            for i in range(0, len(d), 8): print(text(imm + i // 8, *struct.unpack_from('<II', d, i)))
    else:
        c = collections.Counter(); done = set()
        for a, v in P.items():
            for imm, d in v.items():
                if d in done: continue
                done.add(d)
                for i in range(0, len(d), 8): l, u = struct.unpack_from('<II', d, i); c[up(u) or '?u%x' % u] += 1; c['LOI' if u >> 31 else lo(l) or '?l%x' % l] += 1
        print(sorted((hex(a), hex(i), n, k) for (a, i, n), k in use.items())); print(sorted(c.items(), key=lambda x: -x[1]))
