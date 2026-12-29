"""The PS2's sound program (LIBSSL.IRX of the owner's disc): parts, places to be moved, the functions it needs from the system"""
import sys,struct,os; sys.path[:0]=[os.path.expanduser('~/kh2-3ds/gate3')]
def load(n='LIBSSL.IRX'):
    import kh2fs as K
    lsnoff,size=K.root[n] if not callable(K.root) else K.root()[n]
    with open(K.ISO,'rb') as f: f.seek(lsnoff); return f.read(size)
def parse(b,base=0):
    e=struct.unpack_from('<HHIIIIIHHHHHH',b,16); phoff,shoff=e[4],e[5]; phn=e[9]; shn=e[11]; ph=[struct.unpack_from('<8I',b,phoff+32*i) for i in range(phn)]; sh=[struct.unpack_from('<10I',b,shoff+40*i) for i in range(shn)]
    seg=[p for p in ph if p[0]==1][0]; img=bytearray(seg[5]); img[:seg[4]]=b[seg[1]:seg[1]+seg[4]]; rel=[]
    for s in sh:
        if s[1]==9: rel+= [struct.unpack_from('<II',b,s[4]+8*i) for i in range(s[5]//8)]
    hi=[]
    W=lambda o: struct.unpack_from('<I',img,o)[0]
    def P(o,v): struct.pack_into('<I',img,o,v&0xffffffff)
    for k,(o,i) in enumerate(rel):
        t=i&0xff; w=W(o)
        if t==2: P(o,w+base)
        elif t==4: P(o,(w&0xfc000000)|((w&0x3ffffff)+(base>>2))&0x3ffffff)
        elif t==5: hi.append(o)
        elif t==6:
            lo=(w&0xffff); lo=lo-0x10000 if lo&0x8000 else lo
            for h in hi: wh=W(h); a=((wh&0xffff)<<16)+lo+base; P(h,(wh&0xffff0000)|(((a+0x8000)>>16)&0xffff))
            hi=[]; P(o,(w&0xffff0000)|((lo+base)&0xffff))
        else: raise SystemExit(f'reloc {t}')
    iop=[p for p in ph if p[0]==0x70000080]; info=struct.unpack_from('<6I',b,iop[0][1]) if iop else None
    return img,e,seg,rel,info
def imports(img):
    out=[]; o=0
    while o<len(img)-20:
        if struct.unpack_from('<I',img,o)[0]==0x41e00000:
            ver,=struct.unpack_from('<I',img,o+8); name=img[o+12:o+20].rstrip(b'\0').decode('latin1'); q=o+20; fs=[]
            while struct.unpack_from('<I',img,q)[0]: j,l=struct.unpack_from('<II',img,q); fs.append((q,l&0xffff)); q+=8
            out.append((name,hex(ver),fs)); o=q
        o+=4
    return out
if __name__=='__main__':
    n=sys.argv[1] if len(sys.argv)>1 else 'LIBSSL.IRX'; b=load(n); img,e,seg,rel,info=parse(b); print(n,len(b),'image',hex(len(img)),'file part',hex(seg[4]),'entry',hex(e[3]),'relocs',len(rel),'info',[hex(x) for x in info] if info else None)
    for name,ver,fs in imports(img): print(name,ver,[i for _,i in fs])
