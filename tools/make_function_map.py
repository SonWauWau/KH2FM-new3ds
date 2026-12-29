"""Function map for PS2Recomp from the decompilation's layout.tsv plus the code it leaves out.
usage: make_function_map.py ELF layout.tsv functions.tsv out.csv
Gaps are cut after 'jr $ra' / 'j' + delay slot, unless a branch of the current function goes past that point."""
import sys, re, struct
elf, layout, syms, out = sys.argv[1:5]
d = open(elf, 'rb').read(); B = 0x100000; TOP = 0x37a800
DATA = [(0x325bcc, 0x366390)]                       # read-only data between two pieces of code
w = lambda a: struct.unpack_from('<I', d, a - B + 0x1000)[0]
clean = lambda n: re.sub(r'[^A-Za-z0-9_]', '_', n)
rows = []
for l in open(layout):
    if l[0] == '#' or l.startswith('addr') or not l.strip(): continue
    a, e, s, n = l.rstrip('\n').split('\t')[:4]; rows.append([int(a, 16), int(e, 16), clean(n)])
rows.sort(); CODE_END = rows[-1][1]
names = {}
for l in open(syms):
    p = l.rstrip('\n').split('\t')
    if l[0] != '#' and len(p) >= 2 and re.fullmatch(r'[0-9a-fA-F]{8}', p[1]): names[int(p[1], 16)] = clean(p[0])
def ends(a):                                        # does the instruction pair at a, a+4 leave for good?
    i = w(a); return i == 0x03e00008 or i >> 26 == 2 or (i >> 16 == 0x1000)
def branch(a):
    i = w(a); op = i >> 26
    if op in (4,5,6,7,20,21,22,23) or (op == 1 and ((i >> 16) & 31) in (0,1,2,3,16,17,18,19)) or (op in (16,17,18) and ((i >> 21) & 31) == 8):
        o = i & 0xffff; return a + 4 + ((o ^ 0x8000) - 0x8000) * 4
gaps = []; p = B
for a, e, _ in rows:
    if a > p: gaps.append((p, a))
    p = max(p, e)
starts = {r[0] for r in rows}; new = []; joined = 0
bye = {r[1]: r for r in rows}
for g0, g1 in gaps:
    segs = [(g0, g1)]
    for x0, x1 in DATA: segs = [s for a, b in segs for s in ((a, min(b, x0)), (max(a, x1), b)) if s[0] < s[1]] if any(a < x1 and b > x0 for a, b in segs) else segs
    for a, b in segs:
        prev = bye.get(a)
        if prev and w(a) and not ends(a - 8):       # the function before runs on into the gap
            joined += 1; s = prev[0]; ext = prev
        else: s = ext = None
        far = 0; x = a
        while x < b:
            if s is None:
                if w(x) == 0: x += 4; continue
                s = x; far = 0
            t = branch(x)
            if t and t < b: far = max(far, t)
            if (w(x) == 0x03e00008 or w(x) >> 26 == 2) and far <= x + 4 and x + 8 <= b:
                e = x + 8
                if ext: ext[1] = e; ext = None
                else: new.append([s, e, names.get(s, f'gap_{s:08x}')])
                s = None; x = e; continue
            x += 4
        if s is not None:
            e = b
            while w(e - 4) == 0 and e > s + 8: e -= 4
            if ext: ext[1] = e
            else: new.append([s, e, names.get(s, f'gap_{s:08x}')])
allr = sorted(rows + new); seen = set(); bad = [(hex(x[0]), hex(x[1]), hex(y[0])) for x, y in zip(allr, allr[1:]) if x[1] > y[0]]
assert not bad, bad[:5]
with open(out, 'w') as f:
    f.write('Name,Start,End,Size\n')
    for a, e, n in allr:
        n = names.get(a, n)
        if n in seen: n = f'{n}_{a:08x}'
        seen.add(n); f.write(f'{n},0x{a:08X},0x{e:08X},{e-a}\n')
S = {r[0] for r in allr}; ct = {w(x) for x in range(0x37a4b4, TOP, 4)} - {0, 0xffffffff}
calls = {(w(x) & 0x3ffffff) << 2 for a, e, _ in allr for x in range(a, e, 4) if w(x) >> 26 == 3}
print('functions', len(allr), 'new', len(new), 'joined', joined, 'bytes', sum(r[1]-r[0] for r in allr))
print('constructors/destructors without a start:', [hex(x) for x in sorted(ct - S)][:10]); miss = sorted(x for x in calls - S if x < CODE_END)
print('jal targets without a start:', len(miss), [hex(x) for x in miss[:12]])
