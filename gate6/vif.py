"""Takes a list for the vector unit apart: yields (command, imm, num, data, address of the piece) in order. TTE: the tag's upper two words are commands, too"""
import struct
NAME = {0: 'NOP', 1: 'STCYCL', 2: 'OFFSET', 3: 'BASE', 4: 'ITOP', 5: 'STMOD', 6: 'MSKPATH3', 7: 'MARK', 0x10: 'FLUSHE', 0x11: 'FLUSH', 0x13: 'FLUSHA', 0x14: 'MSCAL', 0x15: 'MSCALF', 0x17: 'MSCNT', 0x20: 'STMASK', 0x30: 'STROW', 0x31: 'STCOL', 0x4a: 'MPG', 0x50: 'DIRECT', 0x51: 'DIRECTHL'}
W = {0: 32, 1: 16, 2: 8, 4: 64, 5: 32, 6: 16, 8: 96, 9: 48, 10: 24, 12: 128, 13: 64, 14: 32, 15: 16}
def commands(t):
    b = bytearray(); src = []      # (offset in b, address)
    for ad, tag, d in t['pieces']:
        if t['chcr'] & 0x40 and tag != (0, 0, 0, 0): src.append((len(b), 0xFFFFFFFF)); b += struct.pack('<II', tag[2], tag[3])
        if d: src.append((len(b), ad)); b += d
    b = bytes(b); o = 0; k = 0; cl = wl = 1; n = len(b)
    while o + 4 <= n:
        while k + 1 < len(src) and src[k + 1][0] <= o: k += 1
        at = src[k][1] + o - src[k][0] if src[k][1] != 0xFFFFFFFF else 0; imm, num, op = struct.unpack_from('<HBB', b, o); op &= 0x7F; o += 4; size = 0
        if op >= 0x60:
            c = num or 256; w = W[op & 15]; words = c if wl <= cl else cl * (c // wl) + min(c % wl, cl); size = (words * w // 8 + 3) & ~3
        elif op == 0x4a: size = (num or 256) * 8
        elif op in (0x50, 0x51): size = (imm or 65536) * 16
        elif op == 0x20: size = 4
        elif op in (0x30, 0x31): size = 16
        elif op == 1: cl, wl = imm & 255, imm >> 8
        elif op not in NAME: raise ValueError(f'VIF {op:x} at {o - 4:x} (address {at:x})')
        if op == 0x4a: pass
        j = k
        while j + 1 < len(src) and src[j + 1][0] <= o: j += 1
        dat = src[j][1] + o - src[j][0] if src[j][1] != 0xFFFFFFFF else 0
        yield ('UNPACK' if op >= 0x60 else NAME[op]), op, imm, num, b[o:o + size], at, dat; o += size
if __name__ == '__main__':
    import sys, collections, gfx
    T = [t for t in gfx.load(sys.argv[1]) if t['ch'] == 1][0]; c = collections.Counter(); by = collections.Counter(); ms = collections.Counter(); mp = []; unp = collections.Counter(); dl = collections.Counter()
    for n, op, imm, num, d, at, dat in commands(T):
        c[n] += 1; by[n] += len(d)
        if n in ('MSCAL', 'MSCALF'): ms[imm] += 1
        if n == 'MPG': mp.append((imm, num or 256, hex(dat)))
        if n == 'UNPACK': unp[(hex(op), imm >> 14, )] += 1
        if n.startswith('DIRECT'): dl[len(d)] += 1
    print(c); print(by); print('program starts', ms); print('programs', mp); print('unpack', unp); print('direct sizes', dl.most_common(20))
