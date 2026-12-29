"""png.py OUT.png IN.ppm [IN.ppm ...] [h=448] [w=640]: pictures side by side"""
import sys, struct, zlib
def read(fn):
    b = open(fn, 'rb').read(); p = b.split(b'\n', 3); w, h = map(int, p[1].split()); return w, h, p[3]
def write(fn, w, h, d): ch = lambda t, x: struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x)); open(fn, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(b'\0' + d[3*w*y:3*w*(y+1)] for y in range(h)))) + ch(b'IEND', b''))
if __name__ == '__main__':
    o = dict(a.split('=') for a in sys.argv[2:] if '=' in a and not a.endswith('.ppm')); H = int(o.get('h', 448)); im = [read(a) for a in sys.argv[2:] if a.endswith('.ppm')]; H = min(H, max(h for _, h, _ in im)); rows = []
    for y in range(H): rows.append((b'\xff' * 12).join(d[3*w*y:3*w*(y+1)] if y < h else b'\0' * 3 * w for w, h, d in im))
    write(sys.argv[1], len(rows[0]) // 3, H, b''.join(rows))
