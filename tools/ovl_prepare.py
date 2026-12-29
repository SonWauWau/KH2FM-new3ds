"""Each overlay -> small ELF at 0x01F18000 + function map + PS2Recomp config. Code is assumed to end at the last 'jr $ra'."""
import os, struct
R = os.path.expanduser('~/kh2-3ds'); B = 0x1f18000
flags = struct.unpack_from('<I', open(R + '/assets/SLPM_666.75', 'rb').read(), 36)[0]
def branch(a, i):
    op = i >> 26
    if op in (4,5,6,7,20,21,22,23) or (op == 1 and ((i >> 16) & 31) in (0,1,2,3,16,17,18,19)) or (op in (16,17,18) and ((i >> 21) & 31) == 8):
        o = i & 0xffff; return a + 4 + ((o ^ 0x8000) - 0x8000) * 4
for n in sorted(os.listdir(R + '/assets/ovl')):
    s = n[4:-2]; d = open(f'{R}/assets/ovl/{n}', 'rb').read(); d += b'\0' * (-len(d) % 4)
    W = struct.unpack('<%dI' % (len(d)//4), d); w = lambda a: W[(a - B)//4]
    end = B + max(i for i, x in enumerate(W) if x == 0x03e00008) * 4 + 8
    fn = []; st = None; far = 0; a = B + 0x14
    calls = {(x & 0x3ffffff) << 2 for x in W[:(end-B)//4] if x >> 26 == 3}
    while a < end:
        i = w(a)
        if st is None:
            if i == 0: a += 4; continue
            st = a; far = 0
        elif a in calls and far < a and w(a - 8) >> 26 in (2, 4): fn.append((st, a)); st = a; far = 0
        t = branch(a, i)
        if t and t < end: far = max(far, t)
        if (i == 0x03e00008 or i >> 26 == 2) and far <= a + 4: fn.append((st, a + 8)); st = None; a += 8; continue
        a += 4
    if st is not None: fn.append((st, end))
    D = f'{R}/build/ovl/{s}'; os.makedirs(D, exist_ok=True); os.makedirs(f'{R}/generated/ovl_{s}', exist_ok=True)
    code = d[:end - B]; data = d[end - B:]; names = b'\0.text\0.data\0.shstrtab\0'
    off = 0x1000; so = off + len(d); sh = so + len(names); sh += -sh % 4
    e = bytearray(sh + 160)
    e[:52] = b'\x7fELF\1\1\1' + bytes(9) + struct.pack('<HHIIIIIHHHHHH', 2, 8, 1, B + 0x14, 52, sh, flags, 52, 32, 1, 40, 4, 3)
    e[52:84] = struct.pack('<8I', 1, off, B, B, len(d), len(d), 7, 0x1000); e[off:so] = d; e[so:so+len(names)] = names
    for k, v in enumerate([(0,)*10, (1,1,6,B,off,len(code),0,0,4,0), (7,1,3,end,off+len(code),len(data),0,0,4,0), (13,3,0,0,so,len(names),0,0,1,0)]):
        struct.pack_into('<10I', e, sh + k*40, *v)
    open(D + '/o.elf', 'wb').write(e)
    with open(D + '/f.csv', 'w') as f:
        f.write('Name,Start,End,Size\n'); f.writelines(f'{s}_{a:08x},0x{a:08X},0x{b:08X},{b-a}\n' for a, b in fn)
    open(D + '/c.toml', 'w').write(f'[general]\ninput = "{D}/o.elf"\nghidra_output = "{D}/f.csv"\noutput = "{R}/generated/ovl_{s}/"\nsingle_file_output = false\npatch_syscalls = false\npatch_cop0 = true\npatch_cache = true\nstubs = []\nskip = []\n')
    S = {a for a, _ in fn}; miss = [hex(c) for c in calls if B <= c < end and c not in S]
    print(s, len(fn), 'functions', end - B, 'code bytes; local calls without a start', len(miss), miss[:4])
