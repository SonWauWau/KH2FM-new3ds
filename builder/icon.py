"""our own icon for the Windows program: a small box with an arrow into it. icon.py OUT.ico"""
import sys, struct, zlib, numpy as np
def draw(n):
    k = 4; y, x = (np.mgrid[0:n*k, 0:n*k] + .5)/(n*k); r = .2; d = np.hypot(np.maximum(abs(x - .5) - .5 + r, 0), np.maximum(abs(y - .5) - .5 + r, 0)) <= r - .01
    c = np.zeros((n*k, n*k, 4)); c[d] = (24, 32, 78, 255); c[d & (y > .5)] = (32, 46, 110, 255)
    tray = d & (((abs(x - .5) < .32) & (y > .70) & (y < .80)) | ((abs(abs(x - .5) - .27) < .05) & (y > .55) & (y < .80))); arrow = ((abs(x - .5) < .06) & (y > .18) & (y < .45)) | ((y > .42) & (y < .62) & (abs(x - .5) < (.62 - y)*.95)); c[tray] = (190, 205, 255, 255); c[arrow] = (255, 214, 92, 255)
    return c.reshape(n, k, n, k, 4).mean((1, 3)).round().astype('u1')
def png(a): d = lambda t, x: struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x)); n = len(a); return b'\x89PNG\r\n\x1a\n' + d(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + d(b'IDAT', zlib.compress(b''.join(b'\0' + r.tobytes() for r in a), 9)) + d(b'IEND', b'')
def bmp(a): n = len(a); return struct.pack('<IiiHHIIiiII', 40, n, 2*n, 1, 32, 0, 0, 0, 0, 0, 0) + a[::-1, :, [2, 1, 0, 3]].tobytes() + bytes(((n + 31)//32*4)*n)
S = [16, 24, 32, 48, 256]; B = [png(draw(n)) if n == 256 else bmp(draw(n)) for n in S]; o = 6 + 16*len(S); h = struct.pack('<3H', 0, 1, len(S))
for n, b in zip(S, B): h += struct.pack('<4B2H2I', n % 256, n % 256, 0, 0, 1, 32, len(b), o); o += len(b)
open(sys.argv[1], 'wb').write(h + b''.join(B))
