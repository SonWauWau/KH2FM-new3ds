"""which files of the disc lie where in the memory of the game (RAM dump)? usage: find.py RAM FILE..."""
import sys, os, struct; sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3')); import kh2fs as K
def places(ram, d, size=64):
    out = []; o = ram.find(d[:size])
    while o >= 0: out.append(o); o = ram.find(d[:size], o + 16)
    return out
if __name__ == '__main__':
    ram = open(sys.argv[1], 'rb').read()
    for n in sys.argv[2:]:
        if not K.has(n): print(n, 'not on the disc'); continue
        for t, nm, d in K.bar(K.read(n)):
            if len(d) < 256: continue
            # models get addresses written into their head when loaded: look for the inside
            p = places(ram, d[0x200:]) if t == 4 else places(ram, d[64:]); q = [x - (0x200 if t == 4 else 64) for x in p]
            print(n, t, nm, len(d), [hex(x) for x in q][:4])
