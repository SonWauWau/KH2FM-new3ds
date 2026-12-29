"""Gate 1 size build: groups the translated files into units and writes build/arm<OPT>.ninja."""
import os, glob, sys
R = os.path.expanduser('~/kh2-3ds'); N = 60
fs = sorted(f for f in glob.glob(R + '/generated/main/*.cpp') if not f.endswith(('register_functions.cpp', 'gap_00367080_0x367080.cpp')))  # the second is not normal game code (unhandled instructions)
fs.sort(key=lambda f: f.rsplit('_0x', 1)[-1].zfill(20))
os.makedirs(R + '/build/unity', exist_ok=True); os.makedirs(R + '/build/shim', exist_ok=True)
for h in ('immintrin', 'smmintrin', 'emmintrin'):
    open(f'{R}/build/shim/{h}.h', 'w').write('#pragma once\n#define SIMDE_ENABLE_NATIVE_ALIASES\n#include <x86/sse4.1.h>\n#include <x86/sse4.2.h>\n')
units = []
for i in range(0, len(fs), N):
    u = f'{R}/build/unity/u{i//N:03d}.cpp'; units.append(u)
    open(u, 'w').write(''.join(f'#include "{f}"\n' for f in fs[i:i+N]))
DKP = os.path.expanduser('~/devkitpro'); P = R + '/external/PS2Recomp'
inc = ' '.join('-I ' + x for x in (R+'/build/shim', os.path.expanduser('~/XenonRecomp/thirdparty/simde'), R+'/generated/main', P+'/ps2xRuntime/include', P+'/ps2xIOP/include', P+'/ps2xRuntime/src/lib/Kernel'))
for opt in ('-Os', '-O2'):
    with open(f'{R}/build/arm{opt}.ninja', 'w') as f:
        f.write(f'rule cc\n  command = {DKP}/devkitARM/bin/arm-none-eabi-g++ -std=c++20 {opt} -w -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -D__3DS__ '
                f'-fno-strict-aliasing -mword-relocations -ffunction-sections -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables {inc} -c $in -o $out\n')
        for u in units: f.write(f'build {R}/build/arm{opt}/{os.path.basename(u)[:-4]}.o: cc {u}\n')
print(len(fs), 'files', len(units), 'units')
