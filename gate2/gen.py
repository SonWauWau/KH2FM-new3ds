"""Writes build/gate2/: orig33.inc (PS2Recomp's functions as they are), lean33.inc (tools/lean.py), their tables, and gdata.inc: the
constants the test functions read, from the owner's own SLPM_666.75. All of it is game code or data: stays in build/, never shared."""
import os, re, sys, glob, struct
R = os.path.expanduser('~/kh2-3ds'); sys.path.insert(0, R + '/tools'); import lean
O = R + '/build/gate2'; os.makedirs(O, exist_ok=True)
allf = lean.names_of(glob.glob(R + '/generated/main/*_0x*.cpp'))
want = [int(x, 16) for x in open(R + '/build/k33.txt').read().split()]
paths = [f'{R}/generated/main/{allf[a]}.cpp' for a in want]; body = ''; decl = ''
for a, p in zip(want, paths):
    t = open(p).read(); m = lean.FUNC.search(t); body += t[m.start():t.index('\n}', m.end()) + 3] + '\n'; decl += f'void {m[1]}(uint8_t*, R5900Context*, PS2Runtime*);\n'
open(O + '/orig33.inc', 'w').write(decl + body)
d, t, r = lean.translate(paths, {a: allf[a] for a in want}); open(O + '/lean33.inc', 'w').write(d + '\n' + t + '\n')
import lean_fast, lean_sum; summ = lean_fast.load(); nm = {a: allf[a] for a in want}; top = want[:16] + [0x155e30, 0x209df0, 0x132180, 0x159dc0]
facts = summ[0]
decl = ''.join(lean_fast.proto(allf[a], facts[('main', a)]) + ';\n' for a in want)
def fast(poison): return ''.join(lean_fast.translate([p], nm, summ, poison=poison) + '\n\n' for p in paths)
open(O + '/lean33fast.inc', 'w').write(decl + fast(False)); open(O + '/lean33poison.inc', 'w').write(decl + fast(True))
# how the test calls them: as the game does, with arguments and result in host registers. Those the game only reaches through a pointer go through their thunk
val = {**{('G', str(4 + i)): f'a->i[{i}]' for i in range(5)}, **{('F', str(12 + i)): f'a->f[{i}]' for i in range(7)}, ('G', '29'): '0x1f00000u', ('G', '31'): '0x100008u'}; lone = {0x1450e8, 0x16da20, 0x209df0}
def wrap(a):
    f = facts[('main', a)]; s = lean_fast.sig(f); rd = lean_sum.unmask(lean_sum.real(f[0])); inreg = set() if a in lone else {r for r, w in s[0]}; t = ''
    for r in sorted(rd - inreg): t += f'ctx->{"g" if r[0] == "G" else "f_"}[{r[1]}] = {"(uint64_t)(int64_t)(int32_t)" if r[0] == "G" else ""}{val[r]}; ' if r in val else ''      # others: nothing the test sets
    sx = lambda r, w: val.get(r, '0') if w != 64 else f'(uint64_t)(int64_t)(int32_t){val.get(r, "0")}'
    c = f't_{allf[a]}()' if a in lone else f'{allf[a]}({", ".join(sx(r, w) for r, w in s[0])})'; k = lean_sum.TOPS[a]
    if k and a not in lone: assert s[1] == (('F', '0') if k == 'F' else ('G', '2')), hex(a); c = f'return {"gm_f2b" if k == "F" else "(uint32_t)"}({c})'
    else: assert not k; c += '; return 0'
    return f'static uint32_t w_{a:x}(const Args* a) {{ {"LCtx* const ctx = (LCtx*)GM_CTX; " if t else ""}{t}{c}; }}\n'
open(O + '/lean33fast.tab', 'w').write(''.join(lean_fast.thunk(allf[a], facts[('main', a)], 'static ') + '\n' for a in want) + ''.join(wrap(a) for a in top)
    + 'static const struct { uint32_t start; GmFn fn; } regs[] = {\n' + ''.join(f'{{0x{a:x}, t_{allf[a]}}},\n' for a in want) + '};\nstatic const struct { uint32_t a; int ret; uint32_t (*w)(const Args*); } tops[] = {\n' + ''.join(f'{{0x{a:x}, {"0IF".index(lean_sum.TOPS[a] or "0")}, w_{a:x}}},\n' for a in top) + '};\n')
w = lambda m: '{' + ', '.join(f'0x{m >> 64 * i & (1 << 64) - 1:x}ull' for i in range(4)) + '}'
open(O + '/masks33.inc', 'w').write(''.join(f'{{0x{a:x}, {w(lean_sum.real(facts[("main", a)][0]))}, {w(facts[("main", a)][3] & ~(0 if lean_sum.TOPS[a] or a in lone else lean_fast.rmask(facts[("main", a)])))}}},\n' for a in top))      # read by, needed after (a result that the wrapper throws away is only compared in tools/mass_test.py)
tab = ''.join(f'{{0x{a:x}, {allf[a]}}},\n' for a in want); open(O + '/orig33.tab', 'w').write(tab); open(O + '/lean33.tab', 'w').write(tab)
e = open(R + '/assets/SLPM_666.75', 'rb').read(); g = ''
for a, n in ((0x33cc40, 8), (0x348d30, 32), (0x34a8a0, 120), (0x36aa14, 8), (0x36b2b0, 20), (0x36dd5c, 4), (0x36e164, 12), (0x36e860, 80), (0x373ab0, 96)):
    g += f'{{0x{a:x}, {n // 4}, {{' + ', '.join(f'0x{x:x}u' for x in struct.unpack_from(f'<{n//4}I', e, a - 0x100000 + 0x1000)) + '}},\n'
open(O + '/gdata.inc', 'w').write(g); print(len(want), 'functions,', len(t), 'bytes lean,', len(body), 'bytes PS2Recomp')
