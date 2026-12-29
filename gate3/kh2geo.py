"""KH2 geometry: runs the PS2's vertex packets (VIF) into memory as the vector unit would see it, then reads rooms and characters from it."""
import struct, numpy as np
NC = {0: (1, 32), 1: (1, 16), 2: (1, 8), 4: (2, 32), 5: (2, 16), 6: (2, 8), 8: (3, 32), 9: (3, 16), 10: (3, 8), 12: (4, 32), 13: (4, 16), 14: (4, 8), 15: (4, 5)}
class Vif:
    def __init__(s): s.mem = np.zeros((1024, 4), np.uint32); s.mask = np.zeros((4, 4), np.uint8); s.row = np.zeros(4, np.uint32); s.col = np.zeros(4, np.uint32)
    def run(s, b, dma_words=False):
        """yields the memory at every program start (MSCAL, MSCNT)"""
        i = 0; n = len(b)
        while i + 4 <= n:
            imm, num, op = struct.unpack_from('<HBB', b, i); i += 4; op &= 0x7f
            if op >= 0x60:
                m = op >> 4 & 1; f = op & 15; k, bits = NC[f]; cnt = num or 256; adr = imm & 0x3ff; usn = imm >> 14 & 1; sz = cnt*k*bits//8 if bits != 5 else cnt*2; assert bits != 5
                raw = np.frombuffer(b, {32: '<u4', 16: '<u2' if usn else '<i2', 8: 'u1' if usn else 'i1'}[bits], cnt*k, i).reshape(cnt, k); i += (sz + 3) & ~3
                d = raw.astype(np.int64).astype(np.uint32) if bits != 32 else raw
                if k == 1: d = np.repeat(d, 4, 1)
                elif k == 2: d = np.concatenate([d, d], 1)
                elif k == 3: d = np.concatenate([d, d[:, :1]], 1)
                if not m: s.mem[adr:adr+cnt] = d
                else:
                    rows = np.minimum(np.arange(cnt), 3) if s.cl == 1 and False else np.zeros(cnt, int)      # cycle length 1: every write is the first of its cycle
                    for c in range(4):
                        w = s.mask[0, c]
                        if w == 0: s.mem[adr:adr+cnt, c] = d[:, c]
                        elif w == 1: s.mem[adr:adr+cnt, c] = s.row[c]
                        elif w == 2: s.mem[adr:adr+cnt, c] = s.col[0]
            elif op == 0x01: s.cl = imm & 255; assert imm in (0x101, 0x100), hex(imm)
            elif op == 0x20: w, = struct.unpack_from('<I', b, i); i += 4; s.mask = np.array([w >> 2*k & 3 for k in range(16)], np.uint8).reshape(4, 4)
            elif op == 0x30: s.row = np.frombuffer(b, '<u4', 4, i); i += 16
            elif op == 0x31: s.col = np.frombuffer(b, '<u4', 4, i); i += 16
            elif op in (0x14, 0x15, 0x17): yield s.mem
            elif op in (0, 2, 3, 4, 5, 6, 7, 0x10, 0x11, 0x13): pass
            else: raise ValueError(f'vif {op:x} at {i-4:x}')
def strip_tris(fn):
    """the order of corners for every triangle: 0x20 draws, 0x30 draws turned over, 0 draws both sides, 0x10 only stores"""
    k = np.arange(len(fn)); a = k[((fn == 0x20) | (fn == 0)) & (k > 1)]; r = k[((fn == 0x30) | (fn == 0)) & (k > 1)]      # the first two corners of a packet never draw: the GS starts a new strip
    return np.concatenate([np.stack([a, a-2, a-1], 1), np.stack([r, r-1, r-2], 1)]), np.concatenate([fn[a] == 0, fn[r] == 0])
def f32(x): return x.astype(np.uint32).view(np.float32) if x.flags['C_CONTIGUOUS'] else np.ascontiguousarray(x).view(np.float32)
def room(b):
    """model of a room (type 2): list of parts: dict(tex, flags.., pos, uv, col, tri)"""
    base = 0x90; h = struct.unpack_from('<iiiiHHHHII', b, base); assert h[0] == 2, h; parts = []
    for k in range(h[4]):
        off, tex, f1, pr, tr, f2, f3, pc = struct.unpack_from('<IhHhhBBh', b, base + 32 + 16*k); o = base + off; pk = b''
        while True:
            q, ctl = struct.unpack_from('<HH', b, o); pk += b[o+8:o+16+16*q]; o += 16 + 16*q
            if (ctl >> 12 & 7) >= 2: break
        P, U, C, T, D, n = [], [], [], [], [], 0; v = Vif(); Nn = []
        for m in v.run(pk):
            hd = m[:4].reshape(-1); cnt, at, ccnt, cat, vcnt, vat = (int(hd[x]) for x in (4, 5, 8, 9, 12, 13))
            if not cnt: continue
            nd = m[at:at+cnt]; vs = f32(m[vat:vat+vcnt]); t, dbl = strip_tris(nd[:, 3])
            if f1 & 1: nh = m[4]; assert int(nh[0]) == cnt; Nn.append(f32(m[int(nh[1]):int(nh[1])+cnt])[:, :3])      # one direction for each corner: the texture is a reflection
            P.append(vs[nd[:, 2], :3]); U.append(nd[:, :2].astype(np.int32)/4096.); C.append(m[cat:cat+ccnt].astype(np.int32) if ccnt else np.full((cnt, 4), 128)); T.append(t + n); D.append(dbl); n += cnt
        z = lambda x, w: np.concatenate(x) if x else np.zeros((0, w))
        parts.append(dict(tex=tex, spec=f1 & 1, vb=f1 >> 1 & 1, alt=f1 >> 2, prio=pr, trans=tr, noshadow=f2 & 1, uvsc=f2 >> 1 & 31, add=f2 >> 6 & 1, sub=f2 >> 7, alpha=f3 & 1, multi=f3 >> 1 & 1, dprio=f3 >> 2 & 31, phase=f3 >> 7, polys=pc,
                          pos=z(P, 3).astype(np.float32), uv=z(U, 2).astype(np.float32), col=z(C, 4), nrm=z(Nn, 3).astype(np.float32), tri=z(T, 3).astype(int), dbl=np.concatenate(D) if D else np.zeros(0, bool)))
    return parts, h
def euler(r):      # rotation order of KH2's bones: x, then y, then z (row vectors)
    cx, cy, cz = np.cos(r[:3]); sx, sy, sz = np.sin(r[:3])
    X = np.array([[1, 0, 0], [0, cx, sx], [0, -sx, cx]]); Y = np.array([[cy, 0, -sy], [0, 1, 0], [sy, 0, cy]]); Z = np.array([[cz, sz, 0], [-sz, cz, 0], [0, 0, 1]]); return X @ Y @ Z
def pose(par, S, Rr, T):
    """world matrices (4x4, row vectors) of a skeleton"""
    M = np.zeros((len(par), 4, 4))
    for i, p in enumerate(par): m = np.eye(4); m[:3, :3] = np.diag(S[i][:3]) @ euler(Rr[i]); m[3, :3] = T[i][:3]; M[i] = m @ M[p] if p >= 0 else m
    return M
def character(b):
    """model of a character (type 3): list of sub models: bones and parts; every corner with its bones, weights and places relative to each bone"""
    out = []; base = 0x90
    while True:
        if out and base + 32 > len(b): return out      # F_EH530 and others: the place of a simple body, but none there
        ty, u4, u8, nx, nb, ntex, bo, uo, nc = struct.unpack_from('<iiiihhiii', b, base); bones = []
        if out and (ty != 4 or base + 32 + 32*nc > len(b)): return out
        if bo:
            for k in range(nb): i, p, _, _ = struct.unpack_from('<iiii', b, base + bo + 64*k); v = struct.unpack_from('<12f', b, base + bo + 64*k + 16); bones.append((p, v[0:4], v[4:8], v[8:12]))
        parts = []
        for k in range(nc):
            fl, tex, x8, _, do, co, dl, _ = struct.unpack_from('<8i', b, base + 32 + 32*k); n, = struct.unpack_from('<i', b, base + co); al = struct.unpack_from(f'<{n}i', b, base + co + 4); offs = [do]; lists = [[]]; o = do + 16
            for a in al:
                if a == -1: offs.append(o + 16); o += 32; lists.append([])
                else: o += 16; lists[-1].append(a)
            V = []; T = []; D = []; n0 = 0; Nn = []; Ln = []
            for off, mats in zip(offs, lists):
                q, ctl, adr = struct.unpack_from('<HHI', b, base + off); pk = b[base + (adr & 0x7fffffff):base + (adr & 0x7fffffff) + 16*q]; v = Vif(); gen = list(v.run(pk + struct.pack('<HBB', 0, 0, 0x17))); m = gen[-1]; hd = m[:5].reshape(-1)
                cnt, at, mco, mo, ccnt, cat, wg, wgo, vcnt, vat, vio, mc = (int(x) for x in hd[4:16])
                if hd[0] == 2: vcnt, vat, mc, ccnt, wg = ccnt, cat, wgo, 0, 0        # shadow model: a shorter header, no texture places, no colours
                nd = m[at:at+cnt]; vs = f32(m[vat:vat+vcnt]).reshape(-1, 4); rng = m[mco:mco+(mc+3)//4].reshape(-1)[:mc]; bone = np.repeat(np.array(mats[:mc]), rng.astype(int))
                if len(bone) != vcnt:
                    assert out, (len(bone), vcnt); return out      # F_EX570: a simple body without corners
                if wg:
                    ct = m[wgo:wgo+(wg+3)//4].reshape(-1)[:wg]; p = (wgo + (wg + 3)//4)*4; fl_ = m.reshape(-1); al_ = []
                    for amount, c in enumerate(ct):
                        p = (p + 3) & ~3
                        for _ in range(int(c)): al_.append(fl_[p:p+amount+1].astype(int)); p += amount + 1
                else: al_ = [np.array([i]) for i in range(vcnt)]
                col = m[cat:cat+ccnt].astype(int) if ccnt else np.full((cnt, 4), 128); t, dbl = strip_tris(nd[:, 3])
                for j in range(cnt): w = al_[int(nd[j, 2])]; V.append((tuple((int(bone[i]), float(vs[i, 3]) if len(w) > 1 else 1., tuple(vs[i, :3])) for i in w), nd[j, :2].astype(np.int32)/4096., col[j]))
                if fl >> 29 & 1 and hd[0] != 2: nh = m[4]; assert int(nh[0]) == cnt, (k, nh, cnt); nr = m[int(nh[1]):int(nh[1])+cnt]; assert not (nr[:, 3] % 4).any(); Nn += [(int(mats[int(r[3])//4]), f32(r[None])[0][:3].copy()) for r in nr]      # direction of the surface in a bone's own place: the texture is a reflection
                if hd[0] != 2 and not fl >> 29 & 1 and int(m[4][0]) == cnt and int(m[4][1]) > 4: nr = m[int(m[4][1]):int(m[4][1])+cnt]; ok = all(0 <= int(r[3])//4 < len(mats) for r in nr); Ln += [(int(mats[int(r[3])//4]), f32(r[None])[0][:3].copy()) for r in nr] if ok else []      # the same for light (Port Royal's people): instead of colours
                T.append(t + n0); D.append(dbl); n0 += cnt
            parts.append(dict(nrm=Nn, lit=Ln if len(Ln) == len(V) else [], flags=fl, tex=tex, corners=V, tri=np.concatenate(T).astype(int), dbl=np.concatenate(D)))
        out.append(dict(type=ty, bones=bones, parts=parts))
        if not nx: return out
        base += nx
def corner_pos(c, M): return sum((np.array(p) @ M[b, :3, :3] + (w if len(c) > 1 else 1.)*M[b, 3, :3] for b, w, p in c), np.zeros(3))
