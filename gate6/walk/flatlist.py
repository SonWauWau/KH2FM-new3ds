"""flatlist.py FILE: the draws of the general layer of one picture (FLATDUMP=picture on the PC, flat_PICTURE.bin of the app), in words"""
import struct, sys
b=open(sys.argv[1],'rb').read(); nb,nv=struct.unpack_from('<2I',b); sz=(len(b)-8-28*nv-4*nb)//nb; o=8+sz*nb; F=['source','picture','0']; C=['source alpha','picture alpha','fixed']
for i in range(nb):
    q=b[8+sz*i:8+sz*i+sz]; k=q[0]; first,n,tex=struct.unpack_from('<IIi',q,4); lin,ru,rv,tcc,bl,zw,col,al,fog,tfx,A,B,Cc,D,fix,at,ar,zt=q[16:34]; fc,=struct.unpack_from('<I',q,36); V=[struct.unpack_from('<6f4B',b,o+28*j) for j in range(first,first+n)]
    if k: print(i,['','GLOW','KEEP'][k]); continue
    xs=[v[0] for v in V]; ys=[v[1] for v in V]; t={-1:'plain',-2:'PICTURE',-3:'KEPT',-4:'LAST PICTURE',-5:'HALF PICTURE'}.get(tex,f'tex {tex}'); cs=sorted({v[6:10] for v in V})
    print(i,t,f'{n//3} tri x {min(xs):.0f}..{max(xs):.0f} y {min(ys):.0f}..{max(ys):.0f}', f'({F[A]} - {F[B]}) * {C[Cc]}{fix if Cc==2 else ""} + {F[D]}' if bl else 'solid', f'tfx {tfx} tcc {tcc}', f'alpha test {at} {ar}' if at!=1 else '', f'z {zt}{" writes z" if zw else ""}', '' if col else 'NO COLOUR', '' if al else 'no alpha', f'fog {fc:x}' if fog else '', 'colours', cs[:2], '..', cs[-1])
