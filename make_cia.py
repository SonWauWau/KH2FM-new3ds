#!/usr/bin/env python3
"""Your own disc of Kingdom Hearts II Final Mix -> everything for the SD card of a New 3DS / New 2DS, in the folder "output". Started by START_WINDOWS.bat or make_cia.sh.
It can be stopped and started again at any time: finished steps are not done twice. All work happens in ~/kh2fm-build (KH2_WORK=folder: somewhere else).
KH2_CACHE=folder: downloads are looked for there first. KH2_ONLY=check: only looks at your files.
The programs with a window (builder/ for Windows, desktop/ for Linux and Mac) write files.txt beside this file: game=, english=, german=, output= with the paths of that computer. Then these are taken instead of the folders input and output, and the work stops when the program is closed"""
import os, sys, glob, json, shlex, signal, threading, time, shutil, struct, hashlib, subprocess, tarfile, zipfile, urllib.request, collections
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); INPUT = HERE + '/input'; OUT = os.environ.get('KH2_OUTPUT') or HERE + '/output'
W = os.path.abspath(os.path.expanduser(os.environ.get('KH2_WORK') or '~/kh2fm-build')); HOME = W + '/home'; R = HOME + '/kh2-3ds'; DL = W + '/downloads'; DONE = W + '/done'; LOGS = HERE + '/logs'
CODE = ['gate2', 'gate3', 'gate4', 'gate5', 'gate6', 'gate7', 'gate8', 'tools', 'patches', 'banner']
ELF = 'd869ce4b8edd61cb978c4ff9ede595fe4d7d7b21cbb96a145275217120d8bc87'; IDX = '9da5cd7a973d047907eed373b091d7932c5e7a267fd9d3038898e241b9713c18'
ENGLISH = 'f6ab63086e798f5eb4bd06dcd4422018f01db42af1e561cd81d5582844f7ae4c'      # KH2.IDX of the copy with the English patch, v0.99.15222.0425r
GERMAN = ['German_RevFinal', 'Title_RevFinal', 'GermanBattle1_RevFinal', 'GermanMap_RevFinal', 'GermanBattle2_RevFinal', 'German_RevUndubFinal']
RAW = 'https://raw.githubusercontent.com/'
FILES = {      # what is fetched from others: address, sha256, place
    'kh2idx.txt': (RAW + 'OpenKH/OpenKh/8623094673ff9bd1c685c34f1a6afd495f099326/OpenKh.Kh2/resources/kh2idx.txt', '094bd1f6682b9b3fb7b0a7ce3f0b9cf4b11f34bb829025453e72032766dc08c6', 'external/OpenKh/OpenKh.Kh2/resources/kh2idx.txt'),
    'layout.tsv': (RAW + 'Kozarusa/kh2fm-decomp/3eabd71820d2e3e3dfe75fbf933c33d8609055e0/layout.tsv', '220a4e6ea29b4b5a1e9cce8f609d531b750e86eda0cb84b225cc971e05c40c67', 'external/kh2fm-decomp/layout.tsv'),
    'functions.tsv': (RAW + 'Kozarusa/kh2fm-decomp/3eabd71820d2e3e3dfe75fbf933c33d8609055e0/functions.tsv', '2209f68b2bf92ecce692dd351388f2ba641f0482e5778cb0249d3a09df0408da', 'external/kh2fm-decomp/functions.tsv')}
MAKEROM = ('https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.19.0/makerom-v0.19.0-ubuntu_x86_64.zip', '287b809dec064e0ad597e3d272c49ecb7eed41693d5ee6fef9d8a8aa24c2497e')
IMAGE = 'devkitpro/devkitarm'; LAYERS = [('ea5d3216df1fb580c54c016ee13ff58eb965c0a0b0ef08afd8dfd5a1c03e95a8', 28381973), ('3c5026e520aeec9e208399f6d0a62098d5ee4c13d8cca97cdb9adbc6bb56a1c0', 215133357)]      # devkitPro's own image, version 20260610
GITS = [('https://github.com/ran-j/PS2Recomp.git', 'd21b8ac6cdb50e76e9f5417619cc07d5b4b4dac9', R + '/external/PS2Recomp'), ('https://github.com/simd-everywhere/simde-no-tests.git', 'a532a12ca9bbdc5e6547eb602e6256b71a5377d4', HOME + '/XenonRecomp/thirdparty/simde')]
CPU = os.cpu_count() or 2; RAM = os.sysconf('SC_PAGE_SIZE')*os.sysconf('SC_PHYS_PAGES')/2**30; JOBS = int(os.environ.get('KH2_JOBS') or max(1, min(CPU, int(RAM/1.2))))
WINDOWS = 'microsoft' in os.uname().release.lower() and not os.environ.get('KH2_NATIVE')      # Linux inside Windows. KH2_NATIVE: the program for Linux, started there
class Stop(Exception): pass
PICKED = {}      # what was chosen in the Windows program
def sha(f):
    h = hashlib.sha256()
    with open(f, 'rb') as s:
        while b := s.read(1 << 22): h.update(b)
    return h.hexdigest()
def show(p):
    """a folder the way the person at this PC knows it"""
    return p[5].upper() + ':\\' + p[7:].replace('/', '\\') if WINDOWS and p.startswith('/mnt/') and p[6:7] == '/' else p
def linux(p):
    """D:\\folder -> /mnt/d/folder. A drive that was plugged in later is not there yet: it is added"""
    if p[:1] == '/' and not WINDOWS: return p.rstrip('/') or '/'      # a real Linux, or a Mac (desktop/guest.sh puts its folders at the same place)
    if p[1:2] != ':': raise Stop('This place cannot be read from Linux: ' + p + '\nPlease copy the file to a folder on drive C: and choose it there.')
    m = '/mnt/' + p[0].lower()
    if not os.path.ismount(m): os.makedirs(m, exist_ok=True); subprocess.run(['mount', '-t', 'drvfs', p[0] + ':', m], capture_output=True)
    return (m + '/' + p[2:].replace('\\', '/').strip('/')).rstrip('/')
def picked():
    global OUT
    if not os.path.exists(HERE + '/files.txt'): return
    for l in open(HERE + '/files.txt', encoding='utf-8-sig').read().splitlines():
        k, _, v = l.partition('=')
        if v: PICKED[k] = linux(v)
    for k, v in PICKED.items():
        if k != 'output' and not os.path.exists(v): raise Stop('This is not there any more: ' + show(v) + '\nPlease choose it again.')
    OUT = PICKED.get('output') or OUT
def wait_for_end():
    """the Windows program holds our input open: when it is gone, everything we started has to stop, too"""
    while os.read(0, 1): pass      # not sys.stdin: Python dies at its end when that is still being read
    os.killpg(os.getpgrp(), signal.SIGKILL)
def say(*a): print(*a, flush=True)
def env(**k): return {**os.environ, 'HOME': HOME, 'DEVKITPRO': HOME + '/devkitpro', 'MAKEROM': HOME + '/ctrtools/makerom', 'PATH': W + '/bin:' + os.environ['PATH'], 'PYTHONDONTWRITEBYTECODE': '1', 'KH2_JOBS': str(JOBS), **k}
def run(name, *cmds, **k):
    """commands one after the other, all they say goes into logs/NAME.txt"""
    os.makedirs(LOGS, exist_ok=True); p = f'{LOGS}/{name}.txt'
    with open(p, 'a') as log:
        for c in cmds:
            log.write('\n$ ' + c + '\n'); log.flush()
            if subprocess.run(['bash', '-c', c], cwd=R, env=env(**k), stdin=subprocess.DEVNULL, stdout=log, stderr=log).returncode: raise Stop(f'This step failed: {c}\nThe last lines:\n' + ''.join('   ' + l for l in open(p, errors='replace').read().splitlines(True)[-12:]) + f'\nEverything is in {show(p)}')
# ---- your files
class Iso:
    """just enough of a disc: its files, and the sums of the two that tell which game it is"""
    def __init__(s, f):
        s.f = open(f, 'rb'); s.name = f; s.files = {}; v = s.rd(16*2048, 2048)
        if v[1:6] != b'CD001': raise ValueError
        l, n = struct.unpack_from('<I', v, 158)[0], struct.unpack_from('<I', v, 166)[0]; d = s.rd(l*2048, n); i = 0
        while i < len(d):
            if not d[i]: i = (i//2048 + 1)*2048; continue
            s.files[d[i+33:i+33+d[i+32]].split(b';')[0].decode('latin1')] = (struct.unpack_from('<I', d, i + 2)[0]*2048, struct.unpack_from('<I', d, i + 10)[0]); i += d[i]
    def rd(s, o, n): s.f.seek(o); return s.f.read(n)
    def sum(s, n): return hashlib.sha256(s.rd(*s.files[n])).hexdigest() if n in s.files else ''
    def language(s):
        """which language the menus have: the messages of msg/jp/sys.bar. Where the files lie on the disc and which version of a patch it is does not matter"""
        try:
            img = s.files['KH2.IMG'][0]; b = s.rd(*s.files['KH2.IDX'])
            for k in range(struct.unpack_from('<I', b)[0]):
                h, h2, bd, off, ln = struct.unpack_from('<IHHII', b, 4 + 16*k)
                if (h, h2) == SYS: d = s.rd(img + off*2048, ((bd & 0x3FFF) + 1)*2048 if bd & 0x4000 else ln); d = unpack(d) if bd & 0x4000 else d; break
            else: return ''
        except (KeyError, IndexError, struct.error): return ''
        n = {l: sum(d.count(bytes([1, *(0x9A + ord(c) - 97 for c in w), 1])) for w in W_) for l, W_ in (('English', ('the', 'to', 'you', 'with')), ('German', ('der', 'die', 'und', 'nicht')))}; l = max(n, key=n.get); return l if n[l] >= 50 else ''      # the game's own signs: a = 0x9A, blank = 1
SYS = (0x3A2F587F, 0x329A)      # the two sums of the name msg/jp/sys.bar
def unpack(s):
    """the game's own packing, from the end to the front (as in gate3/kh2fs.py)"""
    i = len(s.rstrip(b'\0')) - 1; key = s[i]; n = int.from_bytes(s[i-4:i], 'big'); i -= 5; o = bytearray(n); d = n - 1
    while d >= 0 and i >= 0:
        c = s[i]; i -= 1
        if c == key and i >= 0:
            k = s[i]; i -= 1
            if k > 0 and i >= 0:
                l = s[i] + 3; i -= 1
                while l and d >= 0: o[d] = o[d+k]; d -= 1; l -= 1
                continue
        o[d] = c; d -= 1
    return bytes(o)
HOW = 'For English the Builder needs a disc image that is patched already: make a second copy of your .iso, put the English patch into it with the ISO patcher from the page of the patch, and choose the new file it makes (usually KH2FM.new.iso, not the one you put in)'
def sort(i, f, notes, asked):
    """what is this disc? -> game, english, german or nothing (then a note says why). asked: the field it was chosen for in the Windows program"""
    if 'SLPM_662.33' in i.files: notes.append(f'"{f}" is the first Japanese Kingdom Hearts II (SLPM-66233), not "Final Mix". You need "Kingdom Hearts II Final Mix" (SLPM-66675)'); return
    if 'SLPM_666.75' not in i.files: notes.append(f'"{f}" is another game or another version. You need the Japanese "Final Mix" (SLPM-66675)'); return
    if i.sum('SLPM_666.75') == ELF and i.sum('KH2.IDX') == IDX:
        if asked in ('english', 'german'): notes.append(f'"{f}" is the disc without any patch. ' + (HOW if asked == 'english' else 'For German choose a copy with the German patch in it, or the folder with the six .kh2patch files'))
        return 'game'
    l = 'English' if os.environ.get('KH2_TRY') and asked != 'german' else i.language()      # KH2_TRY=1: take any translated copy
    if l == 'English':
        if i.sum('KH2.IDX') != ENGLISH and asked in ('english', ''): notes.append(f'"{f}" is English, but not the same copy we tested (v0.99.15222.0425r). It should work all the same')
        if asked == 'game': notes.append(f'"{f}" has the English patch in it. It belongs into the field for English, the game itself must be the disc without a patch')
        if asked == 'german': notes.append(f'"{f}" has the English patch in it, not the German one. It belongs into the field for English')
        return 'english'
    if l == 'German':
        if asked in ('game', 'english'): notes.append(f'"{f}" has the German patch in it. It belongs into the field for German' + (', the game itself must be the disc without a patch' if asked == 'game' else ''))
        return 'german'
    notes.append(f'"{f}" is a patched copy, but its texts are neither English nor German, so it is not used')
def look():
    """what is in the folder input? -> the disc, the English copy, the German copy or the folder with the German patch"""
    disc = english = german = copy = None; notes = []; chd = []
    if not PICKED: os.makedirs(INPUT, exist_ok=True); places = os.walk(INPUT)
    else: places = [(os.path.dirname(PICKED[k]), [], [os.path.basename(PICKED[k])]) for k in ('game', 'english', 'german') if k in PICKED and (k != 'german' or os.path.isfile(PICKED[k]))]
    if PICKED and os.path.isdir(PICKED.get('german', '')): patches = [x for x in os.walk(PICKED['german']) if any(f.endswith('.kh2patch') for f in x[2])]; places += patches
    if PICKED and os.path.isdir(PICKED.get('german', '')) and not patches: notes.append('There are no .kh2patch files in the folder you chose for German')
    asked = lambda p: next((k for k in ('english', 'german', 'game') if PICKED.get(k) == p), '')
    def take(i, p, name):
        nonlocal disc, english, copy; k = sort(i, os.path.basename(name), notes, asked(name))
        if PICKED and k and PICKED.get(k) != name: return      # in the wrong field: the note says so
        if k == 'game': disc = p
        elif k == 'english': english = p
        elif k == 'german': copy = p
    for d, _, F in places:
        if {g + '.kh2patch' for g in GERMAN} <= set(F): german = d
        elif PICKED and d == os.path.dirname(PICKED.get('english', '')) and any(f.endswith('.kh2patch') for f in F): notes.append(f'"{F[0]}" is only the patch. ' + HOW)
        elif any(f.endswith('.kh2patch') for f in F): notes.append('There are .kh2patch files, but not all six of the German patch: ' + ', '.join(g for g in GERMAN if g + '.kh2patch' not in F) + ' missing')
        for f in sorted(F):
            p = os.path.join(d, f)
            if f.lower().endswith('.chd'): chd.append(p); continue
            if os.path.getsize(p) < 1 << 30: 
                if f.lower().endswith(('.zip', '.7z', '.rar')): notes.append(f'"{f}" is packed: unpack it first')
                elif asked(p) and not f.endswith('.kh2patch'): notes.append(f'"{f}" is too small to be the disc')
                continue
            if f.lower().endswith(('.zip', '.7z', '.rar')): notes.append(f'"{f}" is packed: unpack it first'); continue
            try: i = Iso(p)
            except Exception: notes.append(f'"{f}" is not a disc image I can read (it must be an .iso)'); continue
            take(i, p, p)
    if PICKED and not disc and PICKED.get('game') not in chd: return disc, english, german or copy, list(dict.fromkeys(notes))      # the game is wrong: say so before the long unpacking
    for p in chd:
        o = W + '/chd/' + hashlib.sha256((os.path.basename(p) + str(os.path.getsize(p))).encode()).hexdigest()[:12] + '.iso'
        if not os.path.exists(o):
            say(f'   Unpacking "{os.path.basename(p)}" (a few minutes) ...'); os.makedirs(W + '/chd', exist_ok=True)
            if subprocess.run([sys.executable, HERE + '/tools/unchd.py', p, o + '.part'], stdout=subprocess.DEVNULL).returncode: os.path.exists(o + '.part') and os.remove(o + '.part'); notes.append(f'"{os.path.basename(p)}" could not be unpacked. Turn it into an .iso first (chdman extractdvd, or extractcd if it was made as a CD) and choose that'); continue
            os.replace(o + '.part', o)
        try: i = Iso(o)
        except Exception: notes.append(f'"{os.path.basename(p)}" is not a disc I can read'); continue
        take(i, o, p)
    return disc, english, german or copy, list(dict.fromkeys(notes))
# ---- downloads
def fetch(url, want, to, head={}, size=0):
    if os.path.exists(to) and sha(to) == want: return to
    os.makedirs(os.path.dirname(to), exist_ok=True); c = os.environ.get('KH2_CACHE')
    if c and os.path.exists(c + '/' + os.path.basename(to)): shutil.copy(c + '/' + os.path.basename(to), to + '.part')
    else:
        for k in range(4):
            try:
                with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'kh2fm-new3ds-build', **(head() if callable(head) else head)}), timeout=60) as r, open(to + '.part', 'wb') as o: shutil.copyfileobj(r, o, 1 << 20)
                break
            except OSError as e:
                if k == 3: raise Stop(f'Could not download {url}\n({e}). Is the internet working? Then just start again.')
                time.sleep(3*(k + 1))
    if sha(to + '.part') != want: os.remove(to + '.part'); raise Stop(f'The download is damaged or was changed: {url}\nJust start again. If it stays like this, please open an issue.')
    os.replace(to + '.part', to); return to
def docker():
    t = json.load(urllib.request.urlopen(f'https://auth.docker.io/token?service=registry.docker.io&scope=repository:{IMAGE}:pull', timeout=60))['token']; return {'Authorization': 'Bearer ' + t}
def step_downloads():
    for n, (u, h, p) in FILES.items(): f = fetch(u, h, DL + '/' + n); os.makedirs(os.path.dirname(f'{R}/{p}'), exist_ok=True); shutil.copy(f, f'{R}/{p}')
    z = fetch(*MAKEROM, DL + '/makerom.zip'); os.makedirs(HOME + '/ctrtools', exist_ok=True); m = zipfile.ZipFile(z); open(HOME + '/ctrtools/makerom', 'wb').write(m.read(next(n for n in m.namelist() if n.rsplit('/', 1)[-1] == 'makerom'))); os.chmod(HOME + '/ctrtools/makerom', 0o755)
    for u, c, d in GITS:
        if subprocess.run(['git', '-C', d, 'rev-parse', '-q', '--verify', 'HEAD'], capture_output=True, text=True).stdout.strip() != c:
            shutil.rmtree(d, ignore_errors=True); os.makedirs(d); q = f"cd '{d}' && git init -q && git remote add origin {u} && git fetch -q --depth 1 origin {c} && git checkout -q FETCH_HEAD"; run('downloads', q)
def step_devkit():
    p = HOME + '/devkitpro'; shutil.rmtree(p, ignore_errors=True)
    for i, (h, n) in enumerate(LAYERS):
        say(f'      part {i + 1} of {len(LAYERS)}, {n >> 20} MB'); f = fetch(f'https://registry-1.docker.io/v2/{IMAGE}/blobs/sha256:{h}', h, f'{DL}/layer{i + 1}.tar.gz', docker)
        if subprocess.run(['tar', '-xzf', f, '-C', HOME, '--strip-components=1', '--no-same-owner', 'opt/devkitpro'], stderr=subprocess.DEVNULL).returncode and i == len(LAYERS) - 1 and not os.path.exists(p + '/devkitARM/bin/arm-none-eabi-g++'): raise Stop('The compiler for the 3DS could not be unpacked')
    if subprocess.run([p + '/devkitARM/bin/arm-none-eabi-g++', '--version'], capture_output=True).returncode: raise Stop('The compiler for the 3DS does not start on this computer (it needs a 64 bit PC)')
# ---- the steps
def step_recompiler():
    P = R + '/external/PS2Recomp'; run('recompiler', f"cd {P} && git checkout -q -- . && for p in {R}/patches/*.patch; do git apply --whitespace=nowarn $p || exit 1; done",
        f'cmake -S {P} -B {R}/build/ps2recomp -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS2X_BUILD_RUNTIME=OFF -DPS2X_BUILD_ANALYZER=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_BUILD_STUDIO=OFF', f'ninja -C {R}/build/ps2recomp ps2_recomp')
def step_program(): run('program', f'python3 tools/iso_extract.py disc.iso assets', 'python3 tools/overlays.py', 'python3 tools/vu_extract.py', 'python3 tools/lists.py')
def step_translate():
    run('translate', 'mkdir -p build/map1 generated/main', 'python3 -I tools/make_function_map.py assets/SLPM_666.75 external/kh2fm-decomp/layout.tsv external/kh2fm-decomp/functions.tsv build/map1/functions.csv', 'python3 tools/ovl_prepare.py',
        'for s in gumibattle gumimenu movie shop title; do cp build/ovl/$s/f.csv build/map1/f_$s.csv; done', 'bash tools/regenerate.sh', 'python3 tools/make_arm_build.py')
def step_lean(): run('lean', 'python3 tools/lean_sum.py', 'python3 tools/lean_all.py')
def step_sound(): run('sound', 'mkdir -p build/snd', 'python3 gate7/sndgen.py', 'python3 gate6/vugen.py build/vuprog build/vu_programs.h', 'mkdir -p build/gate4fast && FAST=1 ONLYFILES=1 python3 gate4/build.py')
def step_app():
    for o in glob.glob(R + '/build/gate5/*.o'): os.remove(o)      # our own parts: always all of them, it takes seconds. A Builder before this one may have left old ones
    run('app', 'mkdir -p build/game/romfs', 'bash gate7/build.sh')
def step_models():
    k = code('gate3', 'gate6'); c = R + '/build/conv/code.txt'      # another version of the converter: all of them again
    if os.path.exists(R + '/build/conv') and not (os.path.exists(c) and open(c).read() == k): shutil.rmtree(R + '/build/conv')
    os.makedirs(R + '/build/conv', exist_ok=True); open(c, 'w').write(k); L = [(k, n) for k, f in (('room', 'rooms'), ('char', 'objs')) for n in open(f'{R}/build/all_{f}.txt').read().split()] + [('gumi', f'gm{i:02d}') for i in range(9)] + [('npack', 'worldobj'), ('gumimenu', 'gumiobj')]
    todo = [x for x in L if not os.path.exists(f'{R}/build/conv/{x[0]}_{x[1]}.ok')]; bad = []; t0 = last = time.time(); n = 0
    def one(x):
        r = subprocess.run([sys.executable, 'gate6/pack7.py', *x], cwd=R, env=env(OPENBLAS_NUM_THREADS='1', OMP_NUM_THREADS='1'), stdin=subprocess.DEVNULL, capture_output=True, text=True)
        if r.returncode: bad.append((x, r.stderr[-600:])); return
        f = f'{R}/build/conv/{x[0]}_{x[1]}.ok'; open(f + '.part', 'w').write(r.stdout.rstrip('\n') + '\n'); os.replace(f + '.part', f)
    with ThreadPoolExecutor(max(1, min(CPU, int(RAM/.4)))) as P:      # they need little memory
        for _ in P.map(one, todo):
            n += 1
            if time.time() - last > 20: last = time.time(); say(f'      {n} of {len(todo)}' + (f', at most {max(1, round((last - t0)/n*(len(todo) - n)/60))} min left' if n > 100 else ''))
    if bad: open(LOGS + '/models.txt', 'w').write('\n'.join(f'{x}: {e}' for x, e in bad)); raise Stop(f'{len(bad)} models could not be converted, the first one: {bad[0][0]}\n{bad[0][1]}\nAll of them are in logs/models.txt. Start again to try only these.')
    run('models', 'mkdir -p build/game', 'python3 gate7/pack.py')
def step_movies(): run('movies', 'mkdir -p build/game build/movie_tmp', 'g++ -O2 -o build/game/etcenc gate7/etcenc.cpp', 'python3 gate7/movie.py all', 'python3 gate7/movie.py disc0 $PWD/build/game/disc.0')
def step_german(): run('german', 'mkdir -p build/game', 'if [ -e build/german/de.iso ]; then python3 gate8/from_disc.py; fi', 'g++ -O2 -o build/packer gate8/pack.cpp', 'python3 gate8/german.py german')
def step_english(): run('english', 'mkdir -p build/game', 'g++ -O2 -o build/packer gate8/pack.cpp', 'python3 gate8/english.py')
def step_original(): run('original', 'mkdir -p build/game', 'g++ -O2 -o build/packer gate8/pack.cpp', 'python3 gate8/german.py original')
def step_card():
    os.makedirs(OUT + '/cias', exist_ok=True); shutil.copy(R + '/build/game/kh2game.cia', OUT + '/cias/kh2game.cia'); os.makedirs(OUT + '/kh2', exist_ok=True)
    for f in os.listdir(OUT + '/kh2'):      # card.sh leaves files alone that have the right size: an older one must not stay
        a, b = f'{OUT}/kh2/{f}', f'{R}/build/game/{f}'
        if f.endswith('.part') or (os.path.exists(b) and os.path.getmtime(b) > os.path.getmtime(a)): os.remove(a)
    run('card', 'bash gate7/card.sh ' + shlex.quote(OUT))
def link(to, at):
    if os.path.lexists(at): os.remove(at)
    if to: os.symlink(to, at)
def bring(a, b):
    """copies one of our files only if it is another one, and then with the time of now. ninja compares times: everything out of the Windows program is dated 2026-01-01, a changed file would look old, and the app would silently keep the old code"""
    if not (os.path.exists(b) and open(a, 'rb').read() == open(b, 'rb').read()): shutil.copyfile(a, b)
    shutil.copymode(a, b); return b
def code(*dirs):
    h = hashlib.sha256()
    for d in dirs:
        for r, D, F in os.walk(f'{HERE}/{d}'):
            D[:] = sorted(x for x in D if x != '__pycache__')
            for f in sorted(F): h.update(f.encode() + open(os.path.join(r, f), 'rb').read())
    return h.hexdigest()
def main():
    say('\n  KINGDOM HEARTS II FINAL MIX for New 3DS / New 2DS\n  builds your own app from your own disc\n')
    if ' ' in W: raise Stop('The work folder must not have a space in its name: ' + W)
    picked(); say('Looking at your files ...'); os.makedirs(W, exist_ok=True); os.makedirs(OUT, exist_ok=True); disc, english, german, notes = look()
    for n in notes: say('   ! ' + n)
    for k, x, n in (('english', english, 'English'), ('german', german, 'German')):      # chosen, but no good: say so now and not after an hour
        if k in PICKED and disc and not x: raise Stop(f'What you chose for {n} cannot be used, the line with the ! above says why. Choose another one, or leave {n} empty.')
    if not disc and PICKED: raise Stop('The game you chose is not the right one. It must be the .iso of the Japanese "Kingdom Hearts II Final Mix" (SLPM-66675), not patched. The line with the ! above says what is wrong with it.')
    if not disc: raise Stop('I did not find the game. Put the .iso of the Japanese "Kingdom Hearts II Final Mix" (SLPM-66675, not patched) into this folder:\n   ' + show(INPUT) + '\nThe name of the file does not matter. Then start again.' + ('\n(The unpatched disc is needed even with a translation: the app is made from it.)' if english or notes else ''))
    say(f'   Game:    {os.path.basename(disc)}   OK'); say('   English: ' + ('yes' if english else 'no (put a copy with the English patch by Crazycatz00 beside it, .iso or .chd)')); say('   German:  ' + ('yes' if german else 'no (put a copy with the German patch beside it, .iso or .chd, or its six .kh2patch files)'))
    if not english and not german: say('   Without a translation the menus and texts are Japanese (the voices are English).')
    if os.environ.get('KH2_ONLY') == 'check': return
    real = '/mnt/c' if 'microsoft' in os.uname().release.lower() and os.path.isdir('/mnt/c') and not W.startswith('/mnt/') else W; needs = collections.Counter()      # inside Windows the disk of Linux only looks big: what counts is drive C:
    if not os.path.exists(DONE + '/models'): needs[real] += 16
    if not os.path.exists(OUT + '/kh2/models.bin'): needs[real if os.stat(OUT).st_dev == os.stat(real).st_dev else OUT] += 8
    for d, need in needs.items():
        if (f := shutil.disk_usage(d).free/2**30) < need: raise Stop(f'Not enough room: {need} GB are needed on {"drive C:" if d == "/mnt/c" else show(d)}, {f:.0f} GB are free')
    if RAM < 3.5: say(f'   ! Only {RAM:.1f} GB of memory for this. It may be too little: close other programs. A PC with 8 GB or more is better.')
    os.makedirs(DONE, exist_ok=True); os.makedirs(R, exist_ok=True); shutil.rmtree(LOGS, ignore_errors=True); os.makedirs(LOGS)
    for d in CODE: shutil.copytree(f'{HERE}/{d}', f'{R}/{d}', dirs_exist_ok=True, ignore=shutil.ignore_patterns('__pycache__'), copy_function=bring)
    link(disc, R + '/disc.iso'); os.makedirs(R + '/build/german', exist_ok=True); copy = german and os.path.isfile(german); link(german if copy else None, R + '/build/german/de.iso'); link(R + '/build/german/patch' if copy else german, R + '/german_patch'); copy or shutil.rmtree(R + '/build/german/patch', ignore_errors=True); os.makedirs(R + '/build/english', exist_ok=True); link(english, R + '/build/english/en.iso')
    os.makedirs(W + '/bin', exist_ok=True); ninja = shutil.which('ninja'); open(W + '/bin/ninja', 'w').write(f'#!/bin/sh\nexec {ninja} -j {JOBS} "$@"\n'); os.chmod(W + '/bin/ninja', 0o755)
    size = lambda f: f'{os.path.basename(f)} {os.path.getsize(f)}' if f else 'none'
    lang = size(english) + (Iso(english).sum('KH2.IDX') if english else '') + ('none' if not german else size(german) + Iso(german).sum('KH2.IDX') if copy else size(german + '/German_RevFinal.kh2patch')); T = code('tools', 'patches'); conv = code('gate3', 'gate6')
    steps = [('downloads', 'Getting the tools', step_downloads, repr((FILES, MAKEROM, GITS))), ('devkit', 'Getting the compiler for the 3DS (233 MB)', step_devkit, repr(LAYERS)), ('recompiler', 'Building the translator', step_recompiler, code('patches')),
        ('program', 'Reading the program from your disc', step_program, T), ('translate', 'Translating the PS2 program', step_translate, T), ('lean', 'Making the translation fast', step_lean, T), ('sound', 'Translating sound and graphics programs', step_sound, T + code('gate2', 'gate4', 'gate6', 'gate7')),
        ('models', 'Converting 2,500 rooms and characters (the longest step)', step_models, conv), ('movies', 'Converting the 12 movies', step_movies, code('gate3'))]
    if german: steps.append(('german', 'Preparing German', step_german, lang + code('gate8')))
    if english: steps.append(('english', 'Preparing English', step_english, lang + code('gate8')))
    if not english: steps.append(('original', 'Preparing the button pictures', step_original, code('gate8')))
    for n in ('german', 'english', 'original'):
        if n not in [s[0] for s in steps]:
            for x in ('bin', 'idx'): 
                for p in (f'{R}/build/game/{n}.{x}', f'{OUT}/kh2/{n}.{x}'):
                    if os.path.exists(p): os.remove(p)
            if os.path.exists(f'{DONE}/{n}'): os.remove(f'{DONE}/{n}')
    steps += [('app', 'Building the app', step_app, T + lang + code('gate2', 'gate4', 'gate5', 'gate6', 'gate7', 'gate8', 'banner')), ('card', 'Putting everything for the SD card together', step_card, None)]; again = False; t0 = time.time()
    for i, (n, t, f, key) in enumerate(steps):
        d = f'{DONE}/{n}'; key = key and hashlib.sha256(key.encode()).hexdigest()
        if key and os.path.exists(d) and open(d).read() == key and not (again and n in ('translate', 'lean', 'sound', 'app')): say(f'[{i + 1:2}/{len(steps)}] {t}: already done'); continue
        say(f'[{i + 1:2}/{len(steps)}] {t} ...'); s = time.time(); again |= n in ('recompiler', 'program', 'translate', 'lean', 'sound'); os.path.exists(d) and os.remove(d); f(); key and open(d, 'w').write(key); say(f'      done, {(time.time() - s)/60:.1f} min')
    say(f'\n  FINISHED after {(time.time() - t0)/60:.0f} minutes.\n\n  Now copy BOTH folders from here onto the SD card of your 3DS (to the top, not into another folder):\n     {show(OUT + '/cias')}\n     {show(OUT + '/kh2')}\n  Then install cias/kh2game.cia with FBI. The rest is in the README.\n  Keep these files to yourself: they contain the game.\n')
if __name__ == '__main__':
    if os.path.exists(HERE + '/files.txt') and os.environ.get('KH2_WINDOW'): os.getpgrp() == os.getpid() or os.setpgid(0, 0); threading.Thread(target=wait_for_end, daemon=True).start()
    try: main()
    except Stop as e: say('\n  STOPPED\n  ' + str(e).replace('\n', '\n  ') + '\n'); sys.exit(1)
    except KeyboardInterrupt: say('\n  Stopped by you. Start again to go on where it was.\n'); sys.exit(1)
