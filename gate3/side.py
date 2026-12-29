import zlib,struct,numpy as np,sys,conv,kh2tex as T
def rd(f):
    b=open(f,'rb').read(); i=8; z=b''
    while i<len(b):
        n,=struct.unpack_from('>I',b,i); t=b[i+4:i+8]; d=b[i+8:i+8+n]; i+=12+n
        if t==b'IHDR': w,h,_,ct=struct.unpack_from('>IIBB',d)
        if t==b'IDAT': z+=d
    c=4 if ct==6 else 3; return np.frombuffer(zlib.decompress(z),'u1').reshape(h,1+c*w)[:,1:].reshape(h,w,c)[...,:3]
if __name__=='__main__': T.png(conv.O+'v.png',np.concatenate([rd(conv.O+x) for x in sys.argv[1:]],1))
