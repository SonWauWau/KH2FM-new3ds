"""Extract the small program files (not KH2.IMG / OVL.IMG) from the owner's ISO, plus the code overlays inside OVL.IMG."""
import sys, struct, os, hashlib
iso, out = sys.argv[1:3]
f = open(iso, 'rb')
def rd(o, n):
    f.seek(o); b = f.read(n); assert len(b) == n; return b
files = {}
def ls(lba, n, p=''):
    b = rd(lba*2048, n); i = 0
    while i < n:
        L = b[i]
        if L == 0: i = (i//2048+1)*2048; continue
        e = b[i:i+L]; l, = struct.unpack('<I', e[2:6]); s, = struct.unpack('<I', e[10:14]); nm = e[33:33+e[32]]
        if nm not in (b'\0', b'\1'):
            nm = nm.decode('ascii').split(';')[0]
            assert '/' not in nm and '..' not in nm
            if e[25] & 2: ls(l, s, p+nm+'/')
            else: files[p+nm] = (l*2048, s)
        i += L
r = rd(16*2048, 2048)[156:190]
ls(struct.unpack('<I', r[2:6])[0], struct.unpack('<I', r[10:14])[0])
for k, (o, s) in files.items():
    if s > 100 << 20: continue
    p = os.path.join(out, k); os.makedirs(os.path.dirname(p), exist_ok=True)
    d = rd(o, s); open(p, 'wb').write(d)
    print(f'{s:>9}  {hashlib.sha256(d).hexdigest()}  {k}')
