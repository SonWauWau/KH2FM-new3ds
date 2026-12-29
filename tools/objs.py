"""the game's list of characters in a memory dump. usage: objs.py DUMP"""
import sys, struct
b = open(sys.argv[1], 'rb').read(); u = lambda a: struct.unpack_from('<I', b, a)[0] if a < 0x2000000 - 4 else 0xBAD
p = u(0x1D50000 - 29280); n = 0
while p and n < 60:
    if p >= 0x2000000: print('BAD NODE %x' % p); break
    e = u(p + 8); nm = b[e + 8:e + 40].split(b'\0')[0] if e < 0x2000000 else b'?'
    print('%x vt %x self %x entry %x %s next %x +588 %x +12 %x' % (p, u(p), u(p + 4), e, nm, u(p + 2228), u(p + 1416), u(p + 12))); p = u(p + 2228); n += 1
