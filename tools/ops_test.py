"""Does PS2Recomp write every instruction the game uses as the PS2 does it? Each text is run alone with random registers and compared with tools/ops_ref.h.
ops_test.py [folder of the generated files, default generated] -> list of instructions that differ. RUNS=n"""
import re, glob, os, subprocess, sys, collections, random
R = os.path.expanduser('~/kh2-3ds/'); GEN = sys.argv[1] if len(sys.argv) > 1 else R + 'generated'; O = R + 'build/ops'; os.makedirs(O, exist_ok=True)
C = collections.Counter(); U = collections.Counter(); T = collections.defaultdict(dict); rnd = random.Random(1)
for m in ('main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title'):
    for f in sorted(glob.glob(f'{GEN}/{m}/*_0x*.cpp')):
        if 'gap_00367080' in f: continue                                                     # the PS2's own kernel code
        L = open(f).read().split('\n')
        for i, l in enumerate(L):
            q = re.match(r'\s*// (0x\w+): (0x\w+)  (\S+)\s*(.*?)(\(Delay Slot\))?$', l)
            if not q: continue
            k = q[3]
            if k == '.word' or k == 'c1': z = re.search(r'# (\S+) ', q[4]); k = z[1] if z else 'sqrt.s?' if k == 'c1' else k
            C[k] += 1; b = []
            for x in L[i+1:]:
                if re.match(r'\s*// 0x|label_|\s*ctx->in_delay_slot|}$', x) or re.match(r'\s*(goto|if \(branch)', x): break
                if not re.match(r'\s*ctx->pc = \w+;$', x): b.append(x)
            t = '\n'.join(b).strip()
            while t.count('}') > t.count('{') and t.endswith('}'): t = t[:-1].rstrip()
            if t.count('{') != t.count('}'): C['unbalanced'] += 1; U[k] += 1; continue
            if (q[2], t) not in T[k] and (len(T[k]) < 400 or 'vu_mac' in t or 'vu_sticky' in t): T[k][q[2], t] = f'{m}/{os.path.basename(f)} {q[1]}'
D = []
for k in sorted(T):
    v = list(T[k].items()); rnd.shuffle(v); D += [(k, w, t, p) for i, ((w, t), p) in enumerate(v) if i < 25 or 'vu_mac' in t or 'vu_sticky' in t]
head = open(R + 'gate2/mass_orig.h').read(); a = head.index('static __m128i ftoi_sat'); head = head[a:head.index('#define FPU_CVT_W_S(a) cvtw_sat(a)')] + '#define FPU_CVT_W_S(a) cvtw_sat(a)\n'      # the corrections made there
s = '#include "ps2_runtime_macros.h"\n#include "ps2_runtime.h"\n#include "ops_ref.h"\n#include "../gate2/ee_ops.h"\n' + head
for n in (8, 16, 32, 64): s += f'#undef READ{n}\n#undef WRITE{n}\n#undef FAST_READ{n}\n#undef FAST_WRITE{n}\n#define READ{n}(a) ((uint{n}_t)mget(a, {n // 8}).d[0])\n#define WRITE{n}(a, v) mput(a, {n // 8}, (uint{n}_t)(v))\n#define FAST_READ{n} READ{n}\n#define FAST_WRITE{n} WRITE{n}\n'
s += '''#undef READ128\n#undef WRITE128\n#undef FAST_READ128\n#undef FAST_WRITE128
static inline __m128i rd16(u32 a) { Q q = mget(a & ~15u, 16); __m128i v; memcpy(&v, &q, 16); return v; } static inline void wr16(u32 a, __m128i v) { u64 x[2]; memcpy(x, &v, 16); mput(a & ~15u, 16, x[0], x[1]); }
#define READ128 rd16\n#define WRITE128 wr16\n#define FAST_READ128 rd16\n#define FAST_WRITE128 wr16
static bool trap;\n'''
skip = set(); fixed = flagged = 0; fns = []; tab = []
for k, w, t, p in D:
    t = re.sub(r'runtime->SignalException\([^;]*\);', 'trap = true;', t)
    if re.search(r'(READ|WRITE)\d+\(0x', t): fixed += 1; continue                          # an address PS2Recomp has worked out itself: tools/const_test.py
    fm = int(z[1], 16) if (z := re.search(r'// MAC flags (0x\w+)', t)) else 0; fs = 0xC0 if '// sticky' in t else 0; flagged += bool(fm | fs)
    t = re.sub(r'#.*', '', t).replace('ctx->vu0_vf[0] = ', '(void)')                                                    # vf0 is fixed; lean.py and mass_test.py leave these out
    if re.search(r'runtime->|ps2_syscalls|ps2_stubs|goto|return|vu0_r\b|vu0_r[ .)]', t) or k[0] in 'bj' and not k.startswith('break') or k in ('break', 'syscall', 'eret', 'ei', 'di', 'mfc0', 'mtc0', 'nop') or k.startswith('tlb') or k == 'bc0f': skip.add(k); continue
    fns.append(f'static void t{len(tab)}(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {{ {t}\n}}'); tab.append((k, w, p, fm, fs))
s += '\n'.join(fns) + '\nstruct E { u32 w, fm, fs; const char *name, *where; void (*f)(uint8_t*, R5900Context*, PS2Runtime*); }; extern const E tab[]; extern const int ntab; const E tab[] = {\n' + '\n'.join(f'{{{w}u, {fm}, {fs}, "{k}", "{p}", t{i}}},' for i, (k, w, p, fm, fs) in enumerate(tab)) + '\n};\nconst int ntab = sizeof tab / sizeof *tab;\n#include "ops_main.h"\n'
open(O + '/t.cpp', 'w').write(s); P = R + 'external/PS2Recomp/'
r = subprocess.run(f'g++ -std=c++20 -w -O1 -msse4.2 -fno-strict-aliasing -frounding-math -ffp-contract=off -I{R}tools -I{P}ps2xRuntime/include -I{P}ps2xIOP/include -I{P}ps2xRuntime/src/lib/Kernel {O}/t.cpp -o {O}/t 2>&1 | grep -E "error|undefined" | head -20', shell=True, text=True, capture_output=True); print(r.stdout[:3000])
print(C['unbalanced'], 'texts left out, could not be cut out:', ' '.join(f'{k}:{n}' for k, n in U.most_common() if k not in T))
if not r.stdout: print(len(tab), 'texts of', len({k for k, *_ in tab}), 'forms,', flagged, 'with flags,', fixed, 'with a fixed address left out; not tested here:', ' '.join(sorted((set(C) | skip) - {k for k, *_ in tab} - {'unbalanced'}))); subprocess.run([O + '/t', os.environ.get('RUNS', '3000')])
