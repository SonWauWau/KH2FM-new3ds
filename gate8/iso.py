"""what is on another ISO of the game? usage: iso.py ISO : files of the disc, and its movies against those of our disc (nothing is changed)"""
import sys,struct,os,hashlib; sys.path[:0]=[os.path.expanduser('~/kh2-3ds/gate3')]; import kh2fs as K
def root(f):
    f.seek(16*2048); v=f.read(2048); assert v[1:6]==b'CD001','no ISO 9660'; lba,n=struct.unpack_from('<I',v,158)[0],struct.unpack_from('<I',v,166)[0]; f.seek(lba*2048); d=f.read(n); i=0; R={}
    while i<len(d):
        l=d[i]
        if not l: i=(i//2048+1)*2048; continue
        nm=d[i+33:i+33+d[i+32]].split(b';')[0].decode('ascii','replace'); a,s=struct.unpack_from('<I',d,i+2)[0],struct.unpack_from('<I',d,i+10)[0]
        if len(nm)>1: R[nm]=(a*2048,s)
        i+=l
    return R
def table(f,at,n):
    f.seek(at); b=f.read(n); return [struct.unpack_from('<IHHII',b,4+16*k) for k in range(struct.unpack_from('<I',b)[0])]
if __name__=='__main__':
    f=open(sys.argv[1],'rb'); g=open(K.ISO,'rb'); R=root(f); O=root(g); names={K.h32(l.strip()):l.strip() for l in open(K.NAMES,encoding='utf-8') if l.strip()}
    print('size',os.path.getsize(sys.argv[1]),'volume',(f.seek(16*2048+40),f.read(32))[1])
    for n in sorted(set(R)|set(O)): print('  %-14s here %s  our disc %s'%(n,R.get(n),O.get(n)))
    ours={(h,c):(off,l) for h,c,_,off,l in table(g,*O['OVL.IDX'])}
    for h,c,_,off,l in table(f,*R['OVL.IDX']):
        f.seek(R['OVL.IMG'][0]+off*2048); a=f.read(l)
        if a[:4]!=b'\0\0\1\xba': continue
        o=ours.get((h,c)); s='not on our disc'
        if o: g.seek(O['OVL.IMG'][0]+o[0]*2048); b=g.read(o[1]); s='THE SAME to the byte' if a==b else 'DIFFERENT (ours %d bytes)'%len(b)
        print('  movie %-22s %10d bytes: %s'%(names.get(h,'%08x'%h),l,s),flush=True)
