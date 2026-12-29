"""The whole game in the fast form (tools/lean_fast.py): every function must translate, and ninja files to compile it for ARM (as fast as we can, and small).
For code size and to see that everything compiles; what was run and compared is in tools/mass_test.py. Needs build/summary.pickle"""
import os, sys, glob, re, collections
from multiprocessing import Pool
R = os.path.expanduser('~/kh2-3ds'); sys.path.insert(0, R + '/tools'); import lean, lean_fast
G = {}
def one(p):
    k = G['mod'], int(p.rsplit('_0x', 1)[1][:-4], 16)
    try: return p, lean_fast.translate([p], G['names'], G['summ'], mod=G['mod']) + ('\n' + lean_fast.thunk(G['names'][k[1]], G['summ'][0][k]) if k in G['summ'][1] else ''), None      # and how calls through a register get in
    except Exception as e: return p, None, f'{type(e).__name__}: {str(e)[:110]}'
if __name__ == '__main__':
    rule = open(R + '/build/arm-Os.ninja').read().split('\nbuild ')[0]; nin = {}; err = collections.Counter(); ok = bad = 0; lost = []; summ = lean_fast.load(); facts = summ[0]
    M = '-fno-math-errno -fno-trapping-math -frounding-math -DGM_LOCALS=1 '
    for m in ['main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title']:
        fs = sorted((f for f in glob.glob(f'{R}/generated/{m}/*_0x*.cpp') if 'gap_00367080' not in f), key=lambda f: int(f.rsplit('_0x', 1)[1][:-4], 16)); names = {**G.get('main', {}), **lean.names_of(fs)}; G.setdefault('main', names); G.update(names=names, summ=summ, mod=m)
        with Pool(int(os.environ.get("KH2_JOBS") or 14)) as P: res = P.map(one, fs, 50)
        good = []
        for p, t, e in res:
            if e: bad += 1; err[re.sub(r'0x\w+|\d+', 'N', e)[:90]] += 1; lost.append(p + ' ' + e)
            else: ok += 1; good.append(t)
        os.makedirs(f'{R}/build/leanall/{m}', exist_ok=True); [os.remove(f) for f in glob.glob(f'{R}/build/leanall/{m}/u*.cpp')]
        open(f'{R}/build/leanall/{m}/all.h', 'w').write('#define GM_FIXED\n#include "lean_rt.h"\n#include "ps2_syscalls.h"\n#include "ps2_stubs.h"\n#define GM_OPAQUE(...) gm_opaque(ctx);\nvoid gm_opaque(LCtx*);\nextern PS2Runtime* runtime;\n' + ''.join(lean_fast.proto(n, facts[(m, a)] if (m, a) in facts else facts[('main', a)]) + ';\n' for a, n in names.items() if (m, a) in facts or ('main', a) in facts))
        for i in range(0, len(good), 60):
            u = f'{R}/build/leanall/{m}/u{i//60:03d}.cpp'; open(u, 'w').write('#include "all.h"\n' + '\n\n'.join(good[i:i+60]) + '\n')
            for k, fl in (('fast', '-O2 -fno-tree-pre -finline-functions --param max-inline-insns-auto=30 '), ('fastOs', '-Os ')):
                nin.setdefault(k, [rule.replace('-Os ', fl + M, 1).replace(' -I ', f' -I {R}/gate2 -I ', 1)]).append(f'build {R}/build/leanall/{k}/{m}/u{i//60:03d}.o: cc {u}')
    for k, v in nin.items(): open(f'{R}/build/leanall_{k}.ninja', 'w').write('\n'.join(v) + '\n')
    print(ok, 'functions translated,', bad, 'not'); [print(n, e) for e, n in err.most_common(12)]
    open(R + '/build/leanall/lost.txt', 'w').write('\n'.join(lost))
