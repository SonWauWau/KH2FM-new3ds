"""Fights every fight of the game on the PC: a bot (gate4/play.cpp, "fight") in the story state the fight belongs to. One program run for each fight.
usage: arena.py NAME [worlds or room:program ...]   -> build/arena/NAME/: ROOM_PROGRAM.txt (log), .scr, results.json, summary.txt
Environment: LIMIT=longest fight in pictures (14400), SECONDS=drain (40), HEAL=1, LANGUAGE=german|english, JOBS=14, DRAW=0: without the drawing layer, SAVE=memory card"""
import os, re, sys, json, shutil, subprocess, collections; from concurrent.futures import ThreadPoolExecutor
R = os.path.expanduser('~/kh2-3ds'); os.chdir(R); sys.path[:0] = [R + '/gate7']; import fights as F
W = F.W; E = os.environ.get; name = sys.argv[1]; D = f'{R}/build/arena/{name}'; os.makedirs(D, exist_ok=True); LIMIT = int(E('LIMIT', 14400)); START = 2800; SAVE = E('SAVE', 'build/scr/card_load')
if not os.path.exists('build/fights.json'): json.dump(F.fights(), open('build/fights.json', 'w'))
ALL = json.load(open('build/fights.json')); pick = sys.argv[2:]; todo = [f for f in ALL if not pick or f['room'][:2] in pick or f"{f['room']}:{f['btl']:x}" in pick]
load = open('gate7/load.scr').read(); load = '\n'.join(l for l in load.split('\n') if l and l[0] != '#' and not l.startswith(('say', 'wait 6', 'end')) or l == 'wait 60')
BAD = re.compile(r'LOSE|FAILED|failed|CANCEL|_free|_FREE|KINOKO|_RE$|RE_CLEAR', 0)
def own_flags(f):
    p = F.rooms()[f['room']][0]; o = []
    for m in ('evt', 'map', 'btl'):
        for op, a, _ in F.commands(p[m].get(f['btl'], b'')):
            if op == 0x19: o.append(F.u32(a, 0))
            if op == 0xC: o += [v for k, v in F.settings(a) if k == 'flag']
    return [x & 0x3FF for x in o if x >> 10 == W.index(f['room'][:2])]
def state(f):
    """(number of story steps before this fight, how that is known)"""
    w = f['room'][:2]; N = F.names(w); order = [x for x, _ in N]
    if f['mission']:
        m = f['mission'].lower(); k = next((i for i, (_, n) in enumerate(N) if n.lower().startswith(m)), None)
        if k is not None: return k, 'name'
    fl = [order.index(x) for x in own_flags(f) if x in order]
    if fl: return min(fl), 'own flag'
    if f['story'] and f['story'][0] in order: return order.index(f['story'][0]) + 1, 'story table'
    for j in f['jumps']:
        k = [order.index(x & 0x3FF) for x in j[3] if x >> 10 == W.index(w) and x & 0x3FF in order]
        if k: return max(k) + 1, 'jump'
    m = re.search(r'MS(\d)\d\d', f['mission'] or '')
    if m: k = next((i for i, (_, n) in enumerate(N) if n == f'SCENARIO_{m[1]}_START'), None); return (k + 1, 'chapter') if k is not None else (len(N), 'end')
    return len(N), 'end'
def fight(f):
    w = W.index(f['room'][:2]); tag = f"{f['room']}_{f['btl']:x}"; N = F.names(f['room'][:2]); n, how = state(f); p = F.rooms()[f['room']][0]; card = f'{D}/card_{tag}'; shutil.rmtree(card, True); shutil.copytree(SAVE, card)
    pr = [f['btl'] if f['btl'] in p[m] else None for m in ('map', 'btl', 'evt')]
    if f['story'] and how == 'story table': pr = [f['story'][1][0], f['btl'], f['story'][1][2]]
    if not f['mission'] and how != 'story table': pr[2] = 0      # its scene of the same number is another story
    if f['mission'] and pr[0] is None and pr[2] is None:      # a variant (after a defeat, for example): it belongs to the room of its twin
        tw = next((g for g in ALL if g['room'] == f['room'] and g['mission'] == f['mission'] and g['btl'] in p['map']), None)
        if tw: pr[0] = tw['btl']; pr[2] = 0
    if f['mission']:      # the end of a mission is a signal (7 complete, 0xf exit, 0x10 boss dead). Without an event program that listens for it the game stands still: then the one of the twin, else of the room
        hear = lambda x: any(op == 0xC and F.u16(a, 0) in (7, 0xF, 0x10, 0x8B, 0x8D) for op, a, _ in F.commands(p['evt'].get(x, b'')))
        if not hear(pr[2]) and not hear(f['btl']):
            o = [g['btl'] for g in ALL if g['room'] == f['room'] and g['mission'] == f['mission'] and hear(g['btl'])] or sorted((x for x in p['evt'] if hear(x)), key=lambda x: abs(x - f['btl']))
            if o: pr[2] = o[0]
        elif not hear(pr[2]): pr[2] = f['btl']
    # the entrance: with a wrong one the party is there twice (its own place in the fight and the door), or nowhere
    S = F.rooms()[f['room']][1]; at = [set().union(*[F.starts(S[k]) for op, a, _ in F.commands(p[m][x]) if op == 0 and (k := bytes(a)[:4].decode('latin1')) in S] or [set()]) if x is not None and x in p[m] else set() for m, x in (('btl', pr[1]), ('evt', pr[2]), ('map', pr[0] if pr[0] is not None else 0))]
    al = set().union(*at); en = f['entrance']
    if None in al: en = next(x for x in range(0x60, 0x100) if x not in set().union(*map(F.starts, S.values()))) if en is None or en in al else en
    elif en is None or en not in al: en = next((min(x) for x in at if x), 0)
    go = []      # the places of the enemies
    for op, a, _ in F.commands(p['btl'].get(f['btl'], b'')):
        k = bytes(a)[:4].decode('latin1')
        if op == 0 and k in S and len(S[k]) >= 8:
            for o, q in F.spawns(S[k]):
                if o not in (0x236, 0x237, 0x238) and all(abs(q[0] - x) + abs(q[2] - z) > 500 for x, z in go) and len(go) < 16: go.append((q[0], q[2]))
    s = load + '\nat 2400\n' + '\n'.join(f'flags {w << 10 | x:x} {w << 10 | x:x}' for x, nm in N[:n] if not BAD.search(nm)) + f"\nat {START}\nstory\nwarp {w:x} {int(f['room'][2:]):x} {en:x} " + ' '.join('ffff' if x is None else f'{x:x}' for x in pr) + f"\nwait {130 if w == 2 else 40}\nfight {LIMIT} {E('SECONDS', '40')} {E('HEAL', '1')} {' '.join(f'{x:.0f} {z:.0f}' for x, z in go)}\nstory\nplay 3000\nwait 60\nstory\nend\n"
    open(f'{D}/{tag}.scr', 'w').write(s); e = dict(os.environ, KEYS='/dev/null', SCRIPT=f'{D}/{tag}.scr', CARD=card, SOUND='1'); e.update({} if E('DRAW') == '0' else dict(STORE='1', LIVE='2700 1000000', UNKNOWN='1', BONES='1'))
    log = f'{D}/{tag}.txt'
    try: c = subprocess.run(f"build/gate4fast/kh2pc -n {START + LIMIT + 4000} -v 2>&1 | grep -av 'there, 0 of\\|sound program ->\\|^LIST .* 0 unknown, 0 bones missing\\|^FLAT.* 0 unknown, 0 bones\\|^WINDOW\\|^BLOCKED\\|^CHANGED\\|^LOOK\\|^EXTRA\\|^GROUNDS\\|game -> sound\\|^SCENE' > {log}; exit ${{PIPESTATUS[0]}}", shell=True, executable='/bin/bash', env=e, timeout=1200).returncode
    except subprocess.TimeoutExpired: c = 'TIME'
    shutil.rmtree(card, True); r = judge(open(log, errors='replace').read(), c); r.update(tag=tag, mission=f['mission'], boss=f['boss'], who=f['who'], state=how, step=N[n - 1][1] if 0 < n <= len(N) else ''); print(f"{tag} {f['mission'] or ''}: {r['end']}", flush=True); return r
def judge(t, c):
    L = t.split('\n'); r = dict(code=c, came=len(re.findall(r'^ARENA \d+ comes ', t, re.M)), down=len(re.findall(r'^ARENA \d+ down ', t, re.M)))
    st = [set(re.findall(r' ([0-9a-f]+)', l.split(';')[0].split(' ', 2)[2] if len(l.split(' ', 2)) > 2 else '')) for l in L if l.startswith('STORY')]; r['flags'] = sorted(st[-1] - st[0]) if len(st) > 1 else []
    over = next((l for l in L if re.match(r'ARENA \d+ over', l)), ''); r['over'] = re.sub(r'^ARENA \d+ over: ', '', over); mis = re.findall(r'^ARENA \d+ mission ([0-9a-f]+) state (\d+)', t, re.M); r['failed'] = any(s == '2' for _, s in mis); r['had_mission'] = any(m != '0' for m, _ in mis)
    r['fought'] = int((re.search(r'(\d+) pictures of fighting', over) or [0, 0])[1]); m = re.search(r'LIVE.*', t[t.rfind('\nLIVE'):]) if '\nLIVE' in t else None; r['live'] = m[0][:300] if m else ''
    q = collections.Counter()
    for l in L:
        m = re.match(r'(LIST|FLAT)S? \d+ .*?(\d+) unknown, (\d+) bones missing', l)
        if m and m[2] != '0': q['pictures with something unknown'] += 1
        if m and m[3] != '0': pass      # most are of parts the game hides just now; what really shows has a line BONES
        if l.startswith('BONES'): q['SHOWS: ' + re.sub(r'bone \d+|\d+ of \d+|D\d+', 'N', l)[:90]] += 1
        if 'NOT KNOWN' in l or l.startswith('UNKNOWN') or 'cannot' in l or 'not there' in l or 'is missing' in l or 'not on the list' in l: q[re.sub(r'^\[[^]]*\] |\b\d{4,}\b', '', l)[:120]] += 1
    r['odd'] = q.most_common(8); r['twice'] = 'party is there twice' in t
    if c != 0 or 'SCRIPT over' not in t: j = next((j for j, l in enumerate(L) if l.startswith('STOP') or 'STOP.' in l), len(L)); r['end'] = 'STOPPED'; r['stop'] = L[max(0, j - 2):j + 10]
    elif r['failed']: r['end'] = 'mission failed'
    elif not r['came']: r['end'] = 'nobody came'
    elif r['over'].startswith('time'): r['end'] = 'not finished'
    else: r['end'] = 'won' if r['flags'] or r['down'] or r['had_mission'] else 'left the room'
    return r
if __name__ == '__main__':
    F.rooms(); F.progress(); [F.names(w) for w in W]      # once, before the threads
    with ThreadPoolExecutor(int(E('JOBS', 14))) as P: res = list(P.map(fight, todo))
    json.dump(res, open(D + '/results.json', 'w')); f = open(D + '/summary.txt', 'w')
    for o in (f, sys.stdout):
        print(len(res), 'fights:', dict(collections.Counter(r['end'] for r in res)), file=o)
        for w in W:
            x = [r for r in res if r['tag'][:2] == w]
            if x: print(w, dict(collections.Counter(r['end'] for r in x)), file=o)
