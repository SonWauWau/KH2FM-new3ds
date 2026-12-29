"""The 55 messages the owner's German patch leaves out (the game shows "FAKE" for them): our own German, written after the Japanese lines of the disc. german.py puts them in. The 153 that show only a number are in numbers_de.py.
usage: fill.py            checks them: commands the same as on the disc, lines not too long
Signs in the texts: | new line, / next page, ~ dash or hyphen, = hyphen of the small letters, " quote, {..} bytes as they are ({} = the next command of the disc's message)"""
import struct, sys, os, re
sys.path[:0] = [os.path.expanduser('~/kh2-3ds/gate8'), os.path.expanduser('~/kh2-3ds/gate3')]
ARGS = {0x04: 1, 0x05: 6, 0x06: 1, 0x07: 4, 0x08: 3, 0x09: 1, 0x0a: 1, 0x0b: 1, 0x0c: 1, 0x0e: 1, 0x0f: 5, 0x11: 4, 0x12: 2, 0x13: 4, 0x14: 2, 0x15: 2, 0x16: 1, 0x17: 2, 0x18: 2}
CODE = {' ': 1, '|': 2, '/': 0x10, '!': 0x48, '?': 0x49, '.': 0x4f, ',': 0x50, ':': 0x52, '~': 0x66, '=': 0x2c, '"': 0xed, "'": 0xee, 'ä': 0xba, 'ö': 0xc7, 'ü': 0xcb, 'ß': 0xb6, 'Ü': 0xe4, 'Ä': 0xd3}
CODE.update({chr(65 + k): 0x2e + k for k in range(26)}); CODE.update({chr(97 + k): 0x9a + k for k in range(26)}); CODE.update({chr(48 + k): 0x21 + k for k in range(10)})
SAME = object()                                                       # no words in it: as on the disc
LIKE = lambda w, i: (w, i)                                            # the patch translates the same Japanese text elsewhere: take that
EMPTY = ''                                                            # a cry or a laugh: the patch leaves those empty everywhere
STORY = '{17 06 78} |'                                                # telling between two parts of the story: 12 lines, filled up below. The disc says 17 0a 78: one sign after the other, 0a = the time for each. German has more signs, at 0a three texts were not done when the scene ended (920 steps)
TEXT = {
 'es': {
  0x4D83: 'Ich denke stets an dich,|wo du auch bist.',
  0x4D84: 'Wir beten, dass all die Sorgen schwinden,|und hoffen, dass unsere Herzen verschmelzen.{14 90 01}/Nun schreite ich voran,|um diesen einen Traum zu verwirklichen.',
  0x4D85: 'Aber wer weiß? Vielleicht ist es nicht|so schwer, eine neue Reise anzutreten ...{14 22 01}/... oder hat sie gar schon begonnen?',
  0x4D86: 'Es gibt so viele Welten. Doch sind sie alle|verbunden, unter demselben Firmament,|mit demselben Schicksal.',
  0x4D87: '{17 02 3c}Das Schlüsselschwert der Legende|birgt große Macht, so sagt man.',
  0x4D88: '{17 02 3c}Es heißt, ein Träger des Schlüsselschwerts|habe die Welt gerettet.{14 64 00}/Es heißt aber auch, er habe|Chaos über die Welt gebracht.',
  0x4D89: '{17 02 3c}Was ist es nur,|dieses Schlüsselschwert?{14 5a 00}/Ein Schlüssel ~~|die Macht, Türen zu öffnen.',
  0x4D8A: '{17 02 3c}           Meister des Schlüsselschwerts| ',
  0x4D8B: '{17 02 3c} Die verlorenen Zwei                  ',
  0x4D8C: '{17 02 3c} Xehanorts Erinnerung                | ',
  0x4D8D: '{17 02 3c} Die Verfolger                     ',
  0x4D8E: '{17 02 3c}        Krieg der Schlüsselschwerter',
  0x4D8F: '{17 02 3c}Alles beginnt ~~',
  0x4D90: '~~ mit der Geburt aus dem Schlaf'},
 'ca': {
  0x1EC7: 'Elizabeth ist die Tochter des Gouverneurs.|Ha ha, kaum zu glauben, was?/Ich dachte immer, uns trennen Welten. Ich bin|ja nur ein Schmied ... Aber vielleicht ist das|gar nicht so wichtig.',
  0x26F2: LIKE('wi', 0x15DF), 0x278C: EMPTY, 0x27A8: EMPTY,
  0x4517: 'Ich konnte Piraten noch nie leiden, aber|es gibt wohl solche und solche./Euch bin ich wirklich dankbar, Sora.|... Und Jack natürlich auch.',
  0x47B0: 'Hier liegt jede Menge prunkvoller Schmuck ...|Aber die Truhe ist leer.',
  0x47B1: 'Das hat bestimmt Barbossa erbeutet ...|Aber die Truhe ist leer.',
  0x47B2: 'Da ist sicher auch Beute von Jack dabei ...|Aber die Truhe ist leer.',
  0x4EDB: LIKE('tt', 0x4ECC),
  0x5086: 'Drücke {09 22}, um das Duell zu starten! Finde den Echten heraus und schlag zu!',
  0x542C: STORY + 'Die Piraten sind geschlagen und|Karlo ist vertrieben.|Sora und seine Freunde folgen den|übrigen Piraten in die Stadt.',
  0x542D: STORY + 'Der junge Mann heißt Will Turner.|Er und Sora verstehen sich auf Anhieb.|Sie eilen zum Hafen, um Elizabeth zu|retten, die Tochter des Gouverneurs.| |Dort muss das Schiff der Piraten liegen.',
  0x542E: STORY + 'Ihr Schiff erreicht die Isla de Muerta.| |Jack will die Black Pearl zurück,|Will möchte Elizabeth retten.|Die beiden gehen als Erste an Land.',
  0x542F: STORY + 'Sora und seine Freunde sollen|das Schiff bewachen.|Aber brav dasitzen und warten,|das ist nun wirklich nichts für sie.',
  0x5430: STORY + 'Zurück auf dem Schiff bemerkt Sora,|dass Jack nicht da ist.|Will erzählt, was auf der Insel|geschehen ist.',
  0x5431: STORY + '"Echten Piraten kann man nicht trauen."| |Will lässt Jack auf der Insel zurück|und nimmt Kurs auf Port Royal.',
  0x5432: STORY + 'Sora und seine Freunde sind im Laderaum|eingesperrt. An Bord liegen Pulverfässer!|Bald versinkt alles im Meer ...| |Die Rettung bringen die List des|legendären Piraten Jack und der Mut|von Sora, Donald und Goofy.',
  0x5433: STORY + 'Nach langer Zeit sind sie wieder in|Port Royal. Am Hafen ist etwas los.',
  0x5434: STORY + 'Der Fluch des Goldes war gebrochen, und|doch gehen wieder verwunschene Piraten um.|Will wollte auf der Isla de Muerta|nachsehen und ist seitdem verschollen.| |An Bord der Black Pearl, Jacks|geliebtem Schiff, sticht Sora in See.',
  0x5435: STORY + 'Die Organisation {7e} muss aufgehalten|werden!| |Am liebsten würde Sora sofort kämpfen,|doch ohne alle Medaillons kann er|nicht gewinnen.| |Er jagt den Niemand. Nach vielen|harten Kämpfen ist es so weit ...'},
 'wi': {
  0x162E: SAME, 0x162F: SAME, 0x1654: 'Aua, aua, aua!', 0x1D29: LIKE('tr', 0x1D3A), 0x1D2A: LIKE('tr', 0x1D3A), 0x1D2D: LIKE('tr', 0x1D3A),
  0x5082: 'Drücke {09 22}, um das Duell zu starten! Greife an, bis die Zahl über dem Kopf auf 0 steht!',
  0x5375: 'Die Möbel werden nach und nach fortgesaugt!',
  0x5376: 'Wenn das so weitergeht, sind bald keine Möbel mehr da!',
  0x5377: 'Kommt das Feuer dem Gebäude zu nahe, hält es nicht stand!',
  0x5378: 'Es hält nicht mehr lange! Das Gebäude ist in Gefahr!!',
  0x5379: 'Die Stadt wird angegriffen! Halte sie mit den Gulliver=Kanonen auf!',
  0x537A: 'Wenn das so weitergeht, wird die Stadt zerstört!',
  0x537B: 'Ein Seil ist gerissen! Beeil dich, sonst stürzt das Gerüst ab!',
  0x537C: 'Reißt noch ein Seil, stürzt das Gerüst ab!',
  0x537D: 'Alle Seile sind gerissen ...',
  0x5420: STORY + 'Irgendwo in dieser Welt muss die|seltsame Tür sein, von der Merlin sprach.| |Da entdecken sie ein rätselhaftes|kleines Fenster. Darin sehen sie,|was vor ihrer Ankunft geschah.',
  0x5421: STORY + 'Dann erscheinen vier große Fenster.| |Auf der Suche nach Hinweisen springen|Sora und seine Freunde in das erste.',
  0x5422: STORY + 'Da wird wohl jemand ausgeschimpft,|aber mehr ist nicht zu erkennen.| |Sora und seine Freunde gehen weiter|zum nächsten großen Fenster.',
  0x5423: STORY + 'Diesmal sehen sie eine Tür, genau wie|die von Merlin erschaffene.| |Auf der Suche nach weiteren Hinweisen|geht es zum dritten großen Fenster.',
  0x5424: STORY + 'Das hier ist ja die Vergangenheit!| |Malefiz wollte sie verändern,|um Schloss Disney an sich zu reißen.| |Auf der Suche nach der Lösung betreten|Sora und seine Freunde das letzte Fenster.'}}

try: import numbers_de as N                                           # the patch's messages that show only their own number; without this file they stay as they are
except ImportError: N = type('', (), {'NUMBERS': {}})
for w in N.NUMBERS: TEXT.setdefault(w, {}).update({i: SAME if t is None else t for i, t in N.NUMBERS[w].items()})
def is_number(m, i): return m == encode(str(i))
def length(s):
    """bytes of a message with its end (arguments of commands may be 0)"""
    i = 0
    while s[i]: i += 2 if 0x19 <= s[i] < 0x20 else 1 + ARGS.get(s[i], 0)
    return i + 1
def commands(s): return [bytes(s[i:i+1+ARGS[s[i]]]) for i in starts(s) if s[i] in ARGS]
def starts(s):
    i = 0
    while s[i]: yield i; i += 2 if 0x19 <= s[i] < 0x20 else 1 + ARGS.get(s[i], 0)
def encode(t):
    o = b''
    for p in re.split(r'(\{.*?\})', t): o += bytes.fromhex(p[1:-1]) if p[:1] == '{' else bytes(CODE[c] for c in p)
    if t.startswith(STORY): n = o.count(b'\2', 3); assert n <= 11, t; o += b'\1\2' * (11 - n) + b'\1' * (n < 11)
    return o + b'\0'
def table(x): return [struct.unpack_from('<II', x, 8 + 8*k) for k in range(struct.unpack_from('<I', x, 4)[0])]
def message(x, i): o = dict(table(x))[i]; return bytes(x[o:o+length(x[o:])])
def part(b): return [k for k in range(struct.unpack_from('<I', b, 4)[0]) if struct.unpack_from('<H', b, 16 + 16*k)[0] == 2][0]
def text(b): o, z = struct.unpack_from('<II', b, 24 + 16*part(b)); return b[o:o+z]
def fill(name, old, new, other):
    """new: the patch's file, old: the disc's; other(world): text part of the patch's file of that world -> the patch's file with every message of the disc"""
    T = TEXT[name]; ours = table(text(old)); x = text(new); t = table(x); first = min(o for i, o in t if i < 0x10000)
    real = t[:(first - 8)//8]; have = dict(real); assert all(i < 0x10000 and o < len(x) for i, o in real)      # behind them lies text that only looks like a table
    miss = [i for i, _ in ours if i not in have or is_number(message(x, i), i)]; assert sorted(miss) == sorted(T), (name, [hex(i) for i in set(miss) ^ set(T)])
    more = {i: message(text(old), i) if T[i] is SAME else message(other(T[i][0]), T[i][1]) if isinstance(T[i], tuple) else encode(T[i]) for i in miss}
    ids = sorted({*have, *more}); assert ids == sorted(i for i, _ in ours); at = 8 + 8*len(ids); tail = bytes(x[first:]); where = {}; add = b''
    for i in miss: where[i] = at + len(tail) + len(add); add += more[i]
    for i, o in real:
        if i not in more: where[i] = o - first + at
    y = bytes(x[:4]) + struct.pack('<I', len(ids)) + b''.join(struct.pack('<II', i, where[i]) for i in ids) + tail + add
    for i, o in real: assert message(y, i) == (more[i] if i in more else message(x, i))
    k = part(new); n = struct.unpack_from('<I', new, 4)[0]; H = [struct.unpack_from('<HH4sII', new, 16 + 16*j) for j in range(n)]; r = bytearray(new[:16 + 16*n])
    for j, (ty, d, nm, o, z) in enumerate(H):
        p = y if j == k else new[o:o+z]; r += bytes(-len(r) % 16); struct.pack_into('<HH4sII', r, 16 + 16*j, ty, d, nm, len(r), len(p)); r += p
    return bytes(r) + bytes(-len(r) % 16)

# the names of buttons written out in the patch: those of the New 3DS (same length or shorter, so every message keeps its place)
NAMES = [('echten Analog|Stick ', 'C=Stick|', 'r')] + [('echte%s Analog%sStick' % (e, j), 'C=Stick', c) for e in 'rn' for j in '~= ' for c in 'rR'] + [(a + ' Taste', b + ' Taste', '') for a, b in (('R2', 'ZR'), ('L2', 'ZL'), ('R1', 'R'), ('L1', 'L'))] + [(a + '~Taste', b + '~Taste', '') for a, b in (('R2', 'ZR'), ('L2', 'ZL'), ('R1', 'R'), ('L1', 'L'))]
def raw(t): return bytes(CODE[c] for c in t)
# the PS2's memory card and controller by name -> the SD card and the 3DS (longest first)
_C = 'Memory Card {5a}PS{92}{5b}'; _S = 'MEMORY CARD Steckplatz {0d}'; _OFF = 'nicht entfernen|und die Konsole nicht zurückstellen oder abschalten.'; _DS = 'Controller {5a}DUALSHOCK{88}{92}{5b} '; _SAFE = 'Bitte die SD=Karte nicht entfernen|und den {93}DS nicht ausschalten.'
WORDS = [(_C + ' wird überprüft.{0d}.', 'SD=Karte wird überprüft.'), (_C + ' in ' + _S + '|und Analog ' + _DS + _OFF, _SAFE), (_C + ' in MEMORY CARD Steckplatz {91}|und MEMORY CARD Steckplatz {92} und|Analog=' + _DS + _OFF, _SAFE),
    ('die ' + _C + ' in|' + _S + ' und versuchen|', 'die SD=Karte und versuchen|'), ('Die ' + _C + ' in ' + _S + '|', 'Die SD=Karte|'), ('auf ' + _C + ' in|' + _S, 'auf der SD=Karte'), ('von ' + _C + ' in|' + _S, 'von der SD=Karte'), ('Keine ' + _C + ' in|' + _S, 'Keine SD=Karte gefunden'),
    ('Keine ' + _C + ' in MEMORY CARD Steckplatz {91}|und MEMORY CARDSteckplatz {92}', 'Keine SD=Karte'), (_C + ' in|MEMORY CARD Steckplatz {91} und MEMORY CARDSteckplatz {92}.', 'SD=Karte.'), (_C + ' in|' + _S + '.', 'SD=Karte.'), (_C + '|in ' + _S + '.', 'SD=Karte.'), (_C, 'SD=Karte'), ('MEMORY CARD {91}', 'SD=KARTE'), ('MEMORY CARD {92}', 'SD=KARTE')]
def words(m):
    for a, b in WORDS: m = m.replace(encode(a)[:-1], encode(b)[:-1])
    return m
def buttons(b):
    """a message file with the names of the New 3DS buttons -> (file, how many)"""
    b = bytearray(b); o0, z = struct.unpack_from('<II', b, 24 + 16*part(b)); x = bytes(b[o0:o0+z]); t = table(x); first = min(o for i, o in t if i < 0x10000); t = t[:(first - 8)//8]; n = 0; heads = {o for i, o in t}
    for i, o in {o: (i, o) for i, o in t}.values():
        m = message(x, i); st = set(starts(m)); r = b''; k = 0; hit = 0
        while k < len(m):
            for a, c, l in NAMES:
                w = raw(l + a)
                if k in st and m[k:k+len(w)] == w and not m[k+len(w):k+len(w)+1] == raw('s'): r += raw(c); k += len(w); hit += 1; break
            else: r += m[k:k+1]; k += 1
        if (v := words(r if hit else m)) != (r if hit else m): r = v; hit += 1
        if hit: assert len(r) <= len(m) and not any(o < h < o + len(m) for h in heads), hex(i); b[o0+o:o0+o+len(m)] = r + bytes(len(m) - len(r)); n += hit
    return bytes(b), n

if __name__ == '__main__':
    import kh2fs as K, patch as P
    b = P.load(P.D + 'German_RevFinal.kh2patch'); E = {e[0]: e for e in P.entries(b)}; get = lambda w: (lambda e: bytes(b[e[1]:e[1]+e[2]]))(E[K.h32('msg/jp/%s.bar' % w)]); bad = 0
    wide = [x for t, n, x in K.bar((lambda e: bytes(b[e[1]:e[1]+e[2]]))(E[K.h32('msg/jp/fontinfo.bar')])) if n == 'evt'][0]
    for w in TEXT:
        old = K.read('msg/jp/%s.bar' % w); new = fill(w, old, get(w), lambda o: text(get(o))); K.bar(new); a, g = text(old), text(new); print(w, 'messages', len(table(g)), 'of', len(table(a)), 'bytes', len(get(w)), '->', len(new))
        for i in TEXT[w]:
            m, j = message(g, i), message(a, i); c, d = [[x for x in commands(s)] for s in (m, j)]; lines = [[]]
            for q in starts(m): lines.append([]) if m[q] in (2, 0x10) else lines[-1].append(wide[m[q] - 0x20] if 0x20 <= m[q] < 0x20 + len(wide) else 18 if m[q] == 1 else 0)
            l = max(sum(x) for x in lines); note = ''
            c, d = [[x if x[0] != 0x17 else x[:1] + x[2:] for x in y] for y in (c, d)]      # the pace may differ
            if sorted(c) != sorted(d) and not isinstance(TEXT[w][i], tuple): note += ' COMMANDS here %s disc %s' % ([x.hex() for x in c], [x.hex() for x in d]); bad += 1
            if len([q for q in starts(m) if m[q] == 0x10]) != len([q for q in starts(j) if j[q] == 0x10]): note += ' PAGES'
            print('  %04x lines %2d (disc %2d), widest %3d%s' % (i, len(lines), sum(j[q] in (2, 0x10) for q in starts(j)) + 1, l, note))
    print('ALL GOOD' if not bad else '%d BAD' % bad)
