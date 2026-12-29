"""the German files of the owner's patch as one file beside the disc: build/game/german.bin + german.idx. Contains game files: never share them.
The game finds every file through KH2.IDX (and one index for each world). german.bin starts with that index, changed: German files get a place behind the end of the disc (sector BASE and up = german.bin).
german.idx: "KH2L", BASE, first sector of KH2.IDX, its sectors, count, then (first sector now, first sector of the same file on the disc) for every file: the converted models are found by the old place"""
import sys, os, struct, subprocess, collections, hashlib
sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate8'), os.path.expanduser('~/kh2-3ds/gate3')]; import patch as P, kh2fs as K, fill as F, buttons
OUT = os.path.expanduser('~/kh2-3ds/build/game/'); BASE = 0x240000; S = 2048; IMG = K.root['KH2.IMG'][0]//S; IDX = K.root['KH2.IDX']
USE = ['German_RevFinal', 'Title_RevFinal', 'GermanBattle1_RevFinal', 'GermanMap_RevFinal', 'GermanBattle2_RevFinal', 'German_RevUndubFinal']      # not WideScreenHack: it replaces the game's program, ours is translated from the owner's
TEXT = {24, 25}                                                       # room titles: picture and how it is shown
MODEL = {4, 5, 6, 7, 11, 14, 15}                                      # room, walls, cameras: if the patch has other ones, ours stay (the converted models belong to them)
names = {K.h32(l.strip()): l.strip() for l in open(K.NAMES, encoding='utf-8') if l.strip()}; say = collections.Counter()
def merge(old, new, nm):
    """our file with the parts of TEXT from the patch; every other part stays where it is"""
    A = [struct.unpack_from('<HH4sII', old, 16 + 16*k) for k in range(struct.unpack_from('<I', old, 4)[0])]; B = {}
    for t, d, n, o, z in [struct.unpack_from('<HH4sII', new, 16 + 16*k) for k in range(struct.unpack_from('<I', new, 4)[0])]: B.setdefault((t, n), new[o:o+z])
    r = bytearray(old); k = 0
    for t, d, n, o, z in A:
        if t in TEXT and (t, n) not in B: say['room titles the patch leaves out'] += 1; continue
        if t in TEXT and B[t, n] != old[o:o+z]:
            x = B[t, n]
            if len(x) > z: r += bytes(-len(r) % 128); o = len(r); r += x
            else: r[o:o+len(x)] = x
            z = len(x)
        struct.pack_into('<HH4sII', r, 16 + 16*k, t, d, n, o, z); k += 1
    struct.pack_into('<I', r, 4, k); return bytes(r)
def parts(b): return {(t, i): hashlib.md5(x).digest() for i, (t, n, x) in enumerate(y for y in K.bar(b) if y[0] in MODEL)}
packer = subprocess.Popen([os.path.expanduser('~/kh2-3ds/build/packer')], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
def pack(d):
    packer.stdin.write(struct.pack('<I', len(d)) + d); packer.stdin.flush(); z = struct.unpack('<I', packer.stdout.read(4))[0]; r = packer.stdout.read(z)
    if z: assert K.decompress(r) == d if len(d) < 200000 or say['checked whole'] < 20 else True; say['checked whole'] += 1
    return r
def main(name='german', USE=USE):
    """name 'original': only the pictures with the buttons of the New 3DS (gate8/buttons.py), nothing else"""
    f = open(OUT + name + '.bin.part', 'wb'); isz = (IDX[1] + S - 1)//S; f.write(bytes(isz*S)); at = isz; now = {}; moved = []
    byhash = collections.defaultdict(list)
    for k in K.idx: byhash[k[0]].append(k)
    def put(d, plain):
        nonlocal at; r = b'' if plain else pack(d); s = r or d; n = (len(s) + S - 1)//S; assert n <= 0x4000; f.write(s + bytes(-len(s) % S)); a = at; at += n; return (n - 1) | (0x4000 if r else 0), BASE + a - IMG, len(d)
    texts = P.load(P.D + 'German_RevFinal.kh2patch') if USE else None; place = {} if not USE else {e[0]: e for e in P.entries(texts)}; other = lambda w: F.text((lambda e: bytes(texts[e[1]:e[1]+e[2]]))(place[K.h32('msg/jp/%s.bar' % w)]))
    for p in USE:
        b = P.load(P.D + p + '.kh2patch')
        for h, o, cs, us, parent, link, packed, new in P.entries(b):
            assert not packed and not link and len(byhash[h]) == 1, hex(h); key = byhash[h][0]; e = K.idx[key]; old = K._open(e); d = bytes(b[o:o+cs]); nm = names.get(h, '%08x' % h)
            for w in F.TEXT:
                if nm == 'msg/jp/%s.bar' % w: d = F.fill(w, old, d, other); say['messages filled in'] += len(F.TEXT[w])
            if nm.startswith('msg/jp/') and not nm.startswith('msg/jp/font'): d, c_ = F.buttons(d); say['names of buttons'] += c_
            e_ = buttons.fix(nm, d); say['pictures with new buttons'] += e_ != d; d = e_
            if d == old: say['the same as on the disc'] += 1; continue
            if p.startswith('GermanMap') and parts(d) != parts(old): say['room kept, only its title taken'] += 1; print('  room kept:', nm); d = merge(old, d, nm)
            if d == old: continue
            now[key] = put(d, not e[0] & 0x4000); moved.append((BASE + at - ((now[key][0] & 0x3fff) + 1), IMG + e[1])); say[p] += 1
    for nm in buttons.every():
        (key,) = byhash[K.h32(nm)]
        if key in now: continue
        e = K.idx[key]; old = K._open(e); d = buttons.fix(nm, bytes(old)); assert d != old and len(d) == len(old), nm; now[key] = put(d, not e[0] & 0x4000); moved.append((BASE + at - ((now[key][0] & 0x3fff) + 1), IMG + e[1])); say['pictures with new buttons'] += 1
    # the indexes: first those of the worlds, then the first one
    def change(t):
        t = bytearray(t); c = 0
        for k in range(struct.unpack_from('<I', t)[0]):
            a, h2, bd, off, ln = struct.unpack_from('<IHHII', t, 4 + 16*k)
            if (a, h2) in now and K.idx[a, h2] == (bd, off, ln): struct.pack_into('<IHHII', t, 4 + 16*k, a, h2, *now[a, h2]); c += 1
        return bytes(t), c
    total = 0; worlds = {}
    for w in 'al bb ca dc di eh es gumi hb he lk lm mu nm po tr tt wi wm zz'.split():
        key = K.h32(f'000{w}.idx'), K.h16(f'000{w}.idx')
        if key in K.idx: t, c = change(K._open(K.idx[key])); total += c; worlds[key] = (t, c)
    for key, (t, c) in worlds.items():
        if c: now[key] = put(t, not K.idx[key][0] & 0x4000)
    first = K.rd(*IDX); t, c = change(first); say['index entries'] = total + c; assert len(t) == IDX[1]
    f.seek(0); f.write(t); f.close(); os.replace(OUT + name + '.bin.part', OUT + name + '.bin'); moved.sort()
    open(OUT + name + '.idx', 'wb').write(struct.pack('<4s4I', b'KH2L', BASE, IDX[0]//S, isz, len(moved)) + b''.join(struct.pack('<2I', *m) for m in moved))
    print(dict(say)); print('files', len(now), '%s.bin %.1f MB' % (name, os.path.getsize(OUT + name + '.bin')/1e6), 'sectors', at, 'last sector', hex(BASE + at))
for a in (sys.argv[1:] or ('german', 'original')) if __name__ == '__main__' else (): say.clear(); main(a, USE if a == 'german' else [])
