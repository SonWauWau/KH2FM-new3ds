"""Shows differing words between the emulator's memory and ours. show.py PICTURE START END [MAX]"""
import sys, os, array, struct
R = os.path.expanduser('~/kh2-3ds/'); p = sys.argv[1]; a = array.array('I', open(R + f'build/play/data/ram_{p}', 'rb').read()); b = array.array('I', open(R + f'build/gate4/ram_{p}', 'rb').read())
s, e = (int(x, 16) // 4 for x in sys.argv[2:4]); n = int(sys.argv[4]) if len(sys.argv) > 4 else 40
def f(v):
    x = struct.unpack('<f', struct.pack('<I', v))[0]; return f'{v:08x}' + (f'({x:.5g})' if 1e-6 < abs(x) < 1e9 else '')
d = [i for i in range(s, e) if a[i] != b[i]]; print(len(d)); [print(f'{i * 4:x}: emulator {f(a[i])}  ours {f(b[i])}') for i in d[:n]]
