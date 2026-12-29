import os, glob, re
R = os.path.expanduser('~/kh2-3ds'); N = 60
base = {o: open(f'{R}/build/arm{o}.ninja').read().split('\nbuild ')[0] for o in ('-Os', '-O2')}
for o, rule in base.items():
    out = []
    for s in ('gumibattle', 'gumimenu', 'movie', 'shop', 'title'):
        fs = sorted(f for f in glob.glob(f'{R}/generated/ovl_{s}/*.cpp') if not f.endswith('register_functions.cpp'))
        os.makedirs(f'{R}/build/unity/{s}', exist_ok=True)
        out.append(rule.replace('rule cc', f'rule cc_{s}').replace('/generated/main ', f'/generated/ovl_{s} '))
        for i in range(0, len(fs), N):
            u = f'{R}/build/unity/{s}/u{i//N:03d}.cpp'; open(u, 'w').write(''.join(f'#include "{f}"\n' for f in fs[i:i+N]))
            out.append(f'build {R}/build/ovl{o}/{s}/u{i//N:03d}.o: cc_{s} {u}')
    open(f'{R}/build/ovl{o}.ninja', 'w').write('\n'.join(out) + '\n')
