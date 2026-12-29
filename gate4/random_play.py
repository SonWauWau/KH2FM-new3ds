"""Writes a key script: new game, through the first cutscenes to the sandlot, then random play. random_play.py SEED LAST_PICTURE > FILE"""
import random, sys
r = random.Random(int(sys.argv[1])); end = int(sys.argv[2])
for p in (1300, 1500, 1700, 1900, 2100, 2300): print(p, '2000 128 128 6')
for p in range(9000, 18480, 120): print(p, '2000 128 128 6')
p = 18600
while p < end:
    n = r.randrange(10, 120); lx, ly = r.choice([(128, 0), (128, 255), (0, 128), (255, 128), (30, 30), (225, 30), (30, 225), (225, 225), (128, 128)])
    b = r.choice([0, 0, 0x2000, 0x2000, 0x4000, 0x1000, 0x8000, 0x0400, 0x0800, 0x0100, 0x0200, 0x0020, 0x0080, 0x0010, 0x0040, 0x0008, 0x0001 if r.random() < .2 else 0])
    k = r.randrange(4, 12); print(p, f'{b:04x}', lx, ly, k); print(p + k, '0000', lx, ly, n); p += k + n
