"""A wide PC check of tools/lean_fast.py and of what tools/lean_sum.py says about each function: game functions, together with everything they
call, against PS2Recomp's version, on random registers and memory. Library code, functions of other modules and calls through a register are
replaced by a stand-in that does the same thing on both sides and writes down its arguments, which must be equal, too.
usage: DEBUG=1 lean_sum.py first; then mass_test.py [seeds] [most functions a tested one may involve]. Writes build/mass/ (game code: never shared)"""
import os, re, sys, glob, random, pickle, subprocess, collections, functools; print = functools.partial(print, flush=True)
from multiprocessing import Pool
R = os.path.expanduser('~/kh2-3ds'); sys.path.insert(0, R + '/tools'); import lean, lean_fast, lean_sum as S
O = R + '/build/mass'; os.makedirs(O, exist_ok=True)
if os.path.exists(O + '/mod'): os.remove(O + '/mod')      # gate4/play/func.sh notes there for which module it made this folder
OKRT = {'dispatchGuestBranch', 'hasFunction', 'lookupFunction', 'eeCheckpointDue', 'isStopRequested', 'handleBreak'} | {f'{k}{n}' for k in ('Load', 'Store') for n in (8, 16, 32, 64, 128)}      # Load, Store: hardware registers, played by the test (hw in mass_test.cpp)
MOD = os.environ.get('MOD', 'main')                                      # an overlay: its functions, with what they call in the main program
files = {int(p.rsplit('_0x', 1)[1][:-4], 16): p for m in dict.fromkeys(('main', MOD)) for p in glob.glob(f'{R}/generated/{m}/*_0x*.cpp') if 'gap_00367080' not in p}; al = lean.names_of(files.values())
def path(a): return files[a]
def key(a): return ('main', a) if a < 0x1000000 else (MOD, a)
def randoms(b):
    """the vector unit's random numbers: PS2Recomp's text is wrong (tools/lean.py, randoms), so both sides do the same here and only the code around them is tested"""
    while m := lean.VR.search(b):
        e = m.end(); d = 1
        while d: d += (b[e] == '{') - (b[e] == '}'); e += 1
        v = re.search(r'\$vf(\d+)([xyzw]?)', m[3]); k = m[1]
        b = b[:m.start()] + (f'mass_vr{k[2:]}(ctx, {v[1]}, {sum(1 << "xyzw".index(l) for l in m[2] or "xyzw")});\n' if k in ('vrnext', 'vrget') else f'mass_vr{k[2:]}(ctx, {v[1]}, {"xyzw".index(v[2])});\n') + b[e:]
    return b
def usable(a):
    """PS2Recomp's text, when it needs nothing the test does not have"""
    a, el, _ = a
    if a in S.NAT: return a, f'void {al[a]}(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {{ mass_library(ctx, "task_{a:x}("); }}'      # the task switch: a stand-in, too
    t = open(path(a)).read(); m = lean.FUNC.search(t)
    if not m or len(lean.FUNC.findall(t)) != 1: return a, None
    b = t[m.start():t.rindex('\n}') + 2]
    b = re.sub(r'(ps2_(?:stubs|syscalls)::\w+)\(rdram, ctx, runtime\)', r'mass_library(ctx, "\1(")', b)
    b = re.sub(r'(switch \(jumpTarget\) \{[^}]*?)default: break;', r'\1default: abort();', b)      # a table without this target: the PS2 never gets there
    b = b.replace('runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW)', 'abort()')      # the game would end here
    b = re.sub(r'runtime->handleSyscall\(rdram, ctx, \w+\);', 'mass_syscall(ctx);', randoms(b))      # the PS2's kernel: a stand-in
    if re.search(r'(?<!")ps2_(?:stubs|syscalls)::', b) or set(re.findall(r'runtime->(\w+)', b)) - OKRT or 'vu0_r' in b or 'SignalException' in b: return a, None
    sl = '\nmass_frame(ctx, __func__);'
    pv = None; N, res = lean.parse(t[m.end():t.rindex('\n}') + 1], {}); N = lean.prep(lean.jumps(N, {})); lean.flow(N); lean.unpause(N)
    if el:                                                                # where it saves registers on the stack: ours does not, so these places are not compared
        e = S.elide(N, False)
        sl += ' ' + ' '.join(f'mass_slot(ctx, {at}, {z}, __func__);' for at, r, z in e[3]); S.elide(N)
    lean.flow(N); pv = S.private(N, key(a), G['summ'], False)              # and its variables there that nobody else can reach
    if pv: sl += ' ' + ' '.join(f'mass_slot(ctx, {at}, {z}, __func__);' for at, z in pv[0])
    b = b[:b.index('{') + 1] + sl + b[b.index('{') + 1:]
    if el or pv: b = re.sub(r'\b((?:READ|WRITE)(?:8|16|32|64|128)\(ADD32\(GPR_U32\(ctx, (?:' + '|'.join(map(str, sorted({29, 30} | (pv[1] if pv else set())))) + r')\), )', r'SP\1', b)
    b = re.sub(r'\b((?:SP)?WRITE)(64|128)\((?=ADD32\(GPR_U32\(ctx, 29\), \d+\), GPR_(?:U64|VEC)\(ctx, (?:1[6-9]|2[0-3]|30)\)\))', r'SVWRITE\2(\1\2, ', b)      # saves a register for its caller on the stack
    at = {int(r): (sr, int(o)) for sr, o, r in re.findall(r'WRITE64\(ADD32\(GPR_U32\(ctx, (29|30)\), (\d+)\), GPR_U64\(ctx, ([5-9]|1[01])\)\)', b)}      # any number of arguments, like printf: saves all argument registers in a row
    if all(r in at and at[r] == (at[8][0], at[8][1] + 8 * (r - 8)) for r in (8, 9, 10, 11)):
        for r, (sr, o) in at.items(): b = re.sub(rf'\b((?:SP)?WRITE)64\((?=ADD32\(GPR_U32\(ctx, {sr}\), {o}\), GPR_U64\(ctx, {r}\)\))', r'SVWRITE64(\g<1>64, ', b)
    return a, re.sub(r'\b((?:READ|WRITE)\d+\(ADD32\()(GPR_U32\(ctx, [1-9]\d*\))', r'\1BASE(\2)', b).replace('ctx->vu0_vf[0] = ', '(void)')      # vf0 is always (0, 0, 0, 1) on the PS2; PS2Recomp really overwrites it
def fast(a):
    a, poison = a
    if a in S.NAT: return a, f'uint32_t {G["names"][a]}(uint32_t resume) {{ GM_FIXED_AT mass_opaque(ctx, "task_{a:x}("); return (uint32_t)ctx->g[31]; }}'
    try: return a, lean_fast.translate([path(a)], G['names'], G['summ'], mod=key(a)[0], poison=poison)
    except Exception as e: return a, f'!{type(e).__name__}: {str(e)[:200]}'
def cc(c): r = subprocess.run(c, shell=True, capture_output=True, text=True); return c, r.returncode, r.stderr[:20000]
G = {}
if __name__ == '__main__':
    seeds = int(sys.argv[1]) if len(sys.argv) > 1 else 20; most = int(sys.argv[2]) if len(sys.argv) > 2 else 400
    F, E, lr, reads, mustw, keepall, ind, direct, eof = pickle.load(open(R + '/build/sumdebug.pickle', 'rb')); summ = lean_fast.load(); facts = summ[0]
    call = {}
    for (m, a), (B, *_) in F.items():
        if key(a) != (m, a) or a not in al: continue
        c = set(); good = True
        for b in B:
            if b[4] and b[4][0] in ('call', 'tail'):
                t = b[4][1]
                if type(t) is str: pass
                elif len(t) == 3 or t in facts and facts[t][8]: good = False
                elif t[0] in ('main', MOD): c.add(t[1])
        if a in S.NAT: c = set(); good = True
        if good and not facts[(m, a)][8]: call[a] = c
    G.update(summ=summ)
    with Pool(15) as P: text = {a: b for a, b in P.map(usable, [(a, key(a) in summ[4], 0) for a in sorted(call)], 100) if b}
    clos = {}
    for a in text:
        if key(a)[0] != MOD or a in S.NAT: continue
        w = [a]; s = {a}
        while w and s is not None:
            for c in call[w.pop()]:
                if c not in text: s = None; break
                if c not in s: s.add(c); w.append(c)
            if s and len(s) > most: s = None
        if s: clos[a] = s
    use = sorted(set().union(*clos.values())); names = {a: al[a] for a in use}; G.update(names=names, summ=summ)
    print(len(F), 'functions in the game;', len(clos), 'can be tested this way,', len(use), 'involved;', sum(len(s) > 1 for s in clos.values()), 'of them call others;', sum(facts[key(a)][6] for a in clos), 'direct')
    for f in glob.glob(O + '/*'): os.remove(f)
    decl = ''.join(f'void {names[a]}(uint8_t*, R5900Context*, PS2Runtime*);\n' for a in use); known = set(names.values()); other = {x for a in use for x in re.findall(r'\b(\w+_0x[0-9a-f]+)\(rdram, ctx, runtime\)', text[a])} - known
    decl += ''.join(f'static void {x}(uint8_t*, R5900Context*, PS2Runtime*) {{ abort(); }}\n' for x in sorted(other)); open(O + '/orig.h', 'w').write(decl)      # other: only in code that is never reached
    open(O + '/fast.h', 'w').write(''.join(lean_fast.proto(names[a], facts[key(a)]) + ';\n' for a in use))
    jobs = []; n = 60
    F_ = f'-std=c++20 -w -g1 -msse4.2 -fno-strict-aliasing -frounding-math -ffp-contract=off -I{R}/gate2 -I{O} ' + ' '.join(f'-I{R}/external/PS2Recomp/{x}' for x in ('ps2xRuntime/include', 'ps2xIOP/include', 'ps2xRuntime/src/lib/Kernel'))
    for i in range(0, len(use), n):
        open(f'{O}/o{i//n}.cpp', 'w').write('#include "mass_orig.h"\n' + '\n'.join(text[a] for a in use[i:i+n])); jobs.append(f'g++ {F_} -O1 -c {O}/o{i//n}.cpp -o {O}/o{i//n}.o')
    bad = collections.Counter()
    for v, poison in (('f', False), ('p', True)):
        with Pool(15) as P: out = P.map(fast, [(a, poison) for a in use], 40)
        for a, t in out:
            if t.startswith('!'): bad[t[:120]] += 1; print(f'  {a:x} not translated: {t[:160]}') if bad[t[:120]] < 3 else None
        out = [(a, t) for a, t in out if not t.startswith('!')]
        if os.environ.get('PLANT') and v == 'f':                               # is the test any good? One fault in every function that no other one calls: a register not stored or loaded, a check left out
            called = set().union(*(call[a] for a in use)); rnd = random.Random(int(os.environ['PLANT'])); new = []; plan = open(O + '/planted.txt', 'w')
            for a, t in out:
                c = [m for m in re.finditer(r'\b(?:ST|LD)[GXWHFV]\(\d+(?:,\d)?\)|\bif \(GM_UNLIKELY\(gm_big\(|\bW[GF]\(\d+\) = (?:GM_XU\()?p[GF]\d+\)?;', t)] if a not in called else []; x = [m for m in c if m[0][0] == 'W']; c = x if x and os.environ.get('PLANTARG') else [m for m in c if m[0][0] == 'i'] if os.environ.get('PLANTIF') else c      # W: an argument that comes in a host register
                if c:
                    m = rnd.choice(c); w = m[0]; ln = t[t.rfind('\n', 0, m.start()) + 1:t.find('\n', m.start())]; plan.write(f'{a:x} {w} line {t.count(chr(10), 0, m.start())}: {ln[:170]}\n')
                    if w[0] == 'i': e = t.index('))) {', m.end()); t = t[:m.start()] + 'if (SKIP_BIG(gm_big(' + t[m.end():e] + '))) {' + t[e + 5:]
                    elif w[0] == 'W': x = w[1].lower() + re.search(r'\d+', w)[0]; t = t[:m.end()] + f' {{ const auto x_ = {x}; {x} = {77777 + a}; if (x_ != {x}) mass_hit(); }}' + t[m.end():]
                    elif w[0] == 'S': t = t[:m.start()] + f'SKIP_ST({w})' + t[m.end():]
                    else:
                        x = re.findall(r'\d+', w); v_ = 'v' + '_'.join(x) if w[2] == 'V' else {'G': 'g', 'X': 'g', 'W': 'g', 'H': 'h', 'F': 'f'}[w[2]] + x[0]; first = ln.startswith(('case', 'LD'))
                        t = t[:m.start()] + (f'{v_} = {77777 + a};' if first else '') + f'SKIP_LD({v_}, {w})' + t[m.end():]
                new.append((a, t))
            out = new; plan.close()
        for i in range(0, len(out), n):
            open(f'{O}/{v}{i//n}.cpp', 'w').write(f'#include "mass_fast.h"\nnamespace {v}v {{\n#include "fast.h"\n' + '\n\n'.join(t for a, t in out[i:i+n]) + '\n}\n'); jobs.append(f'g++ {F_} -O2 -fno-if-conversion -fno-if-conversion2 -c {O}/{v}{i//n}.cpp -o {O}/{v}{i//n}.o')
    open(O + '/stand_in.h', 'w').write('')
    w4 = lambda m: '{' + ', '.join(f'0x{m >> 64 * i & (1 << 64) - 1:x}ull' for i in range(4)) + '}'
    wrap = {}; tab = []
    for v in 'fp': wrap[v] = [f'namespace {v}v {{\n#include "fast.h"\n'] + [lean_fast.thunk(names[a], facts[key(a)], 'static ') + '\n' for a in use] + ['}\n']
    full = lambda f: (1 << S.NR) - 1
    # read by hand: sceVu0DivVector moves $t0, of which it only sets the low half, to $vf5, and uses $vf5x only: $vf5w is what was left in $t0, on the PS2, too
    left = {0x2f3e90: S.IDX[('V', '5', '3')]}
    def under(a, seen): [under(b, seen) for b in call.get(a, ()) if b not in seen and not seen.add(b)]; return seen
    for a in use:
        f = facts[key(a)]; g = lean_fast.sig(f); no = 0
        for b in under(a, {a}): no |= left.get(b, 0)
        q = lambda v: f'{v}v::t_{names[a]}'
        keep = f[7] & S.ALL; may = (f[1] | (keep & 0)) & S.ALL
        tab.append(f'{{0x{a:x}, {int(a in clos)}, {int(not f[9])}, {names[a]}, {q("f")}, {q("p")}, {w4(S.real(f[0]))}, {w4(S.real(f[3]) & S.ALL & ~no)}, {w4(may)}, {w4(keep)}, 0x{f[4] & S.GALL:x}u, 0x{(f[5] | S.A32) & S.GALL:x}u}},\n')
    open(O + '/table.cpp', 'w').write('#include "mass_table.h"\n#include "orig.h"\n' + ''.join(wrap['f'] + wrap['p']) + 'extern const Fun funs[] = {\n' + ''.join(tab) + f'}};\nextern const int nfuns = {len(tab)};\n'
        + f'extern const uint64_t ind_w[4] = {w4(facts["IND"][1] & S.ALL)}, ind_r[4] = {w4(S.real(facts["IND"][0]) & S.ALL)}, opq_w[4] = {w4(S.OPW & S.ALL)}, opq_r[4] = {w4(S.real(S.OPR) & S.ALL)};\n')
    jobs += [f'g++ {F_} -O1 -c {O}/table.cpp -o {O}/table.o', f'g++ {F_} -O2 -c {R}/gate2/mass_test.cpp -o {O}/main.o']
    failed = 0
    with Pool(15) as P:
        for c, r, e in P.imap_unordered(cc, jobs):
            if r: failed += 1; print('FAILED', c.split('/')[-1], '\n   '.join([l[-230:] for l in e.split('\n') if 'error' in l][:3])) if failed < 15 else None
    if failed: print(failed, 'files do not compile'); sys.exit(1)
    r = cc(f'g++ -o {O}/mass {O}/*.o'); print(r[2][:2000])
    os.environ['RAN'] = O + '/ran.txt'
    if r[1] == 0: os.execl(O + '/mass', 'mass', str(seeds))
