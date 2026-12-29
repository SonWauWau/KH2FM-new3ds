"""Decompilation layout.tsv (addr, end, size, name) -> PS2Recomp function map (Name,Start,End,Size)."""
import sys, re
src, dst = sys.argv[1:3]
rows = []
for l in open(src):
    if l.startswith('#') or l.startswith('addr') or not l.strip(): continue
    a, e, s, n = l.rstrip('\n').split('\t')[:4]
    a, e, s = int(a, 16), int(e, 16), int(s)
    assert e - a == s and a % 4 == 0, l
    rows.append((a, e, re.sub(r'[^A-Za-z0-9_]', '_', n)))
rows.sort()
over = sum(1 for x, y in zip(rows, rows[1:]) if x[1] > y[0])
seen = {}
with open(dst, 'w') as f:
    f.write('Name,Start,End,Size\n')
    for a, e, n in rows:
        if n in seen: n = f'{n}_{a:08x}'
        seen[n] = 1
        f.write(f'{n},0x{a:08X},0x{e:08X},{e-a}\n')
print(len(rows), 'functions', sum(e-a for a, e, _ in rows), 'bytes', 'overlaps', over, 'range', hex(rows[0][0]), hex(rows[-1][1]))
