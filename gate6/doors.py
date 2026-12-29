"""What waits in a room: doors to other rooms, trigger areas, people. usage: doors.py tt07   (from the disc's ard file)"""
import sys, struct, os; sys.path.insert(0, os.path.expanduser('~/kh2-3ds/gate3')); import kh2fs as K
def spawn(d):
    ty, n = struct.unpack_from('<II', d); o = 8; out = []
    for _ in range(n):
        t, fl, i, ne, na, nw, nr, ns, _, _, _, _, place, door, world, _, _, _, _ = struct.unpack_from('<BBhhhhhhhiiiBBBBiii', d, o); o += 0x2c; E = []; A = []
        for _ in range(ne): v = struct.unpack_from('<I6fBBhiihhhh', d, o); E.append(v); o += 0x40
        for _ in range(na): v = struct.unpack_from('<hh9fihBB', d, o); A.append(v); o += 0x40
        for _ in range(nw): c, = struct.unpack_from('<h', d, o + 2); o += 8 + 12 * c
        o += 16 * nr + 8 * ns; out.append(dict(type=t, flag=fl, id=i, place=place, door=door, world=world, people=E, areas=A))
    return out
if __name__ == '__main__':
    for t, n, d in K.bar(K.read(f'ard/{sys.argv[1]}.ard')):
        if t != 12 or not d: continue
        try: S = spawn(d)
        except struct.error as e: print(n, 'not read:', e); continue
        for s in S:
            if s['areas'] or s['type'] or '-a' in sys.argv: print(f"{n:5} type {s['type']} id {s['id']} to {s['world']:x}/{s['place']:x} entrance {s['door']:x}, {len(s['people'])} people", *(f"area shape {a[0]} at ({a[2]:.0f} {a[3]:.0f} {a[4]:.0f}) size ({a[5]:.0f} {a[6]:.0f} {a[7]:.0f}) turned {a[9]:.2f} flags {a[11]:x} type {a[12]}" for a in s['areas']), *(f"person {p[0]:x} at ({p[1]:.0f} {p[2]:.0f} {p[3]:.0f}) rc {p[12]}" for p in s['people'] if '-a' in sys.argv), sep='\n      ')
