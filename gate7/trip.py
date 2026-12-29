"""Visits every room of the game on the PC, from a saved game, by jumping there: several games at once, each some rooms. Where a game stops, a new one goes on with the room after it.
usage: trip.py NAME [worlds...]   -> build/trip/NAME/: ROOM.txt (what was wrong), sheet_*.png (a picture of every room), summary.txt
Environment: SAVE=folder of the memory card (build/scr/card_load), LEN=pictures in each room (420), FLAGS="800 834" (story flags raised first), EXTRA=script lines in each room, SET="W R E MAP FIGHT EVENT;..." instead of all rooms, JOBS=games at once"""
import os, re, subprocess, sys, shutil, glob, zlib
from concurrent.futures import ThreadPoolExecutor
R = os.path.expanduser('~/kh2-3ds'); os.chdir(R); sys.path[:0] = [R + '/gate3']; import kh2fs as K
W = 'zz es tt di hb bb he al mu po lk lm dc wi nm wm ca tr eh'.split(); name = sys.argv[1]; D = f'{R}/build/trip/{name}'; os.makedirs(D, exist_ok=True)
LEN = int(os.environ.get('LEN', 420)); SAVE = os.environ.get('SAVE', 'build/scr/card_load'); JOBS = int(os.environ.get('JOBS', 9)); START = 2700
rooms = []
if os.environ.get('SET'): rooms = [tuple(x.split()) for x in os.environ['SET'].split(';') if x.strip()]
else:
    every = set(K.names()); have = {n[4:8] for n in every if re.fullmatch(r'ard/\w\w\d\d\.ard', n) and f'map/jp/{n[4:8]}.map' in every}
    rooms = [(f'{W.index(n[:2]):x}', f'{int(n[2:]):x}', '0', 'ffff', 'ffff', 'ffff') for n in sorted(have, key=lambda n: (W.index(n[:2]), n)) if len(sys.argv) < 3 or n[:2] in sys.argv[2:]]
def label(r): s = f'{W[int(r[0], 16)]}{int(r[1], 16):02d}'; return s + ''.join('_' + x for x in r[2:]) if r[2:] != ('0', 'ffff', 'ffff', 'ffff') else s
load = open('gate7/load.scr').read(); load = '\n'.join(l for l in load.split('\n') if l and l[0] != '#' and not l.startswith(('say', 'wait 6', 'end')) or l == 'wait 60').replace('at 1500', 'at 1500')
def game(job, part):
    """plays these rooms; returns [(room, problems)]"""
    out = []; n = 0
    while part:
        tag = f'{job}_{n}'; n += 1; card = f'{D}/card_{tag}'; shutil.rmtree(card, True); shutil.copytree(SAVE, card); s = load + '\n'
        if os.environ.get('FLAGS'): s += f"at {START - 60}\nflags {os.environ['FLAGS']}\n"
        for i, r in enumerate(part): s += f'at {START + i * LEN}\nwarp {" ".join(r)}\nwait 40\nplay {LEN - 120}\n' + os.environ.get('EXTRA', '').replace(';', '\n') + f'\nat {START + (i + 1) * LEN - 8}\nsay {label(r)}\n'
        s += 'wait 6\nend\n'; open(f'{D}/{tag}.scr', 'w').write(s); last = START + len(part) * LEN + 20
        G = '0 40 ' + ' '.join(f'{START + (i + 1) * LEN - 8} {START + (i + 1) * LEN - 4}' for i in range(len(part)))
        e = dict(os.environ, KEYS='/dev/null', SCRIPT=f'{D}/{tag}.scr', REC=f'{D}/{tag}.rec', CARD=card, SOUND='1', STORE='1', LIVE='0 1000000', GFX=G, GFXOUT=f'{D}/{tag}.gfx', MODELS=os.environ.get('MODELS', ''))
        if not e['MODELS']: del e['MODELS']
        if os.environ.get('LOADS'): e['LOAD'] = f'{D}/{tag}.load'      # how much work the effects are (gate4/live.cpp)
        with open(f'{D}/{tag}.txt', 'wb') as f:
            try: c = subprocess.run(['build/gate4fast/kh2pc', '-n', str(last), '-v'], stdout=f, stderr=subprocess.STDOUT, env=e, timeout=1500).returncode
            except subprocess.TimeoutExpired: c = 'TIME'
        t = open(f'{D}/{tag}.txt', errors='replace').read(); L = t.split('\n'); at = -1; prob = {}; said = set()
        for l in L:
            m = re.match(r'SCRIPT (\d+) warp', l)
            if m: at += 1; continue
            m = re.match(r'SCRIPT says (\S+)', l)
            if m: said.add(m[1]); continue
            if at < 0 or at >= len(part): continue
            q = None
            m = re.match(r'(LIST|FLAT)S? \d+ .*?(\d+) unknown, (\d+) bones missing', l)
            if m and (m[2] != '0' or m[3] != '0'): q = f'{m[2]} unknown, {m[3]} bones missing'
            elif 'NOT KNOWN' in l or l.startswith('STORE') or 'cannot' in l or 'not there' in l and 'file' in l or 'gave up' in l: q = re.sub(r'^\[[^]]*\] |\b\d{4,}\b', '', l)[:150]
            if q: prob.setdefault(at, {}); prob[at][q] = prob[at].get(q, 0) + 1
        dead = c != 0 or 'SCRIPT over' not in t; k = len(part) if not dead else max(at, 0) + 1
        for i in range(k):
            p = [f'{v} x {q}' for q, v in sorted(prob.get(i, {}).items(), key=lambda x: -x[1])[:8]]
            if dead and i == k - 1: j = next((j for j, l in enumerate(L) if l.startswith('STOP') or 'STOP.' in l), len(L)); p = [f'STOPPED ({c}): ' + (L[j - 1] if j < len(L) else L[-2] if len(L) > 1 else '')[:200]] + ['   ' + x[:150] for x in L[j + 1:j + 7]] + p
            out.append((part[i], p))
        x = f'{D}/ppm_{tag}'; shutil.rmtree(x, True); os.makedirs(x)
        try: subprocess.run(['build/play/kh2gfx', f'{D}/{tag}.gfx', x], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=900)
        except subprocess.TimeoutExpired: pass
        os.remove(f'{D}/{tag}.gfx')
        for i in range(k):
            b = START + (i + 1) * LEN - 8; f = max((f for f in (f'{x}/{b + o}_0.ppm' for o in range(5)) if os.path.exists(f)), key=lambda f: len(zlib.compress(open(f, 'rb').read()[:512 * 440 * 3], 1)), default=None)      # the fullest one: the game draws on odd or on even pictures
            if f: shutil.copy(f, f'{D}/{label(part[i])}.ppm')
        shutil.rmtree(x, True); print(tag, 'done:', k, 'rooms,', 'stopped in ' + label(part[k - 1]) if dead else 'ran to the end', flush=True); part = part[k:]
    return out
size = -(-len(rooms) // max(1, min(len(rooms), int(os.environ.get('PARTS', JOBS * 3))))); parts = [rooms[i:i + size] for i in range(0, len(rooms), size)]
with ThreadPoolExecutor(JOBS) as P: res = [r for x in P.map(lambda a: game(*a), enumerate(parts)) for r in x]
bad = [(r, p) for r, p in res if p]; f = open(D + '/summary.txt', 'w')
for o in (f, sys.stdout): print(f'{len(res)} rooms, {len(res) - len(bad)} without anything, {sum(p[0].startswith("STOPPED") for _, p in bad)} stopped', *[label(r) + ': ' + '\n      '.join(p) for r, p in bad], sep='\n', file=o)
