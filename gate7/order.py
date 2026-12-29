"""The order of the functions in the app: the ones the game uses most come first, close together. The 2DS's processor remembers the places of only a few pages of 4 KB at a time and its fast memory is small; scattered over 6 MB the same code
is slower there (the emulator does not show it). Only the order changes, not one instruction.
order.py profile NAME REC FROM TO: a time profile of a recording on the PC -> build/order/NAME.raw (with the callers). order.py: build/order/*.raw -> build/game/order.ld, for the linker's --section-ordering-file"""
import sys, os, re, subprocess, collections, bisect, glob
os.chdir(os.path.expanduser('~/kh2-3ds')); D = 'build/order/'; os.makedirs(D, exist_ok=True); EXE = 'build/gate4fast/kh2pc'; X = os.path.expanduser('~/devkitpro/devkitARM/bin/arm-none-eabi-')
def symbols(exe):
    S = sorted((int(p[0], 16), p[2]) for p in (l.split(' ', 2) for l in subprocess.run(['nm', exe], capture_output=True, text=True).stdout.split('\n')) if len(p) == 3 and p[0] and p[1] in 'tTwW'); return [s[0] for s in S], [s[1] for s in S]
key = lambda n: (m := re.search(r'_0x([0-9a-f]+)', n)) and ('t' if n.startswith(('t_', '_ZL')) or re.match(r'_Z\d+t_', n) else '') + m[1] or re.sub(r'^_ZN?L?K?', '', n)
if sys.argv[1:2] == ['profile']:
    n, r, a, b = sys.argv[2:6]; C = f'{D}card_{n}'; subprocess.run(['rm', '-rf', C]); subprocess.run(['cp', '-r', 'build/from2ds/run2/save', C]); W = open(f'build/scr/{r}.rec.warp').read().replace('\n', ' ')
    subprocess.run(['timeout', '580', EXE, '-n', str(int(b) + 3)], env=dict(os.environ, PROF=f'{a} {b}', LANGUAGE='german', KEYS='/dev/null', REPLAY=f'build/scr/{r}.rec', WARP=W, CARD=C, SOUND='1', STORE='1'), stdout=open(f'{D}{n}.txt', 'w'), stderr=subprocess.STDOUT)
    K, N = symbols(EXE); c = collections.Counter()
    for l in open('build/gate4/prof.txt'):
        for i, x in enumerate(l.split()):
            j = bisect.bisect(K, int(x, 16)) - 1
            if j >= 0: c[N[j]] += 1 if i == 0 else .2      # who only calls runs, too
    open(f'{D}{n}.raw', 'w').write('\n'.join(f'{v:.1f} {k}' for k, v in c.most_common())); print(n, len(c), 'functions'); sys.exit()
c = collections.Counter()
for f in sorted(glob.glob(D + '*.raw')) or sorted(glob.glob('gate7/order/*.txt')):      # gate7/order: the ones measured by us
    L = [l.split(' ', 1) for l in open(f)]; t = sum(float(v) for v, _ in L)
    for v, n in L: c[key(n.strip())] += float(v)/t
arm = {}
MAP = next((m for m in ('build/game/kh2game.map', 'build/gate5/kh2gate5.map') if os.path.exists(m)), None)
for l in open(MAP) if MAP else []:
    if m := re.match(r' \.text\.(\S+)', l): arm.setdefault(key(m[1]), m[1])
L = [arm[k] for k, _ in c.most_common() if k in arm]
open('build/game/order.ld', 'w').write('.text : {\n KEEP(*(.crt0))\n KEEP(*(.init))\n' + ''.join(f' *(.text.{n})\n' for n in dict.fromkeys(L)) + '}\n'); print('order:', len(L), 'functions first,', len(c) - len(L), 'not found')
