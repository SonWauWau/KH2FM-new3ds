"""Two switches whose range check stands too far away for PS2Recomp (the save/load menu, the Gummi menu): puts their tables into its C++. Part of tools/regenerate.sh, once per run of PS2Recomp."""
import os, re, struct, sys
R = os.path.expanduser('~/kh2-3ds')
def words(elf, at, n):
    d = open(elf, 'rb').read(); ph, = struct.unpack_from('<I', d, 28); k, = struct.unpack_from('<H', d, 44)
    for i in range(k):
        ty, off, va, _, fs = struct.unpack_from('<5I', d, ph + 32 * i)
        if ty == 1 and va <= at < va + fs: return struct.unpack_from(f'<{n}I', d, off + at - va)
    sh, = struct.unpack_from('<I', d, 32); k, = struct.unpack_from('<H', d, 48)
    for i in range(k):
        _, ty, _, va, off, sz = struct.unpack_from('<6I', d, sh + 40 * i)
        if ty == 1 and va and va <= at < va + sz: return struct.unpack_from(f'<{n}I', d, off + at - va)
    raise SystemExit(f'{at:x} is not in {elf}')
main = open(R + '/tools/kh2fm.toml').read(); main = os.path.expanduser(re.search(r'input\s*=\s*"([^"]+)"', main)[1])
for f, jr, elf, tab, n in (('main/FUN_0025eee8_0x25eee8', 0x25F1E8, main, 0x3730B8, 16), ('ovl_gumimenu/gumimenu_01f6fbf0_0x1f6fbf0', 0x1F6FD30, R + '/build/ovl/gumimenu/o.elf', 0x1F8BC08, 5)):
    p = f'{R}/generated/{f}.cpp'; t = open(p).read(); lo, hi = (int(x, 16) for x in re.search(r'// Address: (0x\w+) - (0x\w+)', t).groups()); w = words(elf if elf[0] == '/' else R + '/' + elf, tab, n)
    assert all(lo <= x < hi for x in w), [hex(x) for x in w]
    a = f'        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x{jr:X}u, 0x0u, PS2Runtime::GuestBranchKind::IndirectJump, "JR")) {{'
    assert t.count(a) == 1 and f'label_{min(w):x}:' in t
    if 'switch (jumpTarget)' in t[t.index(a) - 400:t.index(a)]: print(f, 'was done before'); continue
    t = t.replace(a, '        switch (jumpTarget) {\n' + ''.join(f'            case 0x{x:X}u: goto label_{x:x};\n' for x in sorted(set(w))) + '            default: break;\n        }\n' + a); open(p, 'w').write(t); print(f, [hex(x) for x in sorted(set(w))])
