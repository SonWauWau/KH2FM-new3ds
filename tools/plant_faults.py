"""Plants one fault at a time in the generated fast code and runs the PC check on it: does it notice? Needs gate2/build_pc.sh first.
usage: plant_faults.py [sites per kind] [seeds]"""
import re, os, random, subprocess, sys, tempfile, collections
from multiprocessing.pool import ThreadPool
R = os.path.expanduser('~/kh2-3ds'); B = R + '/build/gate2'; P = R + '/external/PS2Recomp'; n = int(sys.argv[1]) if len(sys.argv) > 1 else 8; seeds = sys.argv[2] if len(sys.argv) > 2 else '60'
src = open(B + '/lean33fast.inc').read(); random.seed(7)
def cut(m): return ''
K = {   # kind: (pattern, replacement). Everything is one spot of the text
 'save before a call left out': (r'(?<=\{ )ST[GXWFH]\(\d+\)(?=[^\n]*GM_CALLX|[^\n]*\(rdram, ctx, 0)', cut),
 'load after a call left out': (r'(?<=\} )LD[GWFH]\(\d+\)', cut),
 'save at a pause left out': (r'(?<=GM_DUEL\(32\)\) \{ )ST\w+\(\d+\)', cut),
 'save at a return left out': (r'(?<=\{ )ST\w+\(\d+\)(?=[^\n]* return jumpTarget| +return 0u?; \})', cut),
 'load when going on left out': (r'(?<=u: )LD\w+\(\d+\)', cut),
 'pointer not set when going on': (r'(?<= )hp\d+ = GM_HOST\(g\d+\);(?= goto|[^\n]* goto label)', cut),
 'pointer not moved along': (r'\nhp\d+ = hp\d+ \+ \((?!0\))-?\d+\);', cut),
 'pointer moved wrongly': (r'(?<=\nhp)(\d+ = hp\d+ \+ \()(-?\d+)', lambda m: m[1] + str(int(m[2]) + 4)),
 'float check left out': (r'GM_UNLIKELY\(gm_big\([^\n]*?\)\)\) \{', lambda m: 'false) {'),
 'pause in a called function ignored': (r'GM_CALLX\((\w+\(rdram, ctx, \w+\)), \w+, ', lambda m: f'GM_CALLX({m[1]}, r_, '),
 'high half of a saved register lost': (r'STXC\((\d+)\)', lambda m: f'ctx->g[{m[1]}] = (uint32_t)g{m[1]};'),
 'sign extension taken for granted': (r'GM_U64\(G\((\d+)\)\)', lambda m: f'GM_XU(G({m[1]}))'),
}
# the unchanged code plus a counter: how often the fault would have made a difference at that place
def var(t): a, i = re.fullmatch(r'LD([GWFH])\((\d+)\)', t).groups(); return {'G': 'g', 'W': 'g', 'F': 'f', 'H': 'h'}[a] + i
def probe(kind, m):
    t = m[0]; keep = lambda v: f'{{ auto o_ = {v}; {t} if (memcmp(&o_, &{v}, sizeof o_)) gm_probe.n++; }}'
    if kind.startswith('save'): return keep('(*ctx)').replace('(*ctx), sizeof', '*ctx, sizeof')
    if kind.startswith('load'): return keep(var(t))
    if kind == 'pointer not set when going on': return keep(t.split()[0])
    if kind == 'pointer not moved along': return '\ngm_probe.n++;' + t
    if kind == 'pointer moved wrongly': return None
    if kind.startswith('float'): return re.sub(r'^GM_UNLIKELY\((.*)\)\) \{$', r'(\1 && ++gm_probe.n)) {', t)
    if kind.startswith('pause'): q = re.match(r'GM_CALLX\((\w+\(rdram, ctx, \w+\)), (\w+), ', t); return f'GM_CALLX(({{ const uint32_t q_ = {q[1]}; if (q_ != {q[2]}) gm_probe.n++; q_; }}), {q[2]}, '
    if kind.startswith('high'): return f'{t} if (ctx->g[{m[1]}] >> 32) gm_probe.n++;'
    return f'({{ const uint64_t q_ = {t}; if (q_ != GM_XU(q_)) gm_probe.n++; q_; }})'
PRE = '#include <cstring>\n#include <cstdio>\nstatic struct Pr { long n = 0; ~Pr() { fprintf(stderr, "probe %ld\\n", n); } } gm_probe;\n'
F = f'-std=c++20 -O1 -w -msse4.2 -fno-strict-aliasing -frounding-math -ffp-contract=off -I{R}/gate2 -I{P}/ps2xRuntime/include -I{P}/ps2xIOP/include -I{P}/ps2xRuntime/src/lib/Kernel'.split()
def run(j):
    a = one(j)
    if a[1] == 'NOT FOUND':
        kind, m, _ = j; b = probe(kind, m)
        if b is None: return a[:1] + ('NOT FOUND, no probe',) + a[2:]
        c = one((kind, m, b), PRE); q = re.search(r'probe (\d+)', c[5])
        return a[:1] + (('never made a difference' if q[1] == '0' else 'NOT FOUND, made a difference') if q else 'NOT FOUND, probe failed: ' + c[1],) + a[2:5] + ((q[1] if q else c[5]),)
    return a
def one(j, pre=''):
    kind, m, new = j; line = src.count('\n', 0, m.start()) + 1; fn = re.findall(r'^uint32_t (\w+)\(uint8_t', src[:m.start()], re.M)[-1]
    with tempfile.TemporaryDirectory() as d:
        open(d + '/lean33fast.inc', 'w').write(pre + src[:m.start()] + new + src[m.end():])
        for c in (['g++', *F, f'-I{d}', f'-I{B}', '-DVAR=v_fast', '-DVARNAME="fast"', '-DCTXNAME=ctx_v_fast', '-DRESNAME=res_v_fast', '-DGM_FAST="lean33fast.inc"', '-c', R + '/gate2/lean.cpp', '-o', d + '/a.o'],
                  ['ld', '-r', '--force-group-allocation', d + '/a.o', '-o', d + '/b.o'], ['objcopy', '-w', '--keep-global-symbol=v_*', '--keep-global-symbol=*ctx_*', '--keep-global-symbol=*res_v*', d + '/b.o'],
                  ['g++', '-o', d + '/t', *(f'{B}/pcl_{v}.o' for v in ('orig', 'v_small', 'v_nochk', 'v_abi')), d + '/b.o', f'{B}/pc_native.o', f'{B}/pc_ext.o', f'{B}/pc_test.o']):
            r = subprocess.run(c, capture_output=True, text=True, cwd=R + '/gate2')
            if r.returncode: return kind, 'does not compile', fn, line, m[0], r.stderr[:200]
        try: r = subprocess.run([d + '/t', seeds], capture_output=True, text=True, timeout=150)
        except subprocess.TimeoutExpired: return kind, 'found (hangs)', fn, line, m[0], ''
        q = re.search(r'(\d+) differences\s*$', r.stdout)
        return kind, 'found (crash)' if r.returncode < 0 else 'NOT FOUND' if q and q[1] == '0' else 'found', fn, line, m[0], r.stderr[-60:]
J = []
for k, (p, f) in K.items():
    a = list(re.finditer(p, src)); print(f'{k}: {len(a)} places'); J += [(k, m, f(m)) for m in random.sample(a, min(n, len(a)))]
C = collections.defaultdict(collections.Counter)
with ThreadPool(8) as T:
    for r in T.imap_unordered(run, J):
        C[r[0]][r[1]] += 1
        if 'NOT' in r[1] or 'compile' in r[1]: print(r, flush=True)
for k in K: print(k, dict(C[k]))
