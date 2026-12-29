"""reads the owner's own .kh2patch files (folder "KH 2FM Deutsch patch"). Nothing is run from there and nothing is changed.
usage: patch.py            what is in each file"""
import struct, sys, os, glob, collections, mmap
import numpy as np
sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3'))
D = '/home/YOU/KDH2 new 3ds port/KH 2FM Deutsch patch/'
G = bytes([164,28,107,129,48,13,35,91,92,58,167,222,219,244,115,90,160,194,112,209,40,72,170,114,98,181,154,124,124,32,224,199,34,32,114,204,38,198,188,128,45,120,181,149,219,55,33,116,6,17,181,125,239,137,72,215,1,167,110,208,110,238,124,204])[::-1]
X = bytes([0x58, 0x0c, 0xdd, 0x59, 0xf7, 0x24, 0x7f, 0x4f])[::-1]
def load(f):
    b = np.fromfile(f, 'u1')
    if bytes(b[:4]) == b'KH2P': return b
    for key in (G, X):
        for p in range(len(key)):
            if bytes(b[i] ^ key[(p + i) % len(key)] for i in range(4)) == b'KH2P':
                k = np.frombuffer(key, 'u1'); return b ^ np.resize(np.roll(k, -p), len(b))
    raise SystemExit('unknown key: ' + f)
def text(b, o): r = bytes(b[o:o+2000]); return r[:r.find(b'\0')].decode('utf-8', 'replace')
def entries(b):
    """hash of the name, first byte, bytes in the patch, bytes when unpacked, archive it belongs to, other file it stands for, packed, new"""
    o = struct.unpack('<I', bytes(b[8:12]))[0]; n = struct.unpack('<I', bytes(b[o:o+4]))[0]; return [struct.unpack_from('<8I', bytes(b[o+4+92*k:o+36+92*k])) for k in range(n)]
def notes(b):
    a = struct.unpack('<I', bytes(b[4:8]))[0]; lines = bytes(b[16:struct.unpack('<I', bytes(b[8:12]))[0]]); return [x.decode('utf-8', 'replace') for x in lines.split(b'\0') if len(x) > 3]
def patches(): return {os.path.basename(f)[:-9]: load(f) for f in sorted(glob.glob(D + '*.kh2patch'))}
if __name__ == '__main__':
    import kh2fs as K
    names = {K.h32(l.strip()): l.strip() for l in open(K.NAMES, encoding='utf-8') if l.strip()}; byhash = {}
    for (a, c), e in K.idx.items(): byhash.setdefault(a, []).append(e)
    for f, b in patches().items():
        E = entries(b); print('==', f, '|', ' / '.join(notes(b))); c = collections.Counter(); size = collections.Counter(); miss = 0; ex = {}
        for h, o, cs, us, parent, link, packed, new in E:
            n = names.get(h, '?'); d = '?' if n == '?' else '/'.join(n.split('/')[:2 if n.count('/') > 1 else 1]) + (' .' + n.split('.')[-1] if '/' not in n else ''); c[d] += 1; size[d] += cs; ex.setdefault(d, []).append(n if n != '?' else '%08x' % h); miss += h not in byhash
        print('  %d files, %.1f MB, not on our disc: %d, packed %d, links %d, new %d, archives %s' % (len(E), sum(e[2] for e in E)/1e6, miss, sum(e[6] != 0 for e in E), sum(e[5] != 0 for e in E), sum(e[7] != 0 for e in E), dict(collections.Counter(names.get(e[4], hex(e[4])) for e in E).most_common(5))))
        for d, k in c.most_common(25): print('   %5d %8.1f MB  %-22s %s' % (k, size[d]/1e6, d, ' '.join(ex[d][:3])[:110]))
