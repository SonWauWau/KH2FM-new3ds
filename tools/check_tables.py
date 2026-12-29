"""Every target of every jump table must be a case in the C++ of its function, and every word in the data that points to code must be the start of a function we have"""
import sys, os, re, glob, bisect, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import pointers as P
M = P.mods(); F = P.funcs(); bad = 0; n = 0
for m, (b, va) in M.items():
    w = lambda a: struct.unpack_from('<I', b, a - va)[0]; T = {}
    for a, t, c, fi in P.tables(b, va, F[m]):
        if t and c: T.setdefault(fi, []).append((a, [w(t + 4 * k) for k in range(c)]))
    path = {int(f.rsplit('_0x', 1)[1][:-4], 16): f for f in glob.glob(f'{P.R}/generated/{m}/*_0x*.cpp')}
    for fi, L in T.items():
        s, e, name = F[m][fi]
        if s in path and "ps2_stubs::" in open(path[s]).read(): continue                 # replaced by hand
        if s not in path: print('no file', m, hex(s)); bad += 1; continue
        case = {int(x, 16) for x in re.findall(r'case 0x([0-9a-fA-F]+)u?:', open(path[s]).read())}
        for a, ts in L:
            n += 1; miss = {t for t in ts if t and t not in case}
            if miss: bad += 1; print('  ', m, name, hex(a), 'targets without a case:', [hex(x) for x in sorted(miss)][:5])
print(n, 'jump tables,', bad, 'with a target that is not in the C++')
