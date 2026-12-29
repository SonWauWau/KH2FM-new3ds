"""KH2 textures: puts every upload into a model of the PS2's graphics memory and reads the picture back the way its GPU would."""
import struct, zlib, numpy as np
B32 = np.array([0,1,4,5,16,17,20,21,2,3,6,7,18,19,22,23,8,9,12,13,24,25,28,29,10,11,14,15,26,27,30,31]).reshape(4, 8)
C32 = np.array([0,1,4,5,8,9,12,13,2,3,6,7,10,11,14,15]).reshape(2, 8)
B4 = np.array([0,2,8,10,1,3,9,11,4,6,12,14,5,7,13,15,16,18,24,26,17,19,25,27,20,22,28,30,21,23,29,31]).reshape(8, 4)
c80 = np.array([0,4,16,20,32,36,48,52,2,6,18,22,34,38,50,54,8,12,24,28,40,44,56,60,10,14,26,30,42,46,58,62,33,37,49,53,1,5,17,21,35,39,51,55,3,7,19,23,41,45,57,61,9,13,25,29,43,47,59,63,11,15,27,31]).reshape(4, 16)
c81 = np.concatenate([np.roll(c80[k:k+1], 0, 1) for k in range(4)])
c81 = np.stack([np.where(c80[r] & 1, c80[r], c80[r]) for r in range(4)]); c81 = np.array([32,36,48,52,0,4,16,20,34,38,50,54,2,6,18,22,40,44,56,60,8,12,24,28,42,46,58,62,10,14,26,30,1,5,17,21,33,37,49,53,3,7,19,23,35,39,51,55,9,13,25,29,41,45,57,61,11,15,27,31,43,47,59,63]).reshape(4, 16)
_a = np.array([0,32,128,160,256,288,384,416]); _r0 = np.concatenate([_a, _a+8, _a+16, _a+24]); _r2 = np.concatenate([np.roll(_a, 4)+4+k for k in (0, 8, 16, 24)])
C40 = np.stack([_r0, _r0+64, _r2, _r2+64]); _s0 = np.concatenate([np.roll(_a, 4)+k for k in (0, 8, 16, 24)]); _s2 = np.concatenate([_a+4+k for k in (0, 8, 16, 24)]); C41 = np.stack([_s0, _s0+64, _s2, _s2+64])
def adr32(bp, bw, x, y): return bp*64 + ((y//32)*bw + x//64)*2048 + B32[y%32//8, x%64//8]*64 + (y%8//2)*16 + C32[y%2, x%8]
def adr8(bp, bw, x, y): n = y%16//4; return bp*256 + ((y//64)*(bw//2) + x//128)*8192 + B32[y%64//16, x%128//16]*256 + n*64 + np.where(n & 1, c81[y%4, x%16], c80[y%4, x%16])
def adr4(bp, bw, x, y): n = y%16//4; return (bp*256 + ((y//128)*(bw//2) + x//128)*8192 + B4[y%128//16, x%128//32]*256 + n*64)*2 + np.where(n & 1, C41[y%4, x%32], C40[y%4, x%32])//4
def bits(v, p, n): return v >> p & ((1 << n) - 1)
def clut_at(i, cbp, csa): return (i & 7) + (i & 8)*8 + (i & 16)//2 + (i & ~31)*4 + (cbp & 7)*4 + (cbp & 8)*128 + (cbp & 16)*2 + (cbp & ~31)*64 + (csa & 1)*8 + (csa & 14)*64
def textures(b, patch=None, raw=False):      # patch: (texture picture, u, v, w, h, bytes): 8 bit points copied over it, as the game does it with eyes and mouths; raw: alpha as on the PS2 (0x80 = 1)
    """list of dict(img=RGBA array (alpha 255 = the PS2's 0x80), wrap modes, region)"""
    mg, ncol, nt, ng, o1, t1, t2, po, pal = struct.unpack_from('<9i', b)
    if mg == -1: return [], {}
    def trans(o): q = struct.unpack_from('<4Q', b, o + 32)[0:1] + (struct.unpack_from('<Q', b, o + 48)[0], struct.unpack_from('<Q', b, o + 64)[0]); return dict(dbp=bits(q[0], 32, 14), dbw=bits(q[0], 48, 6), psm=bits(q[0], 56, 6), x=bits(q[1], 32, 11), y=bits(q[1], 48, 11), w=bits(q[2], 0, 12), h=bits(q[2], 32, 12), off=struct.unpack_from('<i', b, o + 0x74)[0])
    cl = trans(t1); up = [trans(t1 + 0x90*(1 + k)) for k in range(nt)]; pl = np.frombuffer(b, 'u1', ncol*4, pal).reshape(-1, 4); out = []; cache = {}
    for g in range(ng):
        r = struct.unpack_from('<20Q', b, t2 + 0xa0*g); tx, cp = r[14], r[16]; u = up[b[o1 + g]]; psm = bits(tx, 20, 6); W, H = 1 << bits(tx, 26, 4), 1 << bits(tx, 30, 4); k = (b[o1 + g], psm, W, H, bits(tx, 0, 14), bits(tx, 14, 6))
        if k not in cache:
            mem = np.zeros(4 << 20, 'u1'); yy, xx = np.mgrid[0:u['h'], 0:u['w']]; n = u['w']*u['h']
            if u['psm'] == 0: m32 = mem.view('<u4'); src = np.frombuffer(b, '<u4', n, u['off']); m32[(adr32(u['dbp'], u['dbw'], xx + u['x'], yy + u['y']) & 0xfffff).ravel()] = src
            elif u['psm'] == 0x13: mem[(adr8(u['dbp'], u['dbw'], xx + u['x'], yy + u['y']) & 0x3fffff).ravel()] = np.frombuffer(b, 'u1', n, u['off'])
            elif u['psm'] == 0x14:
                s = np.frombuffer(b, 'u1', n//2, u['off']); s = np.stack([s & 15, s >> 4], 1).ravel(); a = (adr4(u['dbp'], u['dbw'], xx + u['x'], yy + u['y']) & 0x7fffff).ravel()
                for h in (0, 1): z = (a & 1) == h; mem[a[z] >> 1] |= (s[z] << 4*h).astype('u1')
            else: raise ValueError(f"upload format {u['psm']:x}")
            yy, xx = np.mgrid[0:H, 0:W]; bp, bw = bits(tx, 0, 14), bits(tx, 14, 6)
            if patch and patch[0] == b[o1 + g]: py, px = np.mgrid[0:patch[4], 0:patch[3]]; mem[(adr8(bp, bw, px + patch[1], py + patch[2]) & 0x3fffff).ravel()] = np.frombuffer(patch[5], 'u1', patch[3]*patch[4])
            if psm == 0x13: ix = mem[adr8(bp, bw, xx, yy) & 0x3fffff]
            elif psm == 0x14: a = adr4(bp, bw, xx, yy) & 0x7fffff; ix = mem[a >> 1] >> (a & 1)*4 & 15
            else: raise ValueError(f'texture format {psm:x}')
            cache[k] = ix
        ix = cache[k]; c = pl[np.clip([clut_at(i, bits(tx, 37, 14) - cl['dbp'], bits(tx, 56, 5)) for i in range(256 if psm == 0x13 else 16)], 0, ncol - 1)].copy(); c[:, 3] = c[:, 3] if raw else np.minimum(c[:, 3].astype(int)*2, 255)
        out.append(dict(img=c[ix], wu=bits(cp, 0, 2), wv=bits(cp, 2, 2), u0=bits(cp, 4, 10), u1=bits(cp, 14, 10), v0=bits(cp, 24, 10), v1=bits(cp, 34, 10), tcc=bits(tx, 34, 1), tfx=bits(tx, 35, 2), src=b[o1 + g]))
    f = b[pal + ncol*4:]; i = 0; sc = {}
    while i + 8 <= len(f):
        tag, n = f[i:i+4], struct.unpack_from('<I', f, i + 4)[0]
        if tag == b'UVSC': k, su, sv = struct.unpack_from('<Iff', f, i + 8); sc[k] = (su, sv)
        if tag == b'_KN5': break
        i += 8 + n if tag in (b'UVSC', b'TEXA', b'_DMY') else 4
    return out, sc
def png(fn, a):
    h, w = a.shape[:2]; a = a.astype('u1'); ch = a.shape[2]; raw = b''.join(b'\0' + a[y].tobytes() for y in range(h)); z = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(fn, 'wb').write(b'\x89PNG\r\n\x1a\n' + z(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, {3: 2, 4: 6}[ch], 0, 0, 0)) + z(b'IDAT', zlib.compress(raw, 6)) + z(b'IEND', b''))
