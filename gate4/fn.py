"""Shows a function in our translation, with the PS2 instructions. usage: fn.py ADDRESS [mips|callers|cpp] ..."""
import sys, re, glob, os
R = os.path.expanduser('~/kh2-3ds'); M = ['main', 'ovl_title', 'ovl_shop', 'ovl_movie', 'ovl_gumibattle', 'ovl_gumimenu']
def mips(a):
    for m in M:
        for f in glob.glob(f'{R}/generated/{m}/*_0x{a}.cpp'):
            print('==', m, os.path.basename(f)); [print('  ', l.strip()[3:]) for l in open(f) if '// 0x' in l and not l.strip().startswith('#')]
def cpp(a):
    for f in glob.glob(f'{R}/build/leanall/*/u*.cpp'):
        for q in re.finditer(r'^\w[\w ]*\b\w+_0x' + a + r'\([^\n]*\)\n\{\n.*?^\}', open(f).read(), re.M | re.S): print(q[0])
def callers(a):
    n = int(a, 16); j = f'func_{n:X}'
    for m in M:
        for f in glob.glob(f'{R}/generated/{m}/*.cpp'):
            t = open(f).read()
            for q in re.finditer(r'// (0x\w+): \S+\s+(jal|j)\s+' + j + r'\b', t): print('  ', m, os.path.basename(f)[:-4], q[1], q[2])
if __name__ == '__main__':
    k = 'mips'
    for a in sys.argv[1:]:
        if a in ('mips', 'cpp', 'callers'): k = a
        else: globals()[k](a.lower().replace('0x', ''))
