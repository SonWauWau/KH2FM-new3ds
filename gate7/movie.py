"""The game's movies (MPEG-2 on the owner's disc, OVL.IMG) -> build/game/movies.bin + movies.idx for the app: every picture 320 x 240 as ETC1 blocks, the sound as 48000 samples a second. movie.py list | movie.py all"""
import sys,struct,subprocess,os; sys.path[:0]=['/home/YOU/kh2-3ds/gate3']; import kh2fs as K
FF="/mnt/c/Program Files/TRCCCAP/ffmpeg.exe"
def entries():
    b=K.rd(*K.root['OVL.IDX']); o=K.root['OVL.IMG'][0]; L=[struct.unpack_from('<IHHII',b,4+16*k) for k in range(struct.unpack_from('<I',b)[0])]
    return [(h,c,o+off*2048,n) for h,c,_,off,n in L if K.rd(o+off*2048,4)==b'\0\0\1\xba']
def packets(at,n):
    """PES packets of a program stream: (stream, time, data)"""
    f=open(K.ISO,'rb'); f.seek(at); b=f.read(n); i=0
    while i+4<=len(b):
        if b[i:i+3]!=b'\0\0\1': i+=1; continue
        s=b[i+3]
        if s==0xBA: i+=14+(b[i+13]&7); continue
        if s==0xB9: return
        l=struct.unpack_from('>H',b,i+4)[0]; p=b[i+6:i+6+l]
        if s==0xBD or 0xE0<=s<0xF0: h=p[2]; yield s,p[3+h:]
        i+=6+l
def split(at,n):
    v=bytearray(); a=bytearray()
    for s,d in packets(at,n):
        if s==0xBD: a+=d[4:]
        else: v+=d
    return bytes(v),bytes(a)
def at3wav(a,rate=48000):
    """ATRAC3, two channels of 192 bytes, as a WAV that ffmpeg can read"""
    a=a[:len(a)//384*384]; x=struct.pack('<HIHHHH',1,2048,0,0,1,0); fmt=struct.pack('<HHIIHHH',0x270,2,rate,rate*384//1024,384,0,len(x))+x
    return b'RIFF'+struct.pack('<I',4+8+len(fmt)+8+len(a))+b'WAVEfmt '+struct.pack('<I',len(fmt))+fmt+b'data'+struct.pack('<I',len(a))+a
NAMES='ena hca hcb lop mea me2 me3 me4 me6 opn sec sec2'.split(); REC=33792
def disc0(to):
    """the disc up to KH2.IMG without the movies -> to; to's folder gets disc.idx: 'KD01', where disc.1 begins, count, then (first sector, sectors) of what is left out"""
    end=K.root['KH2.IMG'][0]; H=sorted((at//2048,(n+2047)//2048) for h,c,at,n in entries()); at=0; f=open(K.ISO,'rb'); o=open(to,'wb')
    for a,n in H+[(end//2048,0)]:
        f.seek(at); left=a*2048-at; assert left>=0
        while left: b=f.read(min(left,1<<24)); o.write(b); left-=len(b)
        at=(a+n)*2048
    o.close(); open(os.path.join(os.path.dirname(to),'disc.idx'),'wb').write(struct.pack('<4sII',b'KD01',end//2048,len(H))+b''.join(struct.pack('<II',*x) for x in H)); print(os.path.getsize(to),'bytes,',len(H),'movies left out')
def convert(out='/home/YOU/kh2-3ds/build/game/'):
    """movies.bin: records of one picture and its sound; movies.idx: 'KM01', count, then name[8], first record, pictures"""
    L='/mnt/c/Users/YOU/kh2_test/movie/'; C='C:\\Users\\YOU\\kh2_test\\movie\\'; os.makedirs(L,exist_ok=True); E={(h,c):(at,n) for h,c,at,n in entries()}; idx=[]; first=0; holes=[]
    with open(out+'movies.bin.part','wb') as f:
        for nm in NAMES:
            p=f'zmovie/fm/{nm}.pss'; at,n=E[K.h32(p),K.h16(p)]; holes.append((at//2048,(n+2047)//2048)); v,a=split(at,n); open(L+'v.m2v','wb').write(v); open(L+'a.wav','wb').write(at3wav(a)); q=[FF,'-nostdin','-v','error','-y']
            subprocess.run(q+['-i',C+'a.wav','-f','s16le','-ar','48000',C+'a.pcm'],stdin=subprocess.DEVNULL,check=True)
            d=subprocess.Popen(q+['-f','mpegvideo','-i',C+'v.m2v','-vf','scale=320:204:flags=lanczos,crop=320:200','-f','rawvideo','-pix_fmt','rgb24','pipe:1'],stdin=subprocess.DEVNULL,stdout=subprocess.PIPE); e=subprocess.run([out+'etcenc',L+'a.pcm'],stdin=d.stdout,stdout=f,stderr=subprocess.PIPE,check=True); d.wait(); f.flush()
            k=int(e.stderr.split()[0]); want=v.count(b'\0\0\1\0'); print(nm,k,'pictures, the disc says',want,'sound',round(len(a)/384*1024/48000,1),'s',flush=True); assert abs(k-want)<=2 and f.tell()==(first+k)*REC; idx.append((nm,first,k)); first+=k
    os.replace(out+'movies.bin.part',out+'movies.bin'); open(out+'movies.idx','wb').write(struct.pack('<4sI',b'KM01',len(idx))+b''.join(struct.pack('<8sII',a.encode(),b,c) for a,b,c in idx))
    for x in ('v.m2v','a.wav','a.pcm'): os.remove(L+x)
if __name__=='__main__' and sys.argv[1]=='list':
    for h,c,at,n in entries():
        v,a=split(at,min(n,6<<20)); w,hh=v[4]<<4|v[5]>>4,(v[5]&15)<<8|v[6]; print(f'{h:08x} {c:04x} {n>>20} MB, {w} x {hh}, rate code {v[7]&15}, aspect {v[7]>>4}, sound:',a[:4],struct.unpack_from('<I',a,4)[0],[hex(x) for x in struct.unpack_from('<6I',a,8)],a[32:36],struct.unpack_from('<I',a,36)[0])
if __name__=='__main__' and sys.argv[1]=='all': convert()
if __name__=='__main__' and sys.argv[1]=='disc0': disc0(sys.argv[2])
