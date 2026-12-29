"""Size experiment: same translated files, minus per-instruction bookkeeping, with build/lean/inc/ps2_runtime_macros.h in front."""
import os, re, glob
R = os.path.expanduser('~/kh2-3ds'); rule = open(R + '/build/arm-Os.ninja').read().split('\nbuild ')[0]; out = []; n = 0
for m in ['main', 'ovl_gumibattle', 'ovl_gumimenu', 'ovl_movie', 'ovl_shop', 'ovl_title']:
    fs = sorted(f for f in glob.glob(f'{R}/generated/{m}/*.cpp') if not f.endswith(('register_functions.cpp', 'gap_00367080_0x367080.cpp')))
    fs.sort(key=lambda f: f.rsplit('_0x', 1)[-1].zfill(20))
    os.makedirs(f'{R}/build/lean/unity/{m}', exist_ok=True)
    out.append(rule.replace('rule cc', 'rule cc_' + m).replace('/generated/main ', f'/generated/{m} ').replace(' -I ', f' -I {R}/build/lean/inc -I ', 1))
    for i in range(0, len(fs), 60):
        t = ''
        for f in fs[i:i+60]:
            s = open(f).read()
            s, k = re.subn(r'(// 0x[0-9a-f]+: [^\n]*\n) *ctx->pc = 0x[0-9a-f]+u;\n', r'\1', s); n += k
            s = re.sub(r' *ctx->(in_delay_slot = (true|false)|branch_pc = 0x[0-9a-fA-F]+u);\n', '', s)
            s = re.sub(r'runtime->dispatchGuestBranch\(rdram, ctx, ([^,]+), (0x[0-9A-F]+u|0u), (0x[0-9A-F]+u|0u), PS2Runtime::GuestBranchKind::\w+, "[^"]*"\)', r'gm_call(ctx, \1, \2, \3)', s)
            t += s
        u = f'{R}/build/lean/unity/{m}/u{i//60:03d}.cpp'; open(u, 'w').write(t); out.append(f'build {R}/build/lean/{m}/u{i//60:03d}.o: cc_{m} {u}')
open(R + '/build/lean.ninja', 'w').write('\n'.join(out) + '\n'); print('pc stores removed', n)
