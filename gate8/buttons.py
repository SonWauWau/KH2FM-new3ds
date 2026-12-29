"""the PlayStation buttons in the game's pictures become the buttons of the New 3DS (colours as on the owner's photo): circle A red, cross B yellow, triangle X blue, square Y green, L1 L, R1 R, L2 ZL, R2 ZR.
fix(name, data) -> data with new buttons (or the same data). PLACES (gate8/buttons.json, made by find() from the disc): file -> [offset of the picture, x, y, w, h, kind, button]. The words of the game stay; own drawings, only colours of each picture's own list (colours hardly used make room)
usage: buttons.py find | buttons.py show (build/x_buttons.png)"""
import sys, os, re, json, struct, hashlib, numpy as np
HERE = os.path.expanduser('~/kh2-3ds/'); sys.path[:0] = [HERE + x for x in ('gate3', 'gate7', 'gate8', 'build')]; import kh2fs as K, x_imgd as I
_cwd = os.getcwd(); OLD = K      # OLD: the owner's disc, the patterns come from there (K: the disc that is searched)
if os.environ.get('KH2ISO'): import importlib.util as _u; _e = os.environ.pop('KH2ISO'); _s = _u.spec_from_file_location('kh2fs_old', HERE + 'gate3/kh2fs.py'); OLD = _u.module_from_spec(_s); _s.loader.exec_module(OLD); os.environ['KH2ISO'] = _e
import panel; SET = os.environ.get('BUTTONS', ''); JSON = HERE + 'gate8/buttons%s.json' % SET; PLACES = json.load(open(JSON)) if os.path.exists(JSON) else {}; AUTO = HERE + 'gate8/buttons%s_auto.json' % SET; PICS, FILES = json.load(open(AUTO)) if os.path.exists(AUTO) else ({}, [])      # PICS: md5 of a picture -> its buttons, FILES: the disc's files with such pictures (find2)
KIND = re.compile(r'obj/.*\.a\.fm|limit/.*\.bar|msn/.*\.bar'); FONTS = ('00font.bar', '10font.bar', 'msg/jp/fontinfo.bar') + tuple('msg/jp/%s.bar' % w for w in 'al bb ca di eh es hb he lk lm mu nm po tr tt wi wm'.split())      # dc has no buttons
FIELDS = tuple('field2d/jp/%s0field.2dd' % w for w in 'al bb ca dc di eh es hb he lk lm mu nm po tr tt wi wm zz'.split())
def every(): return ['msg/jp/fontimage.bar'] + sorted({*PLACES, *FILES, *FONTS, *(n for n in FIELDS if K.has(n))})
def mark(b, o): do, ds, po, ps = struct.unpack_from('<4I', b, o + 8); return hashlib.md5(b[o+do:o+do+ds] + b[o+po:o+po+ps]).hexdigest()
COL = {'A': (226, 34, 52), 'B': (246, 176, 14), 'X': (22, 84, 222), 'Y': (12, 150, 92)}; SHOW = {'L1': 'L', 'R1': 'R', 'L2': 'ZL', 'R2': 'ZR'}
def layer(W, H, L):
    """draws the buttons L on an empty picture: premultiplied RGBA 0..255"""
    Q = 4; p = panel.Pen(W*Q, H*Q); p.scale(Q, Q); mix = lambda c, k, w=255: tuple(v*(1 - k) + w*k for v in c)
    for x, y, w, h, kind, n, *more in L:
        if kind == 'Z': p.save(); p.translate(x, y); p.new_path(); [p.move_to(*q) if not k else p.line_to(*q) for k, q in enumerate(((.8, 1), (w - 1, 1), (1, h - 1), (w - .6, h - 1)))]; p.col(*more[0]); p.set_line_width(2); p.stroke(); p.restore()
        elif kind == 'round':
            c = COL[n]; b = max(1.6, h*.17); f = h - b; cx, cy = x + w/2, y + f/2
            def oval(dy, s=1): p.save(); p.translate(cx, cy + dy); p.scale(w/2*s, f/2*s); p.new_path(); p.arc(0, 0, 1, 0, 2*np.pi); p.restore()
            for i in range(int(b*2) + 1): oval(b*i/int(b*2)); p.col(*mix(c, .62, 0)); p.fill()
            oval(0); p.grad(x, y, x, y + f, (0, mix(c, .18)), (.5, c), (1, mix(c, .22, 0))); p.fill_preserve(); p.restore() if 0 else None; p.new_path(); oval(0, .95); p.col(*mix(c, .45), .8); p.set_line_width(max(.5, w*.03)); p.stroke()
            s = f*1.0; p.font(s, b'Ubuntu'); wd = p.width(n); base = cy + s*.345; p.move_to(cx - wd/2, base); p.text_path(n.encode()); p.col(*mix(c, .7, 0), .75); p.set_line_width(max(.7, w*.06)); p.stroke(); p.move_to(cx - wd/2, base); p.text_path(n.encode()); p.col(255, 255, 255); p.fill_preserve(); p.set_line_width(max(.25, w*.018)); p.stroke()
        else:
            t = SHOW[n]; s = h*1.32; p.font(s, b'Ubuntu'); wd = p.width(t); k = min(1, (w - 1)/wd); p.save(); p.translate(x + w/2, y + h - .4); p.scale(k, 1); p.move_to(-wd/2, 0); p.text_path(t.encode()); p.col(*more[0]); p.fill(); p.restore()
    return p.array().astype('f4').reshape(H, Q, W, Q, 4).mean((1, 3))
def paint(i, pal, L):
    """i: colour numbers, pal: 256 colours in their order (alpha 0..128). Returns both, changed"""
    H, W = i.shape; c = pal[i].astype('f4'); a = np.clip(c[..., 3:]/128, 0, 1); old = np.concatenate([c[..., :3]*a, a*255], 2); q = []
    for l in L:
        if l[4] == 'tag':      # the old letters go: every line gets the colour beside them
            x, y, w, h = l[:4]; box = old[y:y+h, x:x+w]; side = old[y:y+h, x-1:x].copy(); f = np.abs(box - side)[..., :3].sum(2); j = np.unravel_index(f.argmax(), f.shape); ink = tuple(float(v) for v in box[j][:3]); old[y:y+h, x:x+w] = side; l = list(l[:6]) + [ink]
        if l[4] == 'Z': x, y, w, h = l[:4]; box = c[y-1:y+h+1, x-1:x+w+1]; ink = tuple(float(v) for v in box[box[..., 3] > 100][:, :3].mean(0)); old[y-1:y+h+1, x-1:x+w+1] = 0; l = list(l[:6]) + [ink]
        q.append(l)
    n = layer(W, H, q); new = n + old*(1 - n[..., 3:]/255); m = np.abs(new - np.concatenate([c[..., :3]*a, a*255], 2)).sum(2) > 3; want = new[m]; al = want[:, 3:]/255; col = np.concatenate([np.where(al > .004, want[:, :3]/np.maximum(al, .004), 0), al*128], 1).clip(0, 255)
    # room in the list of colours: those left over, then those whose loss is seen least
    v = np.concatenate([pal[:, :3]*np.clip(pal[:, 3:]/128., 0, 1), pal[:, 3:]*2.], 1).astype('f4'); cnt = np.bincount(i[~m].ravel(), minlength=256).astype('f4'); used = np.bincount(i.ravel(), minlength=256) > 0; i = i.copy(); pal = pal.copy(); free = [];      # colours no point of the picture has stay as they are: in the sheet of signs the letters of the game's font have theirs there
    K_ = min(40, max(14, len(np.unique(col.astype('u1')//12, axis=0))//2)); D = ((v[:, None] - v[None])**2).sum(2); np.fill_diagonal(D, 1e12); live = used.copy(); to = np.arange(256)
    while len(free) < K_:
        E = np.where(live[None], D, 1e12); near = E.argmin(1); cost = np.where(live, np.where(cnt > 0, E.min(1)*cnt, -1), 1e18); k = int(cost.argmin()); free.append(k); live[k] = False; to[to == k] = near[k]; cnt[near[k]] += cnt[k]
    r = i[~m]; i[~m] = to[r]
    # the new colours: groups of the wanted ones
    z = np.concatenate([col[:, :3]*np.clip(col[:, 3:]/128, 0, 1), col[:, 3:]*2], 1); u, w = np.unique(z.round().astype('i4'), axis=0, return_counts=True); u = u.astype('f4'); mid = [u[w.argmax()]]
    while len(mid) < min(K_, len(u)): d = np.min([((u - k)**2).sum(1) for k in mid], 0); mid.append(u[(d*w**.5).argmax()])
    mid = np.array(mid)
    for _ in range(12): g = ((u[:, None] - mid[None])**2).sum(2).argmin(1); mid = np.array([np.average(u[g == k], axis=0, weights=w[g == k]) if (g == k).any() else mid[k] for k in range(len(mid))])
    for k, x in zip(free, mid): al = max(x[3]/2, .0); pal[k] = np.concatenate([(x[:3]/max(al/128, .004)).clip(0, 255) if al > .5 else [0, 0, 0], [al]]).round().clip(0, 255).astype('u1')
    v = np.concatenate([pal[:, :3]*np.clip(pal[:, 3:]/128., 0, 1), pal[:, 3:]*2.], 1).astype('f4'); ok = live.copy(); ok[free[:len(mid)]] = True; v[~ok] = 1e6; i[m] = ((z[:, None] - v[None])**2).sum(2).argmin(1); return i, pal
def place(b, o):
    m, v, do, ds, po, ps = struct.unpack_from('<4sIIIII', b, o); w, h = struct.unpack_from('<HH', b, o + 0x1C); assert struct.unpack_from('<H', b, o + 0x26)[0] == 0x13 and ps == 1024; at = np.arange(w*h, dtype='i4').reshape(h, w)
    if b[o+0x3C] & 4: y, x = np.mgrid[0:h, 0:w]; at = (y & ~15)*w + (x & ~15)*2 + ((((y & ~3) >> 1) + (y & 1)) & 7)*w*2 + ((x + (((y + 2) >> 2) & 1)*4) & 7)*4 + ((y >> 1) & 1) + ((x >> 2) & 2)
    return o + do, o + po, at
def change(b, data, pals, at, L):
    r = np.frombuffer(b, 'u1').copy(); i = r[data + at]; pal = I.order(r[pals:pals+1024].reshape(256, 4)); i, pal = paint(i, pal, L); r[data + at] = i; r[pals:pals+1024] = I.order(pal).ravel(); return r.tobytes()      # order() is its own way back
WHOLE = {'A': (155, 1), 'X': (181, 1), 'B': (155, 28), 'Y': (181, 28)}
def font(d):
    """the parts the game puts buttons together from (hints, prompts in fights). Every world has a picture of its own, the plan how to put them together is in fontinfo.bar (00font and 10font have both). Four whole buttons go into the empty part of the pictures; the signs triangle, cross, square, circle become them, L1 = L, L2 = ZL, R1 = R, R2 = ZR"""
    r = bytearray(d); q = d.find(b'SEQD'); o = d.find(b'IMGD\0\1\0\0'); u = lambda at, f='<I': struct.unpack_from(f, r, q + at)[0]
    if q >= 0:
        ns, os_, npa, op, ng, og = struct.unpack_from('<6I', r, q + 8); sp = lambda k: q + os_ + 44*k; box = lambda k: struct.unpack_from('<4i', r, sp(k) + 4)
        was = {n: [k for k in range(ns) if box(k) == b] for n, b in dict(A=(92, 65, 110, 81), X=(110, 65, 128, 81), B=(92, 81, 110, 96), Y=(110, 82, 128, 96), one=(238, 60, 245, 72), two=(245, 60, 256, 72), L=(245, 72, 256, 84), R=(234, 72, 245, 84), up=(230, 102, 256, 128), down=(204, 102, 231, 128)).items()}; assert all(len(v) == 1 for v in was.values()), was; was = {n: v[0] for n, v in was.items()}
        for k in range(ns): a, b, c, e = box(k); assert not any(min(max(a, c), x + 25) > max(min(a, c), x - 1) and min(max(b, e), y + 25) > max(min(b, e), y - 1) for x, y in WHOLE.values()), ('not empty', k, box(k))
        for n, (x, y) in WHOLE.items(): struct.pack_into('<4i', r, sp(was[n]) + 4, x - 1, y - 1, x + 25, y + 25); struct.pack_into('<4I', r, sp(was[n]) + 28, *[0x80808080]*4)
        n_ = 0
        for g in range(ng):
            st, cn = struct.unpack_from('<HH', r, q + og + 4*g); at = [q + op + 20*(st + i) for i in range(cn)]; P = [list(struct.unpack_from('<5i', r, a)) for a in at]; w = [next((n for n, k in was.items() if k == p[4]), '') for p in P]; sign = [n for n in w if n in WHOLE]
            if sign:
                new = [3, -14 if 'down' in w else -19, 29, 7, was[sign[0]]]; assert cn == 2
                struct.pack_into('<5i', r, at[0], *new); struct.pack_into('<5i', r, at[1], 0, 0, 0, 0, new[4]); n_ += 1
            elif 'one' in w or 'two' in w:
                i = w.index('one') if 'one' in w else w.index('two'); j = w.index('L') if 'L' in w else w.index('R'); y0, y1 = P[j][1], P[j][3]
                if w[i] == 'one': a = b = [13, y0, 24, y1, P[j][4]]
                else: a, b = [8, y0, 19, y1, was['two']], [20, y0, 31, y1, P[j][4]]
                struct.pack_into('<5i', r, at[i], *a); struct.pack_into('<5i', r, at[j], *b); n_ += 1
        assert n_ in (16, 18), n_
    if o < 0: return bytes(r)
    f = place(bytes(r), o); return change(bytes(r), *f, [(x, y, 24, 24, 'round', n) for n, (x, y) in WHOLE.items()] + [(246, 61, 9, 10, 'Z', 'Z')])
def push(d):
    """the big triangle with PUSH! over an enemy: put together from mirrored halves (disc, face, light, sign), coloured by the plan. An X is the same on both sides too: its half takes the place of the triangle's, and the disc becomes blue"""
    r = bytearray(d); BLUE = {(87, 0, 106, 34): [0x80602408]*4, (108, 0, 127, 39): [0x80602408]*4, (210, 44, 228, 72): [0x80f07038]*2 + [0x80b84414]*2, (71, 0, 85, 20): [0x80ffffff]*4}; n_ = 0
    for m in re.finditer(b'SEQD', d):
        q = m.start(); ns, os_ = struct.unpack_from('<2I', r, q + 8); box = [struct.unpack_from('<4i', r, q + os_ + 44*k + 4) for k in range(ns)]
        box = [(c[0] - 14, c[1], c[2] - 14, c[3]) if c == (224, 44, 242, 72) else c for c in box]      # nm has a present there
        if not all(b in box for b in BLUE): continue
        for k, c in enumerate(box):
            if c in BLUE: struct.pack_into('<4I', r, q + os_ + 44*k + 28, *BLUE[c])
        o = d.rindex(b'IMGD\0\1\0\0', 0, q); w, h, psm, fl, *_ = I.pic(d, o); do = o + struct.unpack_from('<I', d, o + 8)[0]; assert psm == 0x14 and fl & 4; at = I.place4(w, h); pal = I.order(I.index(d, o)[1]); none = int(pal[:, 3].argmin()); ramp = [i for i in range(16) if 120 <= pal[i][0] <= 136] + [none]; assert pal[none][3] == 0 and max(pal[i][3] for i in ramp) >= 120 and len(ramp) > 6, pal
        S = 8; y, x = (np.mgrid[0:20*S, 0:15*S] + .5)/S; x -= 14.5; y -= 10; ink = ((np.abs(x - .74*y) < 2.9) | (np.abs(x + .74*y) < 2.9)) & (np.abs(y) < 8.2); ink = ink.reshape(20, S, 15, S).mean((1, 3))*128
        for v in range(20):
            for u in range(15): i = min(ramp, key=lambda i: abs(int(pal[i][3]) - ink[v, u])); n = int(at[v, 71 + u]); r[do + n//2] = r[do + n//2] & (0x0F if n & 1 else 0xF0) | i << (4 if n & 1 else 0)
        n_ += 1
    assert n_ == 1, n_; return bytes(r)
def fix(name, d):
    if name in FIELDS: d = push(d)
    if name in FONTS: return font(d)
    if KIND.fullmatch(name):
        for o in [m.start() for m in re.finditer(b'IMGD\0\1\0\0', d)]:
            if L := PICS.get(mark(d, o)): d = change(d, *place(d, o), L)
    if name == 'msg/jp/fontimage.bar':
        n = struct.unpack_from('<I', d, 4)[0]
        for k in range(n):
            t, u, nm, o, z = struct.unpack_from('<HH4sII', d, 16 + 16*k)
            if nm == b'icon':      # the patch has its own sheet, its row of buttons lies a little higher: how much?
                g = lambda x: (lambda i, p: p[i][..., :3].astype('f4').sum(2)*(p[i][..., 3] > 40))(np.frombuffer(x, 'u1', 40960).reshape(160, 256), I.order(np.frombuffer(x, 'u1', 1024, 40960).reshape(256, 4))); a, b = g([x for t, k_, x in K.bar(K.read(name)) if k_ == 'icon'][0]), g(d[o:o+z]); up = min(range(-4, 5), key=lambda v: np.abs(a[72:96, :192] - b[72+v:96+v, :192]).sum())
                d = change(d, o, o + 40960, np.arange(40960).reshape(160, 256), [(l[0], l[1] + up, *l[2:]) for l in ICONS]); print('sheet of signs: row moved by', up)
        return d
    for o in sorted({l[0] for l in PLACES.get(name, [])}): d = change(d, *place(d, o), [l[1:] for l in PLACES[name] if l[0] == o])
    return d
ICONS = [(97, 74, 21, 20, 'round', 'X'), (121, 74, 21, 20, 'round', 'B'), (145, 74, 21, 20, 'round', 'Y'), (169, 74, 21, 20, 'round', 'A')] + [(24*k + 3, 77, 17, 10, 'tag', n) for k, n in enumerate(('R1', 'R2', 'L1', 'L2'))]
def find():
    from numpy.fft import rfft2, irfft2
    def rgba(b, o): i, p = I.index(b, o); c = I.order(p)[i].astype('f4'); c[..., :3] *= np.clip(c[..., 3:]/128, 0, 1); return c
    def look(a, t, m=None):
        h, w = t.shape[:2]; H, W = a.shape[:2]; m = np.ones((h, w), 'f4') if m is None else m; q = (H, W); s = 0; F = lambda x: rfft2(x[::-1, ::-1], q); M = F(m)
        for c in range(4): s = s + irfft2(rfft2(a[..., c]**2)*M - 2*rfft2(a[..., c])*F(m*t[..., c]), q) + (m*t[..., c]**2).sum()
        return s[h-1:, w-1:]/(m.sum()*4)
    R = {}; add = lambda n, *l: R.setdefault(n, []).append(list(l)); names = K.names(); img = lambda n, o=None: (lambda b: rgba(b, b.index(b'IMGD\0\1\0\0') if o is None else o))(bytes(OLD.read(n)))
    z = img('field2d/jp/zz0command.2dd'); small = {n: z[y:y+16, 214:230] for n, y in (('A', 160), ('Y', 177), ('B', 194), ('X', 211))}; big = img('field2d/jp/tt0command.2dd')[21:37, 220:235]
    for n in [n for n in names if n.endswith('command.2dd')]:
        a = img(n); o = bytes(K.read(n)).index(b'IMGD\0\1\0\0')
        for k, t in small.items(): s = look(a, t); y, x = np.unravel_index(s.argmin(), s.shape); assert s.min() < 330, (n, k, s.min()); add(n, o, int(x), int(y), 15, 16, 'round', k)
        s = look(a, big); y, x = np.unravel_index(s.argmin(), s.shape)
        if s.min() < 800: add(n, o, int(x) + 1, int(y), 14, 16, 'round', 'X')
    # the pages of help: buttons between the words
    A = lambda k: 'gumibattle/advice/jp/advice_%03d.imz' % k; T = {'A': img(A(0))[361:377, 123:144], 'B': img(A(3))[140:156, 52:73], 'Y': img(A(14))[352:368, 113:134], 'X': img(A(15))[165:181, 189:210]}; yy, xx = np.mgrid[0:16, 0:21]; mk = ((((xx - 10)/9.5)**2 + ((yy - 8)/7.5)**2) < 1).astype('f4')
    tag = {'L2': img(A(13))[150:163, 115:134], 'R2': img(A(13))[150:163, 151:170], 'L1': img(A(19))[354:367, 242:261], 'R1': img(A(19))[354:367, 279:298]}
    for n in [n for n in names if n.startswith('gumibattle/advice/jp/') and n.endswith('.imz') or re.fullmatch(r'menu/fm/(ab|at|mp|sw)_\d+_\w\.bar', n)]:
        b = bytes(K.read(n))
        for m in re.finditer(b'IMGD\0\1\0\0', b):
            a = rgba(b, m.start()); sc = {k: look(a, t, mk) for k, t in T.items()}; best = np.min([np.pad(s, ((0, a.shape[0] - s.shape[0]), (0, a.shape[1] - s.shape[1])), constant_values=1e9) for s in sc.values()], 0); done = []
            while best.min() < 260:
                y, x = map(int, np.unravel_index(best.argmin(), best.shape)); k = min(sc, key=lambda k: sc[k][y, x]); add(n, m.start(), x, y, 21, 20, 'round', k); done.append((k, round(float(best[y, x])))); best[max(0, y-12):y+12, max(0, x-14):x+14] = 1e9
            for k, t in tag.items():
                s = look(a, t)
                if s.min() < 150: y, x = np.unravel_index(s.argmin(), s.shape); add(n, m.start(), int(x), int(y) - 1, 23, 12, 'tag', k); done.append((k, round(float(s.min()))))
            print(n, done)
    t = img('menu/fm/camp.2ld', 0x50)[88:126, 42:65]
    for n in ('menu/fm/camp.2ld', 'menu/fm/itemshop.2ld', 'menu/fm/title.2ld'):
        b = bytes(K.read(n)); r = []
        for m in re.finditer(b'IMGD\0\1\0\0', b):
            if struct.unpack_from('<HH', b, m.start() + 0x1C) == (256, 256): s = look(rgba(b, m.start()), t); y, x = np.unravel_index(s.argmin(), s.shape); r.append((float(s.min()), m.start(), int(x), int(y)))
        e, o, x, y = min(r); print(n, r and round(e), hex(o), x, y); [add(n, o, x + 3, y + 1 + 20*k, 17, 10, 'tag', q) for k, q in enumerate(('L2', 'R2'))]
    n = 'file/jp/mg_lm_mu.2ld'; o = bytes(K.read(n)).index(b'IMGD\0\1\0\0'); [add(n, o, x, y, 49, h, 'round', k) for x, y, h, k in ((4, 372, 43, 'Y'), (58, 372, 43, 'A'), (4, 417, 44, 'X'), (58, 417, 44, 'B'), (298, 407, 52, 'X'), (351, 407, 52, 'B'), (406, 407, 52, 'Y'), (460, 407, 52, 'A'))]
    fm = {0x194c90: [(33, 2, 20, 20, 'round', 'X'), (26, 81, 18, 12, 'tag', 'L1'), (44, 81, 18, 12, 'tag', 'R1')], 0x164410: [(54, 183, 23, 23, 'round', 'X')], 0x1c9950: [(190, 5, 16, 16, 'round', 'Y'), (190, 51, 16, 16, 'round', 'Y'), (34, 159, 18, 12, 'tag', 'L1'), (66, 159, 19, 12, 'tag', 'R1')], 0x21a610: [(2, 44, 18, 19, 'round', 'B'), (22, 44, 18, 19, 'round', 'A')], 0x24b2d0: [(11, 45, 16, 10, 'tag', 'L1'), (7, 60, 16, 10, 'tag', 'R1')]}
    n = 'gumimenu/fm/gumiedit.bar'; b = bytes(K.read(n)); old = bytes(K.read('gumimenu/gumiedit.bar')); key = lambda b, o: b[slice(*(lambda d, z: (o + d, o + d + z))(*struct.unpack_from('<II', b, o + 8)))]
    for o, L in fm.items():
        for m, bb in ((n, b), ('gumimenu/gumiedit.bar', old)):
            for q in [x.start() for x in re.finditer(b'IMGD\0\1\0\0', bb) if key(bb, x.start()) == key(b, o)]: [add(m, q, *l) for l in L]
    n = 'gumibattle/sprite/jp/sprite.bar'; add(n, 0x24d50, 101, 60, 20, 21, 'round', 'Y'); add(n, 0x69a90, 432, 2, 21, 22, 'round', 'X'); json.dump(R, open(JSON, 'w'), indent=0); print(len(R), 'files,', sum(map(len, R.values())), 'buttons')
def find2():
    """pictures inside the files of figures, limits and missions, of the disc and of the owner's German patch: the four buttons of a menu (15 x 16) and those on the pages before a mission (21 x 20)"""
    import patch as PA
    from numpy.fft import rfft2, irfft2
    def rgba(b, o): i, p = I.index(b, o); c = I.order(p)[i].astype('f4'); c[..., :3] *= np.clip(c[..., 3:]/128, 0, 1); return c
    def look(a, t, m=None):
        h, w = t.shape[:2]; H, W = a.shape[:2]; m = np.ones((h, w), 'f4') if m is None else m; q = (H, W); s = 0; F = lambda x: rfft2(x[::-1, ::-1], q); M = F(m)
        for c in range(4): s = s + irfft2(rfft2(a[..., c]**2)*M - 2*rfft2(a[..., c])*F(m*t[..., c]), q) + (m*t[..., c]**2).sum()
        return s[h-1:, w-1:]/(m.sum()*4)
    img = lambda n, o=None: (lambda b: rgba(b, b.index(b'IMGD\0\1\0\0') if o is None else o))(bytes(OLD.read(n))); z = img('field2d/jp/zz0command.2dd'); small = {n: z[y:y+16, 214:230] for n, y in (('A', 160), ('Y', 177), ('B', 194), ('X', 211))}
    pg = img('msn/jp/AL00_SKATE_01.bar', 0x4df70); T = {'X': pg[288:308, 316:337], 'B': pg[342:362, 316:337], 'Y': pg[342:362, 340:361], 'A': pg[342:362, 363:384]}; yy, xx = np.mgrid[0:20, 0:21]; mk = ((((xx - 10)/9)**2 + ((yy - 9)/8)**2) < 1).astype('f4')
    pad = pg[340:380, 178:216]      # the cross of the controller drawn there; its four small buttons lie beside it
    tags = {'AL14_MS_K': [(30, 80, 24, 11, 'tag', 'L2'), (353, 80, 26, 11, 'tag', 'R2'), (214, 211, 24, 11, 'tag', 'L2')], 'LM02_MS102': [(292, 193, 47, 50, 'round', 'A'), (119, 178, 40, 39, 'round', 'A')], 'LM01_MS201': [(290, 191, 48, 50, 'round', 'X')], 'LM03_MS301': [(333, 194, 29, 30, 'round', 'Y')], 'LM09_MS401': [(367, 191, 47, 50, 'round', 'A')], 'PO06_MS101.': [(357, 128, 31, 31, 'round', 'X')], 'PO06_MS101_FREE': [(372, 128, 30, 31, 'round', 'X')], 'PO07_MS201': [(353, 149, 36, 37, 'round', 'X')], 'PO08_MS301': [(357, 204, 21, 20, 'round', 'X')], 'TR02_MS102': [(269, 77, 19, 11, 'tag', 'L1'), (293, 77, 19, 11, 'tag', 'L2'), (382, 77, 19, 11, 'tag', 'R1'), (405, 77, 19, 11, 'tag', 'R2')]}; pics = {}; files = set(); log = []; H = {K.h32(n): n for n in K.names()}
    def work(n, b, disc):
        for m in re.finditer(b'IMGD\0\1\0\0', b):
            o = m.start(); w, h = struct.unpack_from('<HH', b, o + 0x1C)
            if struct.unpack_from('<H', b, o + 0x26)[0] != 0x13 or struct.unpack_from('<I', b, o + 0x14)[0] != 1024 or min(w, h) < 128: continue
            k = mark(b, o)
            if k not in pics:
                a = rgba(b, o); L = []; page = (w, h) == (512, 512); note = {}
                if page:
                    sc = {q: look(a, t, mk) for q, t in T.items()}; best = np.min(list(sc.values()), 0)
                    while best.min() < 100: y, x = map(int, np.unravel_index(best.argmin(), best.shape)); q = min(sc, key=lambda q: sc[q][y, x]); L.append([x, y, 21, 20, 'round', q]); note[q, x, y] = round(float(best[y, x])); best[max(0, y-12):y+12, max(0, x-14):x+14] = 1e9
                    s = look(a, pad); y, x = map(int, np.unravel_index(s.argmin(), s.shape)); note['pad', x, y] = round(float(s.min()))
                    if s.min() < 100: L += [[x - 178 + u, y - 340 + v, 9, 9, 'round', q] for q, u, v in (('X', 267, 344), ('Y', 257, 356), ('A', 278, 356), ('B', 267, 367))]
                    L += [list(t) for q, t_ in tags.items() if q in n and all(abs(t[0] - l[0]) + abs(t[1] - l[1]) > 6 for t in t_ for l in L) for t in t_]
                else:
                    for q, t in small.items():
                        s = look(a, t); y, x = np.unravel_index(s.argmin(), s.shape); note[q, int(x), int(y)] = round(float(s.min()))
                        if s.min() < 330: L.append([int(x), int(y), 15, 16, 'round', q])
                pics[k] = L; log.append((n, hex(o), len(L), note))
            if pics[k] and disc: files.add(n)
    for n in sorted(K.names()):
        if KIND.fullmatch(n): work(n, bytes(K.read(n)), True)
    for p in () if SET else ('German_RevFinal', 'Title_RevFinal', 'GermanBattle1_RevFinal', 'GermanMap_RevFinal', 'GermanBattle2_RevFinal', 'German_RevUndubFinal'):
        b = PA.load(PA.D + p + '.kh2patch')
        for e in PA.entries(b):
            if (n := H.get(e[0])) and KIND.fullmatch(n): work(n, bytes(b[e[1]:e[1]+e[2]]), False)
    json.dump(({k: v for k, v in pics.items() if v}, sorted(files)), open(AUTO, 'w'), indent=0); [print(*l) for l in log if l[2] or min(l[3].values(), default=999) < 700]; print(len(pics), 'pictures', sum(map(bool, pics.values())), 'with buttons', len(files), 'files')
def show():
    import x_two as T
    rows = []; todo = {}
    def put(L):
        H = max(a.shape[0] for a in L); r = np.concatenate([np.pad(a, ((0, H - a.shape[0]), (0, 6), (0, 0))) for a in L], 1); rows.append(r)
    line = []; wide = 0
    for n in tuple(x for x in FONTS if 'info' not in x) + tuple(FILES):
        b = bytes(K.read(n)); d = fix(n, b)
        for o in [m.start() for m in re.finditer(b'IMGD\0\1\0\0', b)]:
            if n in FONTS: line.append(np.repeat(np.repeat(np.concatenate([I.rgb(*I.index(x, o)) for x in (b, d)], 1)[:, 80:], 3, 0), 3, 1)); put(line); line = []; continue
            if not PICS.get(mark(b, o)) or (n.startswith('obj') and 'TT010.' not in n and 'EX370' not in n) or 'FREE' in n: continue
            v = I.rgb(*I.index(d, o)); a = v if v.shape[0] == 512 else np.concatenate([v[-128:, -256:]]); a = a[60:430] if len(a) == 512 else a
            if wide + a.shape[1] > 1600: put(line); line, wide = [], 0
            line.append(a); wide += a.shape[1] + 6
    put(line); W = max(r.shape[1] for r in rows); T.png('build/x_buttons2.png', np.concatenate([np.pad(r, ((0, 6), (0, W - r.shape[1]), (0, 0))) for r in rows], 0)); rows, line, wide = [], [], 0
    for n in ['msg/jp/fontimage.bar'] + list(PLACES):
        b = bytes(K.read(n)); d = fix(n, b); assert len(d) == len(b)
        if n.startswith('msg'): o0 = b.index(b'icon') + 4; o = struct.unpack_from('<I', b, o0)[0]; g = lambda x: I.rgb(np.frombuffer(x, 'u1', 40960, o).reshape(160, 256), np.frombuffer(x, 'u1', 1024, o + 40960).reshape(256, 4)); put([np.repeat(np.repeat(g(x)[70:98, :192], 3, 0), 3, 1) for x in (b, d)]); continue
        for o in sorted({l[0] for l in PLACES[n]}):
            u, v = (I.rgb(*I.index(x, o)) for x in (b, d)); L = [l for l in PLACES[n] if l[0] == o]
            far = np.abs(u.astype(int) - v).max(2); 
            for l in L: far[max(0, l[2]-2):l[2]+l[4]+3, max(0, l[1]-2):l[1]+l[3]+3] = 0
            todo[n, o] = int(far.max()), int((far > 24).sum()); 
            for l in L if len(L) < 6 or n.startswith('file') else L[:5]:
                y, x = max(0, l[2] - 3), max(0, l[1] - 3); c = [np.repeat(np.repeat(w[y:y+l[4]+7, x:x+l[3]+7], 3, 0), 3, 1) for w in (u, v)]; a = np.concatenate(c, 1)
                if wide + a.shape[1] > 1500: put(line); line, wide = [], 0
                line.append(a); wide += a.shape[1] + 6
    put(line); W = max(r.shape[1] for r in rows); T.png('build/x_buttons.png', np.concatenate([np.pad(r, ((0, 6), (0, W - r.shape[1]), (0, 0))) for r in rows], 0)); print('elsewhere changed, worst:', sorted(todo.items(), key=lambda t: -t[1][1])[:8])
if __name__ == '__main__': os.chdir(HERE); {'find': find, 'find2': find2, 'show': show}[sys.argv[1]]()
