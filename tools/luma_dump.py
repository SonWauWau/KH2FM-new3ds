#!/usr/bin/env python3
"""Reads crash reports of Luma3DS (luma/dumps/arm11/*.dmp): which app, where, which address. usage: luma_dump.py FILE..."""
import struct,sys
T=['FIQ','undefined instruction','prefetch abort','data abort']
for f in sys.argv[1:]:
    d=open(f,'rb').read(); m=struct.unpack_from('<10I',d,0); assert m[0]==0xdeadc0de,f; _,_,ver,proc,typ,total,rs,cs,ss,ad=m; h=40
    r=struct.unpack_from('<%dI'%(rs//4),d,h); code=d[h+rs:h+rs+cs]; st=d[h+rs+cs:h+rs+cs+ss]; ex=d[h+rs+cs+ss:h+rs+cs+ss+ad]
    print(f'{f[-6:-4]} core {proc>>16} {T[typ]} pc {r[15]:x} lr {r[14]:x} sp {r[13]:x} status {r[17]:x} address {r[19]:x}; stack dumped {ss} bytes; app {ex[:8]!r} {ex[8:16][::-1].hex()}\n   code before pc: {code.hex()}')
