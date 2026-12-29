"""our own icon for the Windows program: a small box with an arrow into it. icon.py OUT.ico"""
import sys, struct, zlib
def colour(x, y):
    r = .2; a, b = max(abs(x - .5) - .5 + r, 0), max(abs(y - .5) - .5 + r, 0)
    if a*a + b*b > (r - .01)**2: return (0, 0, 0, 0)
    if (abs(x - .5) < .06 and .18 < y < .45) or (.42 < y < .62 and abs(x - .5) < (.62 - y)*.95): return (255, 214, 92, 255)
    if (abs(x - .5) < .32 and .70 < y < .80) or (abs(abs(x - .5) - .27) < .05 and .55 < y < .80): return (190, 205, 255, 255)
    return (32, 46, 110, 255) if y > .5 else (24, 32, 78, 255)
def draw(n, k=4):
    """rows of points, each the mean of k x k"""
    o = []
    for v in range(n):
        o.append([])
        for u in range(n): q = [colour((u*k + i + .5)/(n*k), (v*k + j + .5)/(n*k)) for i in range(k) for j in range(k)]; t = sum(c[3] for c in q); o[-1].append(tuple(round(sum(c[m]*c[3] for c in q)/t) if t else 0 for m in range(3)) + (round(t/len(q)),))
    return o
def png(a): d = lambda t, x: struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x)); n = len(a); return b'\x89PNG\r\n\x1a\n' + d(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + d(b'IDAT', zlib.compress(b''.join(b'\0' + bytes(v for p in r for v in p) for r in a), 9)) + d(b'IEND', b'')
def bmp(a): n = len(a); return struct.pack('<IiiHHIIiiII', 40, n, 2*n, 1, 32, 0, 0, 0, 0, 0, 0) + b''.join(bytes((p[2], p[1], p[0], p[3])) for r in a[::-1] for p in r) + bytes(((n + 31)//32*4)*n)
S = [16, 24, 32, 48, 256]; B = [png(draw(n)) if n == 256 else bmp(draw(n)) for n in S]; o = 6 + 16*len(S); h = struct.pack('<3H', 0, 1, len(S))
for n, b in zip(S, B): h += struct.pack('<4B2H2I', n % 256, n % 256, 0, 0, 1, 32, len(b), o); o += len(b)
open(sys.argv[1], 'wb').write(h + b''.join(B))
