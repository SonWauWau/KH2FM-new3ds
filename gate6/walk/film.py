#!/usr/bin/env python3
"""Films for the emulator's own controller (Azahar -p). film.py make EMPTY.ctm OUT.ctm START_SECOND = every direction and button in turn | film.py check play.bin = did each one arrive as the right PS2 button?"""
import sys, struct, numpy as np
A, B, SEL, START, RIGHT, LEFT, UP, DOWN, RR, LL, X, Y = (1 << i for i in range(12))
# name, buttons, circle pad, c-stick, ZL, ZR  ->  PS2 buttons, left stick, right stick (-1, 0, 1: x right, y down)
P = [('circle pad right', 0, (156, 0), (0, 0), 0, 0, 0, (1, 0), (0, 0)), ('circle pad left', 0, (-156, 0), (0, 0), 0, 0, 0, (-1, 0), (0, 0)), ('circle pad up', 0, (0, 156), (0, 0), 0, 0, 0, (0, -1), (0, 0)), ('circle pad down', 0, (0, -156), (0, 0), 0, 0, 0, (0, 1), (0, 0)),
     ('C-stick right', 0, (0, 0), (156, 0), 0, 0, 0, (0, 0), (1, 0)), ('C-stick left', 0, (0, 0), (-156, 0), 0, 0, 0, (0, 0), (-1, 0)), ('C-stick up', 0, (0, 0), (0, 156), 0, 0, 0, (0, 0), (0, -1)), ('C-stick down', 0, (0, 0), (0, -156), 0, 0, 0, (0, 0), (0, 1)),
     ('A circle', A, (0, 0), (0, 0), 0, 0, 0x2000, (0, 0), (0, 0)), ('B cross', B, (0, 0), (0, 0), 0, 0, 0x4000, (0, 0), (0, 0)), ('X triangle', X, (0, 0), (0, 0), 0, 0, 0x1000, (0, 0), (0, 0)), ('Y square', Y, (0, 0), (0, 0), 0, 0, 0x8000, (0, 0), (0, 0)),
     ('L L1', LL, (0, 0), (0, 0), 0, 0, 0x400, (0, 0), (0, 0)), ('R R1', RR, (0, 0), (0, 0), 0, 0, 0x800, (0, 0), (0, 0)), ('ZL L2', 0, (0, 0), (0, 0), 1, 0, 0x100, (0, 0), (0, 0)), ('ZR R2', 0, (0, 0), (0, 0), 0, 1, 0x200, (0, 0), (0, 0)),
     ('up', UP, (0, 0), (0, 0), 0, 0, 0x10, (0, 0), (0, 0)), ('right', RIGHT, (0, 0), (0, 0), 0, 0, 0x20, (0, 0), (0, 0)), ('down', DOWN, (0, 0), (0, 0), 0, 0, 0x40, (0, 0), (0, 0)), ('left', LEFT, (0, 0), (0, 0), 0, 0, 0x80, (0, 0), (0, 0)),
     ('START alone', START, (0, 0), (0, 0), 0, 0, None, 0, 0), ('SELECT alone', SEL, (0, 0), (0, 0), 0, 0, None, 0, 0), ('running with B', B, (110, 110), (0, 0), 0, 0, 0x4000, (1, -1), (0, 0)), ('START + SELECT', START | SEL, (0, 0), (0, 0), 0, 0, 'end', 0, 0)]
HOLD, GAP = 1.0, 0.7
if sys.argv[1] == 'make':
    b = bytearray(open(sys.argv[2], 'rb').read()); t0 = float(sys.argv[4]); n = 0; ir = 0
    for o in range(256, len(b) - 6, 7):
        if b[o] == 0: t = n / 234; n += 1
        elif b[o] == 4: t = ir / (n and 16441 / 38474 * 234) ; ir += 1
        else: continue
        k = int((t - t0) // (HOLD + GAP)) if t >= t0 else -1
        if k < 0 or (t - t0) % (HOLD + GAP) > HOLD or k >= len(P): continue
        _, bt, c, s, zl, zr, *_ = P[k]
        if b[o] == 0: struct.pack_into('<Hhh', b, o + 1, bt, *c)
        else: struct.pack_into('<hhBB', b, o + 1, *s, zl, zr)
    open(sys.argv[3], 'wb').write(b); print(f'{len(P)} tries, {t0:.0f} to {t0 + len(P) * (HOLD + GAP):.0f} s of {n / 234:.0f}')
elif sys.argv[1] == 'touch':      # film.py touch EMPTY.ctm OUT.ctm START_SECOND: touch (60 a second), walk 12 s, touch (30), walk 8 s, START + SELECT
    b = bytearray(open(sys.argv[2], 'rb').read()); t0 = float(sys.argv[4]); n = m = 0
    for o in range(256, len(b) - 6, 7):
        if b[o] == 0:
            t = n / 234 - t0; n += 1; k = START | SEL if 23 <= t < 25 else 0; w = 1 <= t < 13 or 14 <= t < 22; r = int(t) % 4; struct.pack_into('<Hhh', b, o + 1, k, *(((0, 156), (156, 0), (0, -156), (-156, 0))[r] if w else (0, 0)))
        elif b[o] == 1: t = m / 234 - t0; m += 1; on = 0 <= t < .4 or 13.2 <= t < 13.6; struct.pack_into('<HHBB', b, o + 1, 160 if on else 0, 120 if on else 0, on, 0)
    open(sys.argv[3], 'wb').write(b); print(f'touches at {t0:.0f} s and {t0 + 13.2:.1f} s of {n / 234:.0f}, {m / 234:.0f} s of touch records')
else:
    w = np.fromfile(sys.argv[2], '<u4'); end, ni = int(w[2]), int(w[3]); I = w[8:8 + 2 * ni].reshape(-1, 2); L = []
    for i, (f, v) in enumerate(I):
        v = int(v); s = v >> 16; e = int(I[i + 1][0]) if i + 1 < ni else end; q = (v & 0xFFFF, (s & 31) - 15, 15 - (s >> 5 & 31), (s >> 10 & 7) - 3, 3 - (s >> 13 & 7))
        if any(q) and e - int(f) > 20: L.append((int(f), e - int(f), q))
    want = [p for p in P if p[6] not in (None, 'end')]; bad = 0; g = lambda v: (v > 0) - (v < 0)
    for i, p in enumerate(want):
        if i >= len(L): print(f'{p[0]:18} DID NOT ARRIVE'); bad += 1; continue
        f, n, q = L[i]; ok = q[0] == p[6] and (g(q[1]), g(q[2])) == p[7] and (g(q[3]), g(q[4])) == p[8]; bad += not ok; print(f'{p[0]:18} picture {f}, {n:3} long: buttons {q[0]:04x} left {q[1]:3} {q[2]:3} right {q[3]:2} {q[4]:2}  {"right" if ok else "WRONG"}')
    if len(L) != len(want): print(len(L) - len(want), 'more than expected', L[len(want):][:4]); bad += 1
    print('end in picture', end, '| ALL RIGHT' if not bad else f'| {bad} WRONG'); sys.exit(bool(bad))
