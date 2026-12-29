"""texture pictures that change while playing. texa.py files NAME...: the TEXA blocks of a model; texa.py list GFX PICTURE: uploads in the list of the models that cover only a part"""
import sys, os, struct, collections; sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate3'), os.path.expanduser('~/kh2-3ds/gate6')]
def blocks(tim):
    """TEXA blocks: texture picture, bits, sprites, place in the picture, size, offsets of the tables and the pictures (all from the start of the block's data)"""
    mg, ncol, nt, ng, o1, t1, t2, po, pal = struct.unpack_from('<9i', tim); o = pal + ncol*4; out = []
    while o + 8 <= len(tim):
        tag, n = tim[o:o+4], struct.unpack_from('<I', tim, o + 4)[0]
        if tag == b'TEXA':
            h = struct.unpack_from('<12H4I', tim, o + 8); out.append(dict(at=o + 8, size=n, unk=h[0], tex=h[1], stride=h[2], bpp=h[3], base=h[4], top=h[5], anims=h[6], sprites=h[7], u=h[8], v=h[9], w=h[10], h=h[11], slots=h[12], table=h[13], image=h[14], default=h[15]))
        if tag == b'_KN5': break
        o += 8 + n if tag in (b'UVSC', b'TEXA', b'_DMY') else 4
    return out
if __name__ == '__main__':
    if sys.argv[1] == 'files':
        import kh2fs as K, pack6
        for n in sys.argv[2:]:
            f = f'map/jp/{n}.map' if n.startswith('tt') and len(n) == 4 else f'obj/{n}.mdlx'
            for nm, d, tim in pack6.models(K.bar(K.read(f))):
                for b in blocks(tim): print(n, nm, {k: v for k, v in b.items()})
    else:
        import gfx, vif
        for t in gfx.load(sys.argv[2]):
            if t['ch'] != 1 or t['picture'] != int(sys.argv[3]): continue
            reg = {}; c = collections.Counter(); order = []
            img = 0; left = 0; nr = 1; desc = 0; tot = 0
            for n, op, imm, num, d, at, dat in vif.commands(t):
                if n != 'DIRECT': continue
                o = 0
                while o + 16 <= len(d):
                    if img: k = min(img, (len(d) - o) // 16); e = order[-1]; order[-1] = e if e[7] else (*e[:7], '%x' % (dat + o)); img -= k; o += 16 * k; continue
                    x, y = struct.unpack_from('<QQ', d, o); o += 16
                    if left:
                        if desc >> (4 * ((tot - left) % nr)) & 15 == 14: reg[y & 0x7F] = x
                        left -= 1; continue
                    k = x & 0x7FFF; fl = x >> 58 & 3; nr = (x >> 60) or 16; desc = y
                    if fl >= 2: B = reg.get(0x50, 0); P = reg.get(0x51, 0); R = reg.get(0x52, 0); img = k; order.append(('%x' % (B >> 32 & 0x3FFF), B >> 48 & 63, '%x' % (B >> 56 & 63), P >> 32 & 0x7FF, P >> 48 & 0x7FF, R & 0xFFF, R >> 32, ''))
                    elif fl == 0: left = tot = k * nr
                    else: o += (k * nr + 1) // 2 * 16
            last = None
            for e in order:
                if e[3] or e[4] or '-a' in sys.argv: print('after', last, 'part', e)
                last = e
            print(len(order), 'uploads'); break
