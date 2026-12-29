#!/usr/bin/env python3
"""rights.py CIA: may the app do on the 2DS what it does? The emulator does not check that. Reads the rights in the finished file: memory of the sound chip, services."""
import struct, sys
al = lambda x: (x + 63) & ~63
d = open(sys.argv[1], 'rb').read(); hdr, _, _, cert, tik, tmd = struct.unpack_from('<IHHIII', d); o = al(hdr) + al(cert) + al(tik) + al(tmd); assert d[o + 0x100:o + 0x104] == b'NCCH'; x = o + 0x200
caps = struct.unpack_from('<28I', d, x + 0x370); services = [d[x + 0x250 + 8*i:x + 0x258 + 8*i].rstrip(b'\0').decode() for i in range(34)]
m = [c & 0xFFFFF for c in caps if c >> 21 == 0b11111111100]; area = list(zip(m[::2], m[1::2])); ok = any(a <= 0x1FF00 and b >= 0x1FF80 for a, b in area)
print('mapped:', ' '.join(f'{a << 12:x}-{b << 12:x}' for a, b in area) or 'nothing', '| sound chip:', 'yes' if ok else 'NO', '| core 1 limit in the file: %x' % struct.unpack_from('<H', d, x + 0x210)[0])
need = ['dsp::DSP', 'csnd:SND', 'fs:USER', 'gsp::Gpu', 'hid:USER', 'APT:U', 'cfg:u', 'ptm:u', 'ir:rst']; gone = [n for n in need if n not in services]
if gone: print('services missing:', gone)
sys.exit(not ok or bool(gone))
