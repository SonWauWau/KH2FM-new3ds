"""KH2 animations (interpolated motion): the curves of every bone, evaluated per frame. Without the feet's inverse kinematics: good for measuring, not for the game."""
import struct, numpy as np, kh2geo as G
class Motion:
    def __init__(s, b):
        b = b[0x90:]; s.kind, s.sub, _, _ = struct.unpack_from('<4i', b); assert s.kind == 0, f'motion kind {s.kind}'; h = struct.unpack_from('<hh23i', b, 16); q = b
        (s.nb, s.nt, s.frames, ik, jo, nkt, ip, nip, rp, ff, nff, fi, nfi, fk, kt, kv, kg, co, nco, ca, li, ex, nex, en, nen) = h; s.box = struct.unpack_from('<8f', b, 16 + 0x60); s.start, s.end, s.fps, s.ret = struct.unpack_from('<4f', b, 16 + 0x80)
        s.init = [struct.unpack_from('<hhf', b, ip + 8*k) for k in range(nip)]; s.kt = np.frombuffer(b, '<f4', nkt, kt); s.curves = []; s.nco = nco; s.ik = [struct.unpack_from('<hhhh', b, ik + 64*k) + struct.unpack_from('<12f', b, ik + 64*k + 16) for k in range(s.nt - s.nb)]; s.con = [struct.unpack_from('<BBhhhhh', b, co + 12*k) for k in range(nco)]
        for o, n, add in ((ff, nff, 0), (fi, nfi, s.nb)):
            for k in range(n):
                j, ch, cnt, st = struct.unpack_from('<hBBh', b, o + 6*k); ks = []
                for m in range(cnt): a, v, l, r = struct.unpack_from('<HHHH', b, fk + 8*(st + m)); ks.append((a & 3, s.kt[a >> 2], *(struct.unpack_from('<f', b, z + 4*i)[0] for z, i in ((kv, v), (kg, l), (kg, r)))))
                s.curves.append((j + add, ch & 15, ks))
        s.root = struct.unpack_from('<12f9i', b, rp) if rp else None
    def sample(s, bones, fr):
        """scale, rotation, place of every bone (relative to its parent) at a frame"""
        n = s.nt; V = np.zeros((n, 9)); V[:, :3] = 1
        for i, (p, S, R, T) in enumerate(bones[:s.nb]): V[i] = (*S[:3], *R[:3], *T[:3])
        for k, h in enumerate(s.ik): V[s.nb + k] = (*h[4:7], *h[8:11], *h[12:15])
        for j, ch, v in s.init:
            if 0 <= ch < 9 and j < n: V[j, ch] = v
        for j, ch, ks in s.curves:
            if not ks or ch > 8 or j >= n: continue
            t = [k[1] for k in ks]; i = int(np.searchsorted(t, fr, 'right')) - 1
            if i < 0: v = ks[0][2]
            elif i >= len(ks) - 1: v = ks[-1][2]
            else:
                a, b = ks[i], ks[i+1]; d = b[1] - a[1]; x = (fr - a[1])/d if d else 0
                if a[0] == 0: v = a[2]
                elif a[0] == 1: v = a[2] + (b[2] - a[2])*x
                else: x2 = x*x; x3 = x2*x; v = (2*x3 - 3*x2 + 1)*a[2] + (3*x2 - 2*x3)*b[2] + d*((x3 - 2*x2 + x)*a[4] + (x3 - x2)*b[3])
            V[j, ch] = v
        return V
    def world(s, bones, fr):
        """places of all bones. Helper joints steer hands, feet and hips: type 0 = same place (with a type 3 partner: the limb bends to reach it), type 2 = same direction"""
        V = s.sample(bones, fr); nb, n = s.nb, s.nt; par = [b[0] for b in bones[:nb]] + [h[2] for h in s.ik]; L = np.zeros((n, 4, 4)); L[:, 3, 3] = 1; W = np.tile(np.eye(4), (n, 1, 1))
        for i in range(n): L[i, :3, :3] = np.diag(V[i, :3]) @ G.euler(V[i, 3:6]); L[i, 3, :3] = V[i, 6:9]
        c0 = {c[2]: c[3] for c in s.con if c[0] == 0}; c2 = {c[2]: c[3] for c in s.con if c[0] == 2}; c3 = {c[2]: c[3] for c in s.con if c[0] == 3}; size = lambda M: np.maximum(np.linalg.norm(M, axis=1, keepdims=True), 1e-9)
        def put(i, rules=True):
            W[i] = L[i] @ W[par[i]] if par[i] >= 0 else L[i]
            if rules and i in c2: t = W[c2[i], :3, :3]; W[i, :3, :3] = t/size(t)*size(W[i, :3, :3])
            if rules and i in c0 and (i >= nb or par[i] < 0): W[i, 3, :3] = W[c0[i], 3, :3]
        def rot(a, b, axis=None):        # turns direction a into b
            a = a/np.linalg.norm(a); b = b/np.linalg.norm(b); v = np.cross(a, b); sn = np.linalg.norm(v); c = float(a @ b)
            if sn < 1e-7: return np.eye(3)
            k = v/sn; X = np.array([[0, k[2], -k[1]], [-k[2], 0, k[0]], [k[1], -k[0], 0]]); return np.eye(3) + sn*X + (1 - c)*X @ X
        def spin(q, p, R): W[q, :3, :3] = W[q, :3, :3] @ R; W[q, 3, :3] = (W[q, 3, :3] - p) @ R + p
        for i in range(n): put(i, False)
        for _ in range(3):
            for i in range(nb, n): put(i)
        P = lambda q: W[q, 3, :3].copy()
        for i in range(nb):
            put(i)
            if i not in c0 or par[i] < 0: continue
            ch = [i]; A = par[i]
            while A >= 0 and A not in c3: ch.append(A); A = par[A]
            if A < 0 or len(ch) > 6:     # no limb: the bone before it only turns towards the helper
                A = par[i]; T = P(c0[i]); top = P(A)
                if np.linalg.norm(P(i) - top) > 1 and np.linalg.norm(T - top) > 1: R = rot(P(i) - top, T - top); spin(i, top, R); spin(A, top, R)
                continue
            T = P(c3[A])
            top = P(A); knee = next((q for q in ch[1:] if np.linalg.norm(P(q) - top) > 1 and np.linalg.norm(P(q) - P(i)) > 1), None); d = np.linalg.norm(T - top)
            if d < 1e-3: continue
            if knee is not None:
                k = P(knee); w = P(i) - k; a, b = np.linalg.norm(k - top), np.linalg.norm(w); u = (k - top)/a; side = w/b - (w @ u)/b*u
                if np.linalg.norm(side) < .02: side = np.cross(W[knee, 2, :3], u)
                side /= np.linalg.norm(side); cs = (np.clip(d, abs(a - b), a + b)**2 - a*a - b*b)/(2*a*b); cs = np.clip(cs, -1, 1); R = rot(w, u*cs + side*np.sqrt(1 - cs*cs))
                for q in ch[:ch.index(knee) + 1]: spin(q, k, R)
            if np.linalg.norm(P(i) - top) > 1e-3:
                R = rot(P(i) - top, T - top)
                for q in ch + [A]: spin(q, top, R)
            if i in c2: tt = W[c2[i], :3, :3]; W[i, :3, :3] = tt/size(tt)*size(W[i, :3, :3])
            lock = set(ch) | {A}; moved = set(lock)
            for q in range(A + 1, i):    # bones that hang on the limb and were placed before it moved
                if par[q] in moved and q not in lock: put(q); moved.add(q)
        return W[:nb]
