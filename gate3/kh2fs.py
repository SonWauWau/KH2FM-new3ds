"""reads files straight out of the owner's ISO: KH2.IDX/KH2.IMG, BAR archives. Nothing is changed or downloaded."""
import struct, os, re
ISO = os.environ.get('KH2ISO') or '/home/YOU/KDH2 new 3ds port/KH2FM_clean.iso.iso'      # KH2ISO: another disc, for looking at it
R = os.path.expanduser('~/kh2-3ds/')
NAMES = R + 'external/OpenKh/OpenKh.Kh2/resources/kh2idx.txt'
_f = open(ISO, 'rb')
def rd(o, n): _f.seek(o); return _f.read(n)
def _root():
    r = rd(16*2048, 2048)[156:190]; lba, n = struct.unpack('<I', r[2:6])[0], struct.unpack('<I', r[10:14])[0]; b = rd(lba*2048, n); d = {}; i = 0
    while i < n:
        L = b[i]
        if L == 0: i = (i//2048+1)*2048; continue
        e = b[i:i+L]; nm = e[33:33+e[32]]
        if nm not in (b'\0', b'\1') and not e[25] & 2: d[nm.decode('ascii').split(';')[0]] = (struct.unpack('<I', e[2:6])[0]*2048, struct.unpack('<I', e[10:14])[0])
        i += L
    return d
root = _root()
def h32(t):
    c = 0xffffffff
    for x in t.encode():
        c ^= x << 24
        for _ in range(8): c = ((c << 1) ^ 0x4C11DB7 if c & 0x80000000 else c << 1) & 0xffffffff
    return ~c & 0xffffffff
def h16(t):
    s = 0xffff
    for x in reversed(t.encode()):
        s = (s ^ (x << 8)) & 0xffff
        for _ in range(8): s = ((s << 1) ^ 0x1021 if s & 0x8000 else s << 1) & 0xffff
    return ~s & 0xffff
def decompress(s):
    i = len(s) - 1
    while i > 0 and s[i] == 0: i -= 1
    key = s[i]; n = s[i-1] | s[i-2] << 8 | s[i-3] << 16 | s[i-4] << 24; i -= 5; o = bytearray(n); d = n - 1
    while d >= 0 and i >= 0:
        c = s[i]; i -= 1
        if c == key and i >= 0:
            k = s[i]; i -= 1
            if k > 0 and i >= 0:
                l = s[i] + 3; i -= 1
                while l and d >= 0: o[d] = o[d+k]; d -= 1; l -= 1
            else: o[d] = c; d -= 1
        else: o[d] = c; d -= 1
    return bytes(o)
idx = {}
def _add(b):
    for k in range(struct.unpack_from('<I', b)[0]): a, c, bd, off, ln = struct.unpack_from('<IHHII', b, 4 + 16*k); idx[a, c] = (bd, off, ln)
def _open(e):
    bd, off, ln = e; o = root['KH2.IMG'][0] + off*2048
    return decompress(rd(o, ((bd & 0x3fff) + 1)*2048)) if bd & 0x4000 else rd(o, ln)
_add(rd(*root['KH2.IDX']))
for w in 'al bb ca dc di eh es gumi hb he lk lm mu nm po tr tt wi wm zz'.split():
    n = f'000{w}.idx'
    if (h32(n), h16(n)) in idx: _add(_open(idx[h32(n), h16(n)]))
def has(n): return (h32(n), h16(n)) in idx
def read(n): return _open(idx[h32(n), h16(n)])
def names(): return [l.strip() for l in open(NAMES, encoding='utf-8') if l.strip() and has(l.strip())]
def bar(b):
    assert b[:4] == b'BAR\1', b[:4]; o = []
    for k in range(struct.unpack_from('<I', b, 4)[0]):
        t, dup, nm, off, sz = struct.unpack_from('<HH4sII', b, 16 + 16*k); o.append((t, nm.rstrip(b'\0').decode('latin1'), b[off:off+sz]))
    return o
