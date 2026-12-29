"""every picture (IMGD) of the 2D files: contact sheets build/ui/*.png; repeated ones once. usage: x_imgd.py [part of names...]"""
import os,sys,struct,hashlib,json,re,numpy as np; os.chdir(os.path.expanduser('~/kh2-3ds')); sys.path[:0]=['gate3']; import kh2fs as K
def uns8(d,w,h):
    s=np.frombuffer(d,'u1',w*h); y,x=np.mgrid[0:h,0:w]; bl=(y&~15)*w+(x&~15)*2; sw=(((y+2)>>2)&1)*4; py=(((y&~3)>>1)+(y&1))&7; cl=py*w*2+((x+sw)&7)*4; by=((y>>1)&1)+((x>>2)&2); return s[np.clip(bl+cl+by,0,w*h-1)]
B32=np.array([[0,1,4,5,16,17,20,21],[2,3,6,7,18,19,22,23],[8,9,12,13,24,25,28,29],[10,11,14,15,26,27,30,31]]); B4=np.array([[0,2,8,10],[1,3,9,11],[4,6,12,14],[5,7,13,15],[16,18,24,26],[17,19,25,27],[20,22,28,30],[21,23,29,31]])
C32=np.array([[0,1,4,5,8,9,12,13],[2,3,6,7,10,11,14,15]]); r0=np.array([a+b for b in (0,2,4,6) for a in (0,8,32,40,64,72,96,104)]); r2=np.array([a+b for b in (0,2,4,6) for a in (65,73,97,105,1,9,33,41)]); C4=np.array([r0,r0+16,r2,r2+16,r2+127,r2+143,r0+129,r0+145]); C4=np.concatenate([C4,C4+256])
def place4(w,h):
    """for every point of a swizzled 4 bit picture: which nibble of the data it is"""
    W,H=w//2,h//4; y,x=np.mgrid[0:H,0:W]; pw=max(1,W//64); a=((y//32)*pw+x//64)*2048+B32[(y%32)//8,(x%64)//8]*64+((y%8)//2)*16+C32[y%2,x%8]; m=np.full(a.max()//2048*2048+2048,-1); m[a.ravel()]=np.arange(W*H)
    y,x=np.mgrid[0:h,0:w]; n=((y//128)*max(1,w//128)+x//128)*2048*8+B4[(y%128)//16,(x%128)//32]*512+C4[y%16,x%32]; return m[np.clip(n>>3,0,len(m)-1)]*8+(n&7)
def pic(b,o):
    m,v,do,ds,po,ps=struct.unpack_from('<4sIIIII',b,o); w,h=struct.unpack_from('<HH',b,o+0x1C); psm=struct.unpack_from('<H',b,o+0x26)[0]; fl=b[o+0x3C]; d=b[o+do:o+do+ds]; p=np.frombuffer(b[o+po:o+po+ps],'u1')
    return w,h,psm,fl,d,p.reshape(-1,4) if len(p) else None
def index(b,o):
    w,h,psm,fl,d,p=pic(b,o)
    if psm==0x13: i=uns8(d,w,h) if fl&4 else np.frombuffer(d,'u1',w*h).reshape(h,w)
    elif psm==0x14:
        i=np.frombuffer(d,'u1',w*h//2).reshape(h,w//2); i=np.stack([i&15,i>>4],2).reshape(h,w); i=i.ravel()[np.clip(place4(w,h),0,w*h-1)] if fl&4 else i
    else: return None
    return i,p
def order(p):
    q=p.copy()
    if len(p)==256:
        for k in range(0,256,32): q[k+8:k+16],q[k+16:k+24]=p[k+16:k+24].copy(),p[k+8:k+16].copy()
    return q
def rgb(i,p): c=order(p)[i].astype('f4'); a=np.clip(c[...,3:]/128,0,1); return (c[...,:3]*a+70*(1-a)).astype('u1')
if __name__=='__main__':
    os.makedirs('build/ui',exist_ok=True); seen={}; L=[]; kinds={}
    for n in sorted(K.names()):
        if not any(x in n for x in (sys.argv[1:] or ['.2dd','.2ld'])): continue
        try: b=bytes(K.read(n))
        except Exception as e: print(n,e); continue
        for m in re.finditer(b'IMGD\0\1\0\0',b):
            o=m.start()
            try:
                w,h,psm,fl,d,p=pic(b,o); k=hashlib.md5(d+(p.tobytes() if p is not None else b'')).hexdigest(); kinds[psm,fl]=kinds.get((psm,fl),0)+1
                if k in seen: seen[k].append((n,o)); continue
                seen[k]=[(n,o)]; r=index(b,o)
                if r is None: print('kind',psm,n,o,w,h); continue
                L.append((k,rgb(*r)))
            except Exception as e: print(n,hex(o),e)
    print(kinds,len(L)); pages=[]; W=2048; x=y=rowh=0; cur=np.zeros((2048,W,3),'u1'); idx=[]
    for k,a in sorted(L,key=lambda t:(-t[1].shape[0],-t[1].shape[1])):
        h,w=a.shape[:2]
        if x+w>W: x=0; y+=rowh+4; rowh=0
        if y+h>2048: pages.append(cur); cur=np.zeros((2048,W,3),'u1'); x=y=0; rowh=0
        cur[y:y+h,x:x+w]=a[:2048,:W]; idx.append((len(pages),x,y,w,h,k,seen[k][:200])); x+=w+4; rowh=max(rowh,h)
    pages.append(cur); [T.png(f'build/ui/{i}.png',a) for i,a in enumerate(pages)]; json.dump(idx,open('build/ui/index.json','w')); print(len(pages),'pages')
