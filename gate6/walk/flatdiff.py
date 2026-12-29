"""flatdiff.py PC.bin 3DS.bin: the draws of the general layer of one picture, from both sides (FLATDUMP=picture on the PC, flat_PICTURE.bin of the app)"""
import struct, sys
def load(f):
    b=open(f,'rb').read(); nb,nv=struct.unpack_from('<2I',b); sz=(len(b)-8-28*nv-4*nb)//nb; B=[b[8+sz*i:8+sz*(i+1)] for i in range(nb)]; o=8+sz*nb; V=[b[o+28*i:o+28*i+28] for i in range(nv)]; o+=28*nv; return B,V,struct.unpack_from(f'<{nb}I',b,o)
a,c=load(sys.argv[1]),load(sys.argv[2]); print(len(a[0]),len(c[0]),'draws',len(a[1]),len(c[1]),'corners')
for i,(x,y) in enumerate(zip(a[0],c[0])):
    if x!=y: print('draw',i,x.hex(),y.hex())
print('textures', sum(x!=y for x,y in zip(a[2],c[2])), 'differ'); n=0
for i,(x,y) in enumerate(zip(a[1],c[1])):
    if x!=y:
        n+=1
        if n<8: print('corner',i,struct.unpack('<6f4B',x),struct.unpack('<6f4B',y))
print(n,'corners differ')
