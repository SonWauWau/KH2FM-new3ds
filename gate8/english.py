"""the English files beside the disc: build/game/english.bin + english.idx, from the owner's own copy with the English patch by Crazycatz00 (build/english/en.iso, unpacked by tools/unchd.py). Contains game files: never share them.
Same form as german.bin (gate8/german.py). The patch also has new files (voices, two pictures): they get lines of their own in the indexes. What the patch changes in the game's program is in gate4/build.py (gm_latin == 2).
usage: english.py            writes the files | english.py texts: shows the changed messages | english.py pictures: build/english/pictures.png"""
import os, sys, struct, json, collections
os.environ['BUTTONS'] = '_en'; H = os.path.expanduser('~/kh2-3ds/'); sys.path[:0] = [H + 'gate8', H + 'gate3', H + 'build']
import kh2fs as K, fill as F, buttons, german as G, diff_iso as DI; from read_en import plain
buttons.PLACES['gumimenu/gumiedit.bar'] = json.load(open(H + 'gate8/buttons.json'))['gumimenu/gumiedit.bar']      # the patch leaves this one as it is
buttons.PLACES['menu/fm/ab_020_r.bar'].append([*buttons.PLACES['menu/fm/ab_020_s.bar'][1]]) if len(buttons.PLACES['menu/fm/ab_020_r.bar']) == 1 else None
S = 2048; OUT = H + 'build/game/'; BASE = G.BASE; IMG = G.IMG; IDX = G.IDX; WORLDS = 'al bb ca dc di eh es gumi hb he lk lm mu nm po tr tt wi wm zz'.split(); TEXTS = ['sys', 'title', 'jm'] + WORLDS
# ---- words: the PS2's memory card, controller and buttons by name -> SD card and New 3DS. The marks are those of fill.py (~ hyphen, {..} bytes)
C = '{07 80 80 f0 80}'; I_ = '{09 0a}{07 ff 00 00 80}INFORMATION{03}||'; Q_ = '{09 0b}{07 ff 00 00 80}QUESTION{03}||'; SAFE = '|Please do not remove the SD card|or turn off the {93}DS.'; ROOM = '{09 0a}Insufficient free space on the SD card.|Would you still like to start the game?'
WHOLE = {'sys': {0x59f: ROOM, 0x5a0: ROOM, 0x5a1: ROOM, 0xa86: 'SD Card', 0xa87: 'SD Card', 0xa89: I_ + 'Checking the SD card.' + SAFE, 0xa8b: I_ + 'Failed to save to the SD card.', 0xa8c: I_ + 'Failed to load the list from the SD card.', 0xa8d: I_ + 'Failed to load from the SD card.',
    0xa8e: I_ + 'The SD card is not formatted.', 0xa8f: I_ + 'Formatting the SD card.' + SAFE, 0xa90: I_ + 'Saving to the SD card.' + SAFE, 0xa91: I_ + 'Loading from the SD card.' + SAFE, 0xa92: I_ + 'Overwriting saved data on the SD card.|Do not remove it.', 0xa93: I_ + 'Deleting previous data from the SD card.|Do not remove it.',
    0xa94: I_ + 'Failed to check the SD card.', 0xa95: I_ + 'Failed to format the SD card.', 0xa96: I_ + 'Failed to delete previous data|from the SD card.', 0xa9e: 'Insufficient free space on the SD card.', 0xaa6: Q_ + 'The SD card is unformatted.|Do you wish to format it?', 0xaae: I_ + 'The data on the SD card is corrupted.',
    0x37cc: I_ + 'Checking the SD card.' + SAFE, 0x37cd: I_ + 'Insufficient free space on the SD card.|Start game anyway?', 0x37ce: I_ + 'No SD card found.|Start game anyway?', 0x385a: 'Save data on the SD card.', 0x385b: 'Load data from the SD card.', 0x385d: I_ + 'No SD card found.', 0x46c8: I_ + 'Insufficient free space on the SD card.', 0x4d91: I_ + 'The controller has been disconnected.'}}
WORDS = [('left and right sticks', 'Circle Pad and C~Stick'), ('left stick', 'Circle Pad'), ('Left stick', 'Circle Pad'), ('left|stick', 'Circle|Pad'), ('right stick', 'C~Stick'), ('Right stick', 'C~Stick'), ('Right Stick', 'C~Stick'), ('right|stick', 'C~Stick|'),
    ('the R{93} button', 'ZR and SELECT'), ('R{93} button', 'ZR and SELECT'), ('L{93} button', 'ZL and SELECT'), ('the ' + C + 'R{93} button', C + 'ZR and SELECT'), ('the ' + C + 'L{93} button', C + 'ZL and SELECT'), ('R{92} button', 'ZR button'), ('L{92} button', 'ZL button')]
WORDS = [(F.encode(a)[:-1], F.encode(b)[:-1]) for a, b in sorted(WORDS, key=lambda w: -len(w[0]))]
def words(m):
    """changes only whole signs and commands, never bytes inside a command"""
    st = set(F.starts(m)); o = b''; k = 0; n = 0
    while k < len(m):
        for a, b in WORDS:
            if k in st and m[k:k+len(a)] == a: o += b; k += len(a); n += 1; break
        else: o += m[k:k+1]; k += 1
    return o, n
def texts(w, b, tell=None):
    """a message file with those words -> (file, how many messages). Changed messages go behind the others, the list points there"""
    x = bytearray(F.text(b)); t = F.table(x); new = {}; n = 0
    for k, (i, o) in enumerate(t):
        if o >= len(x): continue
        if o not in new:
            m = F.message(x, i); r = F.encode(WHOLE[w][i]) if i in WHOLE.get(w, {}) else words(m)[0]
            if r == m: new[o] = o
            else: new[o] = len(x); x += r; n += 1; tell and tell(w, i, plain(m), plain(r))
        struct.pack_into('<I', x, 12 + 8*k, new[o])
    if not n: return b, 0
    r = bytearray(b[:16 + 16*struct.unpack_from('<I', b, 4)[0]])
    for j in range(struct.unpack_from('<I', b, 4)[0]):
        ty, d, nm, o, z = struct.unpack_from('<HH4sII', b, 16 + 16*j); p = bytes(x) if j == F.part(b) else b[o:o+z]; r += bytes(-len(r) % 16); struct.pack_into('<HH4sII', r, 16 + 16*j, ty, d, nm, len(r), len(p)); r += p
    return bytes(r) + bytes(-len(r) % 16), n
NAMES = {K.h32(l.strip()): l.strip() for l in open(K.NAMES, encoding='utf-8') if l.strip()}
def main(tell=None):
    E = DI.Disc(H + 'build/english/en.iso'); say = collections.Counter(); every = set(buttons.every()); now = {}; moved = []; skip = {(K.h32('000%s.idx' % w), K.h16('000%s.idx' % w)) for w in WORLDS}; new = [k for k in E.T if k not in K.idx]
    f = open(OUT + 'english.bin.part', 'wb'); isz = (IDX[1] + S - 1)//S; f.write(bytes(isz*S)); at = isz
    def put(d, plain_):
        nonlocal at; r = b'' if plain_ else G.pack(d); s = r or d; n = (len(s) + S - 1)//S; assert n <= 0x4000; f.write(s + bytes(-len(s) % S)); a = at; at += n; return (n - 1) | (0x4000 if r else 0), BASE + a - IMG, len(d)
    for k, e in E.T.items():
        if k in skip: continue
        if k not in K.idx: now[k] = put(E.get(e), not e[0] & 0x4000); say['new files'] += 1; continue
        o = K.idx[k]; nm = NAMES.get(k[0], '%08x' % k[0]); same = (e[0], e[2]) == (o[0], o[2]) and E.raw(e) == K.rd(IMG*S + o[1]*S, len(E.raw(e)))
        if same and nm not in every: continue
        old = bytes(K._open(o)); d = bytes(E.get(e)); say['files of the patch'] += d != old
        if d == old and nm not in every: continue
        if nm.startswith('msg/jp/') and nm[7:-4] in TEXTS: d, c = texts(nm[7:-4], d, tell); say['messages with other buttons'] += c
        try: d_ = buttons.fix(nm, d); assert len(d_) == len(d)
        except Exception as e: d_ = d; say['pictures left as they are'] += 1; print('no new buttons in', nm, repr(e)[:200])      # another version of the patch may have other pictures
        say['pictures with new buttons'] += d_ != d; d = d_
        if d == old: continue
        a = at; now[k] = put(d, not o[0] & 0x4000); moved.append((BASE + a, IMG + o[1]))
    def change(t):      # the patch's own lists (they have the lines of the new files), with our places
        t = bytearray(t)
        for k in range(struct.unpack_from('<I', t)[0]):
            a, h2, *_ = struct.unpack_from('<IHHII', t, 4 + 16*k); struct.pack_into('<IHHII', t, 4 + 16*k, a, h2, *(now.get((a, h2)) or K.idx[a, h2]))
        return bytes(t)
    for k in skip:
        if k in E.T: old = K._open(K.idx[k]); t = change(E.get(E.T[k])); now[k] = put(t, not K.idx[k][0] & 0x4000) if t != old else K.idx[k]
    E.f.seek(E.R['KH2.IDX'][0]); t = change(E.f.read(E.R['KH2.IDX'][1])); assert len(t) <= isz*S, (len(t), isz*S); f.seek(0); f.write(t); f.close(); os.replace(OUT + 'english.bin.part', OUT + 'english.bin'); moved.sort()
    open(OUT + 'english.idx', 'wb').write(struct.pack('<4s4I', b'KH2L', BASE, IDX[0]//S, isz, len(moved)) + b''.join(struct.pack('<2I', *m) for m in moved))
    print(dict(say)); print('files', len(now), 'english.bin %.1f MB' % (os.path.getsize(OUT + 'english.bin')/1e6), 'sectors', at, 'first list', len(t), 'of', isz*S)
if __name__ == '__main__':
    if sys.argv[1:] == ['texts']:
        E = DI.Disc(H + 'build/english/en.iso'); tell = lambda w, i, a, b: print(w, hex(i), '\n   ', a[:700], '\n ->', b[:700])
        for w in TEXTS: k = K.h32('msg/jp/%s.bar' % w), K.h16('msg/jp/%s.bar' % w); k in E.T and texts(w, E.get(E.T[k]), tell)
    else: main()
