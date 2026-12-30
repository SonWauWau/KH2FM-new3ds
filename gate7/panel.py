"""the lower screen: draws its pages (own drawings, no game pictures) and packs them for gate7/panel.h -> build/game/romfs/panel.bin, build/game/panel_rects.h, and names.bin (German names of the game's commands, from the owner's patch: never share it)
Pictures lie as the screen's memory does: column after column, each from bottom to top, RGB565. Uses the system's cairo library"""
import ctypes as C, numpy as np, math, os, sys, struct
os.chdir(os.path.expanduser('~/kh2-3ds')); cr = C.CDLL('libcairo.so.2'); W, H = 320, 240; Z = 1; D = C.c_double; P = C.c_void_p
for n, r, a in [('cairo_image_surface_create', P, [C.c_int]*3), ('cairo_create', P, [P]), ('cairo_image_surface_get_data', C.POINTER(C.c_ubyte), [P]), ('cairo_image_surface_get_stride', C.c_int, [P]), ('cairo_surface_flush', None, [P]), ('cairo_pattern_create_linear', P, [D]*4), ('cairo_pattern_create_radial', P, [D]*6), ('cairo_pattern_add_color_stop_rgba', None, [P] + [D]*5), ('cairo_set_source', None, [P, P]), ('cairo_select_font_face', None, [P, C.c_char_p, C.c_int, C.c_int]), ('cairo_show_text', None, [P, C.c_char_p]), ('cairo_text_path', None, [P, C.c_char_p]), ('cairo_text_extents', None, [P, C.c_char_p, P])] + [(n, None, [P] + [D]*k) for n, k in (('cairo_set_source_rgba', 4), ('cairo_move_to', 2), ('cairo_line_to', 2), ('cairo_curve_to', 6), ('cairo_rectangle', 4), ('cairo_arc', 5), ('cairo_set_line_width', 1), ('cairo_translate', 2), ('cairo_scale', 2), ('cairo_rotate', 1), ('cairo_set_font_size', 1), ('cairo_fill', 0), ('cairo_fill_preserve', 0), ('cairo_stroke', 0), ('cairo_stroke_preserve', 0), ('cairo_save', 0), ('cairo_restore', 0), ('cairo_close_path', 0), ('cairo_clip', 0), ('cairo_new_path', 0), ('cairo_paint', 0), ('cairo_new_sub_path', 0))]:
    f = getattr(cr, n); f.restype = r; f.argtypes = a
class Pen:
    def __init__(s, w, h, a8=False): s.w, s.h, s.a8 = w, h, a8; s.s = cr.cairo_image_surface_create(2 if a8 else 0, w, h); s.c = cr.cairo_create(s.s)
    def __getattr__(s, n): f = getattr(cr, 'cairo_' + n); return lambda *a: f(s.c, *a)
    def col(s, r, g, b, a=1): s.set_source_rgba(r/255, g/255, b/255, a)
    def grad(s, x0, y0, x1, y1, *stops):
        p = cr.cairo_pattern_create_linear(x0, y0, x1, y1)
        for o, (r, g, b, *a) in stops: cr.cairo_pattern_add_color_stop_rgba(p, o, r/255, g/255, b/255, a[0] if a else 1)
        s.set_source(p)
    def radial(s, x, y, r0, r1, *stops):
        p = cr.cairo_pattern_create_radial(x, y, r0, x, y, r1)
        for o, (r, g, b, *a) in stops: cr.cairo_pattern_add_color_stop_rgba(p, o, r/255, g/255, b/255, a[0] if a else 1)
        s.set_source(p)
    def poly(s, *q): s.move_to(*q[0]); [s.line_to(*k) for k in q[1:]]; s.close_path()
    def round(s, x, y, w, h, r): s.new_sub_path(); s.arc(x+w-r, y+r, r, -math.pi/2, 0); s.arc(x+w-r, y+h-r, r, 0, math.pi/2); s.arc(x+r, y+h-r, r, math.pi/2, math.pi); s.arc(x+r, y+r, r, math.pi, 1.5*math.pi); s.close_path()
    def font(s, size, name=b'Ubuntu', bold=1): s.select_font_face(name, 0, bold); s.set_font_size(size)
    def width(s, t): e = (D*6)(); cr.cairo_text_extents(s.c, t.encode(), C.byref(e)); return e[4]
    def text(s, x, y, t, size, col=(255, 255, 255), edge=(10, 8, 40), mid=False, w=2.6):
        s.font(size); x -= s.width(t)/2 if mid else 0
        if edge: s.move_to(x, y); s.text_path(t.encode()); s.col(*edge, .85); s.set_line_width(w); cr.cairo_set_line_join(P(s.c), 1); s.stroke()
        s.move_to(x, y); s.col(*col); s.show_text(t.encode())
    def array(s):
        cr.cairo_surface_flush(s.s); st = cr.cairo_image_surface_get_stride(s.s); a = np.ctypeslib.as_array(cr.cairo_image_surface_get_data(s.s), (s.h, st)).copy()
        return a[:, :s.w] if s.a8 else a.reshape(s.h, -1, 4)[:, :s.w, [2, 1, 0, 3]]
cr.cairo_set_line_join.argtypes = [P, C.c_int]
def heart(p, x, y, r): p.move_to(x, y + r); p.curve_to(x - 1.5*r, y - .05*r, x - .8*r, y - 1.15*r, x, y - .45*r); p.curve_to(x + .8*r, y - 1.15*r, x + 1.5*r, y - .05*r, x, y + r); p.close_path()
def ground(p):
    """a church window at night: a round window of petals and hearts between diamonds"""
    p.radial(160, 130, 10, 230, (0, (58, 30, 104)), (.55, (30, 16, 66)), (1, (10, 6, 28))); p.paint(); cx, cy = 160, 132
    for j in range(-1, 11):
        for i in range(-1, 12):
            x, y = i*30 + (j & 1)*15, j*26; d = math.hypot(x - cx, (y - cy)*1.1)/230; k = max(.18, 1 - d); hue = [(120, 60, 190), (70, 70, 200), (150, 50, 150)][(i*2 + j) % 3]
            p.poly((x, y - 26), (x + 15, y), (x, y + 26), (x - 15, y)); p.grad(x, y - 26, x, y + 26, (0, (*hue, .42*k)), (1, (*hue, .08*k))); p.fill_preserve(); p.col(6, 3, 20, .9); p.set_line_width(1.6); p.stroke(); heart(p, x, y, 5.2); p.col(200, 150, 255, .3*k); p.fill()
    for r, n in ((104, 16), (66, 10)):
        p.new_path(); p.arc(cx, cy, r, 0, 2*math.pi); p.col(18, 9, 46, .72); p.fill_preserve(); p.col(140, 105, 220, .6); p.set_line_width(2); p.stroke()
        for i in range(n):
            a = 2*math.pi*i/n; p.save(); p.translate(cx, cy); p.rotate(a); q = r*.80; p.move_to(r*.52, 0); p.curve_to(r*.66, -r*.17, r*.86, -r*.17, r*.97, 0); p.curve_to(r*.86, r*.17, r*.66, r*.17, r*.52, 0); hue = [(150, 70, 210), (80, 90, 220), (200, 80, 150), (70, 150, 200)][i % 4]; p.col(*hue, .38); p.fill_preserve(); p.col(12, 6, 34, .9); p.set_line_width(1.3); p.stroke(); heart(p, q, 0, r*.055); p.col(255, 220, 255, .32); p.fill(); p.restore()
    p.new_path(); p.arc(cx, cy, 31, 0, 2*math.pi); p.radial(cx, cy, 2, 31, (0, (120, 60, 180, .9)), (1, (30, 14, 70, .95))); p.fill_preserve(); p.col(170, 140, 240, .7); p.set_line_width(2); p.stroke(); heart(p, cx, cy, 17); p.grad(cx, cy - 16, cx, cy + 16, (0, (255, 170, 230, .75)), (1, (140, 50, 160, .75))); p.fill()
    p.col(6, 3, 24, .08); p.paint()
def slant(p, x, y, w, h, s=9): p.poly((x + s, y), (x + w, y), (x + w, y + h), (x, y + h))
def button(p, r, t, icon, lit, size=15):
    x, y, w, h = r; slant(p, x + 1.5, y + 1.5, w - 3, h - 3)
    if lit: p.grad(x, y, x, y + h, (0, (255, 122, 92)), (.48, (206, 34, 40)), (.52, (166, 14, 32)), (1, (110, 4, 28)))
    else: p.grad(x, y, x, y + h, (0, (66, 84, 168, .97)), (.48, (32, 44, 116, .97)), (.52, (20, 28, 88, .97)), (1, (12, 16, 58, .97)))
    p.fill_preserve(); p.col(*((255, 226, 120) if lit else (112, 150, 240))); p.set_line_width(2); p.stroke(); p.poly((x + 14, y + 4), (x + w - 5, y + 4), (x + w - 5, y + h*.42), (x + 11, y + h*.42)); p.grad(x, y, x, y + h*.45, (0, (255, 255, 255, .28)), (1, (255, 255, 255, .02))); p.fill()
    if icon: p.save(); p.translate(x + 27, y + h/2); icon(p, lit); p.restore()
    if t: p.text(x + 48, y + h/2 + size*.36, t, size)
def ring(p, c, w): p.col(*c); p.set_line_width(w); p.stroke()
def i_command(p, lit):       # a crown
    p.poly((-10, 8), (-12, -6), (-5, 0), (0, -10), (5, 0), (12, -6), (10, 8)); p.grad(0, -10, 0, 8, (0, (255, 246, 170)), (1, (230, 160, 30))); p.fill_preserve(); ring(p, (60, 30, 0), 1.4)
def i_magic(p, lit):         # a star
    p.poly(*[(math.sin(a*math.pi/5)*(11 if a % 2 == 0 else 4.6), -math.cos(a*math.pi/5)*(11 if a % 2 == 0 else 4.6)) for a in range(10)]); p.grad(0, -11, 0, 11, (0, (190, 250, 255)), (1, (60, 140, 255))); p.fill_preserve(); ring(p, (8, 16, 70), 1.4)
def i_item(p, lit):          # a bottle
    p.move_to(-3, -10); p.line_to(3, -10); p.line_to(3, -4); p.curve_to(12, 0, 10, 11, 0, 11); p.curve_to(-10, 11, -12, 0, -3, -4); p.close_path(); p.grad(0, -10, 0, 11, (0, (210, 255, 210)), (1, (40, 180, 70))); p.fill_preserve(); ring(p, (4, 50, 20), 1.4); p.rectangle(-4.5, -12, 9, 3.4); p.col(230, 200, 130); p.fill()
def i_drive(p, lit):         # a ball of light
    p.new_path(); p.arc(0, 0, 10.5, 0, 2*math.pi); p.radial(-3, -4, 1, 14, (0, (255, 255, 230)), (.4, (255, 190, 60)), (1, (200, 60, 10))); p.fill_preserve(); ring(p, (80, 20, 0), 1.4)
def i_lock(p, lit):          # a target
    for r, w in ((10, 2.4), (4, 2)): p.new_path(); p.arc(0, 0, r, 0, 2*math.pi); ring(p, (10, 10, 50), w + 2); p.new_path(); p.arc(0, 0, r, 0, 2*math.pi); ring(p, (255, 255, 255), w)
    for a in range(4): p.move_to(math.cos(a*math.pi/2)*7, math.sin(a*math.pi/2)*7); p.line_to(math.cos(a*math.pi/2)*14, math.sin(a*math.pi/2)*14)
    ring(p, (255, 90, 90), 2.2)
def frame(p, x, y, w, h, t=None):
    p.round(x + 1, y + 1, w - 2, h - 2, 6); p.grad(x, y, x, y + h, (0, (18, 22, 66, .76)), (1, (6, 8, 32, .8))); p.fill_preserve(); p.col(104, 140, 232); p.set_line_width(2); p.stroke()
    if t: p.round(x + 4, y + 4, w - 8, 17, 4); p.grad(x, y, x + w, y, (0, (60, 90, 190)), (1, (24, 34, 96, .5))); p.fill(); p.text(x + 11, y + 17, t, 12.5, w=2)
TAB = [(4 + i*105, 4, 102, 31) for i in range(3)]; TABS = ('BATTLE', 'OPTIONS', 'SYSTEM')
def tabs(p, on):
    for i, (r, t) in enumerate(zip(TAB, TABS)):
        x, y, w, h = r; p.poly((x + 1.5, y + h - 1.5), (x + 9, y + 1.5), (x + w - 9, y + 1.5), (x + w - 1.5, y + h - 1.5))
        if i == on: p.grad(x, y, x, y + h, (0, (196, 240, 255)), (.5, (92, 176, 244)), (1, (40, 104, 206)))
        else: p.grad(x, y, x, y + h, (0, (30, 32, 62, .97)), (1, (6, 6, 20, .97)))
        p.fill_preserve(); p.col(*((255, 224, 96) if i == on else (84, 116, 210))); p.set_line_width(2.4 if i == on else 1.8); p.stroke(); p.text(x + w/2, y + 21, t, 14, (255, 255, 255) if i == on else (176, 190, 236), mid=True)
R = {}      # the places, for the program
BUTTONS = [('COMMAND', i_command), ('MAGIC', i_magic), ('ITEM', i_item), ('DRIVE', i_drive), ('LOCK ON', i_lock)]
R['BTN'] = [(156, y, 160, 37) for y in (39, 78, 117, 155, 194)]; R['ROW'] = [(156, y, 160, 27) for y in (64, 91, 118, 146, 173)]; R['HEAD'] = [(154, 38, 164, 25)]; R['BACK'] = [(156, 202, 160, 30)]; R['PARTY'] = [(5, 60 + i*47, 143, 46) for i in range(3)]; R['FPS'] = [(3, 210, 147, 24)]; R['TAB'] = TAB
OPT = [('Bilder pro Sekunde', '30', '60'), ('FPS-Anzeige', 'An', 'Aus'), ('Bildgröße', 'Original', 'Breit'), ('Schärfe', 'Normal', 'Scharf'), ('Tempo-Automatik', 'An', 'Aus')]
R['OPT_A'] = [(176, 43 + i*30, 68, 24) for i in range(5)]; R['OPT_B'] = [(246, 43 + i*30, 68, 24) for i in range(5)]; WIDE = R['OPT_A'][3], R['OPT_B'][3]; R['OPT_A'][3], R['OPT_B'][3], R['OPT_C'] = (146, 133, 54, 24), (203, 133, 54, 24), [(260, 133, 54, 24)];      # sharpness has three: normal, 480 and 800 points
R['METER'] = [(4, 194, 312, 43)]; R['SYS'] = [(200, 63 + i*42, 112, 38) for i in range(3)]; R['INFO'] = [(8, 194, 304, 40)]
KEYS = (('Schiebepad', 'laufen'), ('C-Stick', 'Kamera'), ('A', 'bestätigen, angreifen'), ('B', 'springen, zurück'), ('X', 'Reaktion'), ('Y', 'blocken, rollen'), ('Kreuz', 'im Menü wählen'), ('R', 'Ziel festhalten'), ('L', 'Schnellmenü'), ('START', 'Pause'))
ENG = False      # the English pages: the same pictures with other words
WORD = {'ZURÜCK': 'BACK', 'STEUERUNG': 'CONTROLS', 'SPIEL': 'GAME', 'ICH-SICHT': '1ST PERSON', 'BEENDEN': 'QUIT', 'Bilder pro Sekunde': 'Frames per second', 'FPS-Anzeige': 'FPS display', 'An': 'On', 'Aus': 'Off', 'Bildgröße': 'Picture size', 'Breit': 'Wide', 'Schärfe': 'Sharpness', 'Scharf': 'Sharp', 'Tempo-Automatik': 'Automatic speed',
    'Schiebepad': 'Circle Pad', 'laufen': 'move', 'Kamera': 'camera', 'bestätigen, angreifen': 'confirm, attack', 'springen, zurück': 'jump, back', 'Reaktion': 'reaction', 'blocken, rollen': 'guard, roll', 'Kreuz': 'D-Pad', 'im Menü wählen': 'choose in menus', 'Ziel festhalten': 'lock on', 'Schnellmenü': 'shortcuts'}
SAME = {'PARTY', 'PAUSE', 'Original', 'Normal', '800', '30', '60', 'C-Stick', 'A', 'B', 'X', 'Y', 'R', 'L', 'START', 'Pause', *TABS, *(b[0] for b in BUTTONS)}
def tr(t): return t if not ENG or t in SAME else WORD[t]
def page(k, lit):
    p = Pen(W, H); ground(p)
    if k == 0: tabs(p, 0); frame(p, 2, 38, 150, 170, 'PARTY'); [button(p, r, '', i, lit) for r, (t, i) in zip(R['BTN'], BUTTONS)]      # the words are written by the program: the game changes them (in a Drive the last one ends it)
    if k == 1:
        tabs(p, 0); frame(p, 2, 38, 150, 170, 'PARTY'); frame(p, 154, 38, 164, 24); [button(p, r, '', None, lit) for r in R['ROW']]; button(p, R['BACK'][0], 'ZURÜCK', lambda p, l: (p.poly((-10, 0), (0, -9), (0, -4), (10, -4), (10, 4), (0, 4), (0, 9)), p.col(235, 240, 255), p.fill()), lit, 14)
    if k == 2:
        tabs(p, 1); frame(p, 2, 38, 316, 153)
        for i, (t, a, b) in enumerate(OPT):
            p.text(12, R['OPT_A'][i][1] + 17, t, 13.5)
            for r, v in ((R['OPT_A'][i], a), (R['OPT_B'][i], b), *([(R['OPT_C'][0], '800')] if i == 3 else [])):
                x, y, w, h = r; p.round(x + 1, y + 1, w - 2, h - 2, 7); p.grad(x, y, x, y + h, *(((0, (255, 132, 96)), (1, (150, 10, 30))) if lit else ((0, (44, 54, 112)), (1, (14, 18, 54))))); p.fill_preserve(); p.col(*((255, 226, 120) if lit else (84, 108, 190))); p.set_line_width(1.6); p.stroke(); p.text(x + w/2, y + 16.5, v, 12.5, (255, 255, 255) if lit else (160, 172, 214), mid=True)
        frame(p, 2, 193, 316, 45)
    if k == 3:
        tabs(p, 2); frame(p, 2, 38, 192, 153, 'STEUERUNG'); frame(p, 196, 38, 122, 153, 'SPIEL'); frame(p, 2, 193, 316, 45)
        for i, (a, b) in enumerate(KEYS): p.text(10, 72 + i*12.4, a, 10.5, (255, 226, 130), w=1.6); p.text(74, 72 + i*12.4, b, 10.5, w=1.6)
        [button(p, r, t, None, lit, 13) or p.text(r[0] + r[2]/2 + 3, r[1] + 24, u, 12.5, mid=True) for r, t, u in zip(R['SYS'], ('', '', ''), ('PAUSE', 'ICH-SICHT', 'BEENDEN'))]
    return p.array()
# The owner made a finer version of these pages (gate7/art/panel_user.jpg, as .bmp): that one is used. Where each page lies in it was measured (build/x_fit.py): first column, points of it for one of ours, first line, points
ART = 'gate7/art/panel_user.bmp'; WHERE = [(8.0, 2.692), (652.6, 2.692), (1296.7, 2.6421), (1940.3, 2.6346)]; ACROSS = [(0.2, 2.2625), (724.2, 2.2632)]
def art():
    b = open(ART, 'rb').read(); w, h = struct.unpack_from('<ii', b, 18); r = (w*3 + 3) & ~3; a = np.frombuffer(b, 'u1', r*h, 54).reshape(h, r)[::-1, :w*3].reshape(h, w, 3)[..., ::-1].astype('f8'); lin = (a/255)**2.2; o = []
    def shrink(v, at, k, n):      # the mean over each of our points
        c = np.concatenate([np.zeros((1,) + v.shape[1:]), np.cumsum(v, 0)]); q = np.clip(at + np.arange(n + 1)*k, 0, len(v)); i = np.minimum(q.astype(int), len(v) - 1); f = (q - i).reshape((-1,) + (1,)*(v.ndim - 1)); s = c[i] + v[i]*f; d = np.maximum(np.diff(q), 1e-3).reshape(f[1:].shape); return np.diff(s, axis=0)/d
    for y0, ky in WHERE:
        for x0, kx in ACROSS: m = shrink(lin, y0, ky, H); m = shrink(m.swapaxes(0, 1), x0, kx, W).swapaxes(0, 1); q = np.clip(m, 0, 1)**(1/2.2)*255; soft = (np.roll(q, 1, 0) + np.roll(q, -1, 0) + np.roll(q, 1, 1) + np.roll(q, -1, 1))/4; o.append(np.clip(q + (q - soft)*.35, 0, 255).astype('u1'))      # a little sharper, it is a third of the size
    return o
# The letters of the words on the buttons, after the menu of the first game (own drawing): square, slanted, thick, with a small i. Lines on a field 6 high; the first number is the width
KH = {'A': (4, '0,6 0,1 1,0 4,0 4,6|0,3.4 4,3.4'), 'B': (4, '0,0 3.3,0 3.8,.6 3.8,2.2 3.1,2.9 4,3.6 4,5.3 3.4,6 0,6 0,0|0,2.9 3.1,2.9'), 'C': (3.8, '3.8,0 .9,0 0,.9 0,6 3.8,6'), 'D': (4, '0,0 3.1,0 4,.9 4,5.1 3.1,6 0,6 0,0'), 'E': (3.6, '3.6,0 0,0 0,6 3.6,6|0,2.9 3.1,2.9'), 'F': (3.6, '3.6,0 0,0 0,6|0,3 3.1,3'), 'G': (4, '4,0 .9,0 0,.9 0,6 4,6 4,3.1 2.1,3.1'), 'H': (4, '0,0 0,6|4,0 4,6|0,3 4,3'), 'I': (.01, '0,1.9 0,6|0,-.45 0,.75'), 'J': (3.6, '3.6,0 3.6,5.1 2.7,6 0,6 0,4.2'), 'K': (3.9, '0,0 0,6|3.8,-.2 .5,3|1.5,2.5 3.9,6.2'), 'L': (3.4, '0,0 0,6 3.4,6'), 'M': (5.6, '0,6 0,1 1,0 5.6,0 5.6,6|2.8,0 2.8,6'), 'N': (4, '0,6 0,1 1,0 4,0 4,6'), 'O': (4, '.9,0 4,0 4,5.1 3.1,6 0,6 0,.9 .9,0'), 'P': (4, '0,6 0,0 4,0 4,2.6 3.2,3.5 0,3.5'), 'Q': (4, '.9,0 4,0 4,6 0,6 0,.9 .9,0|2.4,4.2 4.4,6.6'), 'R': (4, '0,6 0,0 3.9,0 3.9,2.3 3.1,3.1 0,3.1|2.5,3.1 4,4.3 4,6'), 'S': (3.8, '3.8,0 .7,0 0,.7 0,2.9 3.8,2.9 3.8,5.3 3.1,6 0,6'), 'T': (4, '0,0 4,0|2,0 2,6'), 'U': (4, '0,0 0,5.1 .9,6 4,6 4,0'), 'V': (4, '0,0 0,3.8 2,6 4,3.8 4,0'), 'W': (5.6, '0,0 0,6 4.6,6 5.6,5 5.6,0|2.8,0 2.8,6'), 'X': (4, '0,-.2 4,6.2|4,-.2 0,6.2'), 'Y': (4, '0,0 0,3 4,3|4,0 4,5.1 3.1,6 .4,6'), 'Z': (4, '0,0 4,0 4,1.6 0,4.4 0,6 4,6'), '-': (2.2, '0,3 2.2,3'), ' ': (.7, ''), '.': (.01, '0,5.4 0,6.5'), '0': (4, '0,0 4,0 4,6 0,6 0,0')}
KH.update({'1': (2.2, '0,0 1.7,0 1.7,6'), '2': (4, '0,0 4,0 4,2.9 0,2.9 0,6 4,6'), '3': (4, '0,0 4,0 4,6 0,6|.9,2.9 4,2.9'), '4': (4, '0,0 0,3.4 4,3.4|3.1,0 3.1,6'), '5': (4, '4,0 0,0 0,2.9 4,2.9 4,6 0,6'), '6': (4, '4,0 0,0 0,6 4,6 4,2.9 0,2.9'), '7': (4, '0,0 4,0 4,2 2.4,3.6 2.4,6'), '8': (4, '0,0 4,0 4,6 0,6 0,0|0,2.9 4,2.9'), '9': (4, '4,2.9 0,2.9 0,0 4,0 4,6 0,6'),
    ',': (.4, '.4,5.4 .4,6.4 0,7.6'), ':': (.01, '0,1.4 0,2.6|0,4.6 0,5.8'), ';': (.4, '.4,1.4 .4,2.6|.4,5 .4,6.2 0,7.4'), '/': (3, '3,-.3 0,6.3'), '%': (4.6, '4.6,0 0,6|0,.2 1.1,.2 1.1,1.6 0,1.6 0,.2|3.5,4.4 4.6,4.4 4.6,5.8 3.5,5.8 3.5,4.4'), '(': (1.4, '1.4,-.4 0,1 0,5 1.4,6.4'), ')': (1.4, '0,-.4 1.4,1 1.4,5 0,6.4'), '+': (3.4, '0,3 3.4,3|1.7,1.2 1.7,4.8'), '=': (3, '0,1.9 3,1.9|0,4.2 3,4.2'), '!': (.01, '0,-.3 0,4|0,5.4 0,6.5'), '?': (3.6, '0,0 3.6,0 3.6,2.6 1.8,3 1.8,4|1.8,5.4 1.8,6.5'), "'": (.01, '0,-.5 0,1.2'), '"': (1.6, '0,-.5 0,1.2|1.6,-.5 1.6,1.2'), '…': (4, '0,5.4 0,6.5|2,5.4 2,6.5|4,5.4 4,6.5'), '·': (.01, '0,2.5 0,3.6'), '&': (4, '4,6 .6,1.6 .6,0 2.6,0 2.6,1.6 0,3.6 0,6 2.4,6 4,3.8'), '*': (2.4, '0,.6 2.4,2.6|2.4,.6 0,2.6'), 'ß': (9.65, '3.8,0 .7,0 0,.7 0,2.9 3.8,2.9 3.8,5.3 3.1,6 0,6|9.65,0 6.55,0 5.85,.7 5.85,2.9 9.65,2.9 9.65,5.3 8.95,6 5.85,6')})
for c, b in zip('ÄÖÜ', 'AOU'): KH[c] = (4, KH[b][1] + '|.9,-2.3 .9,-1.35|3.1,-2.3 3.1,-1.35')
up = lambda t: ''.join(c if c == 'ß' else c.upper() for c in t)
def kh_width(t, high, wide=1.12): return sum(KH[c][0] + 2.05 for c in up(t))*high/6*wide - .35*high/6*wide
def kh(p, x, y, t, high, col=(255, 255, 255), low=None, edge=(8, 6, 34), mid=False, wide=1.12, lean=.2, thick=1.5, rim=2.4):
    """the words t with their feet on the line y, letters `high` points high"""
    k = high/7.15; x -= kh_width(t, high, wide)*6/7.15/2 if mid else 0
    for turn in ((0, 1) if edge else (1,)):
        at = .7
        for c in up(t):
            w, lines = KH[c]
            for l in filter(None, lines.split('|')):
                q = [tuple(map(float, z.split(','))) for z in l.split()]; shut = q[0] == q[-1]; q = q[:-1] if shut else q; p.new_path()
                for i, (a, b) in enumerate(q): (p.line_to if i else p.move_to)(x + (at + a)*k*wide + (6 - b)*k*lean, y - (6.55 - b)*k)
                if shut: p.close_path()
                cr.cairo_set_line_join(P(p.c), 0); cr.cairo_set_line_cap(P(p.c), 2 if len(q) > 2 or q[0][1] == q[-1][1] else 0)
                p.save(); p.scale(wide*1.12, 1)
                if turn: p.grad(0, y - high, 0, y, (0, col), (1, low or col)); p.set_line_width(1.18*k)
                else: p.col(*edge, .9); p.set_line_width(thick*k + rim); cr.cairo_set_line_cap(P(p.c), 2)
                p.stroke(); p.restore()
            at += w + 2.05
    cr.cairo_set_line_cap(P(p.c), 0)
cr.cairo_set_line_cap.argtypes = [P, C.c_int]
def words(pages):
    """takes the words off the buttons and writes them again in those letters"""
    o = []
    for n, a in enumerate(pages):
        k, lit = n >> 1, n & 1; a = a[..., :3].astype('f4').copy(); L = []
        def wipe(x0, x1, y0, y1):      # what lies left and right of the word, drawn across
            l, r = np.median(a[y0:y1, x0-3:x0], 1), np.median(a[y0:y1, x1:x1+3], 1); f = np.linspace(0, 1, x1 - x0)[None, :, None]; a[y0:y1, x0:x1] = l[:, None]*(1 - f) + r[:, None]*f
        on = [0, 0, 1, 2][k]
        for i, ((x, y, w, h), t) in enumerate(zip(TAB, TABS)): wipe(x + 14, x + w - 14, y + 7, y + h - 6); L.append((x + w/2, y + 22, t, 11.5, (255, 255, 255) if i == on else (168, 184, 236), None, True))
        def head(x, t, x1): wipe(x, x1, 44, 56); L.append((x, 55, t, 9.5, (255, 255, 255), (206, 220, 255), False))
        if k < 2: head(12, 'PARTY', 70)
        if k == 0: [(wipe(x + 46, x + w - 12, y + 8, y + h - 7), L.append((x + 47, y + 25, t, 13.5, (255, 255, 255), (206, 220, 255) if not lit else (255, 226, 214), False))) for (x, y, w, h), (t, i) in zip(R['BTN'], BUTTONS)]
        if k == 1: x, y, w, h = R['BACK'][0]; wipe(x + 46, x + w - 12, y + 5, y + h - 5); L.append((x + 47, y + 21, 'ZURÜCK', 11.5, (255, 255, 255), (206, 220, 255), False))
        if k == 3: head(12, 'STEUERUNG', 100); head(206, 'SPIEL', 262); [(wipe(x + 22, x + w - 10, y + 9, y + h - 9), L.append((x + w/2 + 3, y + 25, t, 11, (255, 255, 255), (206, 220, 255), True))) for (x, y, w, h), t in zip(R['SYS'], ('PAUSE', 'ICH-SICHT', 'BEENDEN'))]
        S = []      # the small ones: place, words, points for a part, colour, middle, width
        if k == 2:
            x, y, w, h = WIDE[0]; box = a[y:y+h, x:x+w].copy(); wipe(10, 173, y + 2, y + 22); a[y-1:y+h+1, 110:315] = np.median(a[y-1:y+h+1, 168:174], 1)[:, None]      # the drawing has two boxes there; three narrower ones are made of the first one's two ends
            for x, y, w, h in (R['OPT_A'][3], R['OPT_B'][3], R['OPT_C'][0]): a[y:y+h, x:x+w//2] = box[:, :w//2]; a[y:y+h, x+w//2:x+w] = box[:, -(w - w//2):]
            for i, (t, a_, b_) in enumerate(OPT):
                y = R['OPT_A'][i][1]; wipe(10, R['OPT_A'][i][0] - 3, y + 2, y + 22); S.append((11, y + 17, t, 1.45, (255, 255, 255), False, .95))
                for (x, y, w, h), v in ((R['OPT_A'][i], a_), (R['OPT_B'][i], b_), *([(R['OPT_C'][0], '800')] if i == 3 else [])): wipe(x + 7, x + w - 7, y + 5, y + h - 5); S.append((x + w/2, y + 16.5, v, 1.32, (255, 255, 255) if lit else (160, 176, 226), True, .9))
        if k == 3:
            wipe(8, 184, 61, 187)
            for i, (a_, b_) in enumerate(KEYS): S.append((9, 72 + i*12.4, a_, 1, (255, 226, 130), False, .95)); S.append((80, 72 + i*12.4, b_, 1, (255, 255, 255), False, .95))
        Q = 4; p = Pen(W*Q, H*Q); p.scale(Q, Q)
        for x, y, t, q, c, mid, wide in S: kh(p, x, round(y), tr(t), 7.15*q, c, mid=mid, wide=wide, lean=.14, thick=1.25, rim=1.8)
        for x, y, t, high, c, low, mid in L: kh(p, x, y, tr(t), high, c, low, mid=mid)
        m = p.array().astype('f4').reshape(H, Q, W, Q, 4).mean((1, 3)); a = a*(1 - m[..., 3:]/255) + m[..., :3]; o.append(np.clip(a, 0, 255).astype('u1'))
    return o
def pack(a): c = a.astype('u4'); v = ((c[..., 0] >> 3 << 11) | (c[..., 1] >> 2 << 5) | c[..., 2] >> 3).astype('<u2'); return v[::-1].T.copy()
LETTERS = [chr(c) for c in range(32, 127)] + list('ÄÖÜäöüß%…·')
def letters(size, narrow=.9, name=b'Ubuntu'):
    """height, base line, then for every letter its width and its columns, 8 bit"""
    h = int(size*1.32 + .5); base = int(size*.98 + .5); o = []
    for c in LETTERS:
        q = Pen(4, 4, True); q.font(size, name); w = q.width(c)*narrow; n = max(1, int(w + .5)); p = Pen(n, h, True); p.scale(narrow, 1); p.font(size, name); p.move_to((n - w)/2/narrow, base); p.set_source_rgba(1, 1, 1, 1); p.show_text(c.encode()); o.append((n, p.array()[::-1].T.tobytes()))
    return h, base, o
def kh_letters(k, h, base, wide=1, lean=.14, thick=1.25):
    """height, base line, how far a letter leans over the next one, then for every letter its step and its columns (step + lean wide), 8 bit. k: points for one part of the field of KH"""
    o = []; Q = 4; pad = math.ceil(6.6*k*lean)
    for c in LETTERS:
        u = up(c); u = u if u in KH else ' '; n = max(2, int((KH[u][0] + 2.05)*k*wide + .5)); p = Pen((n + pad)*Q, h*Q); p.scale(Q, Q)
        if u != ' ': kh(p, 0, base, u, 7.15*k, edge=None, wide=wide, lean=lean, thick=thick)
        m = p.array()[..., 3].astype('f4').reshape(h, Q, n + pad, Q).mean((1, 3)); m = np.clip(m*1.2, 0, 255).astype('u1'); o.append((n, m[::-1].T.tobytes()))
    return h | pad << 16, base, o
def names(en=False):
    """command number -> kind (1 attack, 2 magic, 3 items, 4 drive, 5 summon, 6 change, 7 limit), German name"""
    sys.path[:0] = ['gate3', 'gate8']; import kh2fs as K, patch as PA, fill as F
    if not os.path.exists('build/english/en.iso' if en else PA.D + 'German_RevFinal.kh2patch'): return {}      # without that translation: no names, the page shows its own words
    
    if not en: b = PA.load(PA.D + 'German_RevFinal.kh2patch'); e = {e[0]: e for e in PA.entries(b)}[K.h32('msg/jp/sys.bar')]; x = F.text(bytes(b[e[1]:e[1]+e[2]]))
    if en: import diff_iso as DI; e_ = DI.Disc('build/english/en.iso'); x = F.text(e_.get(e_.T[K.h32('msg/jp/sys.bar'), K.h16('msg/jp/sys.bar')]))
    T = dict(F.table(x)); inv = {}
    for ch, v in F.CODE.items(): inv.setdefault(v, ch)
    inv[0xE0] = 'Ö'
    if en: inv[0xEC] = "'"
    def show(i):
        if i not in T: return ''
        s = F.message(x, i); o = ''; k = 0
        while s[k]: c = s[k]; n = 2 if 0x19 <= c < 0x20 else 1 + F.ARGS.get(c, 0); o += inv.get(c, '') if n == 1 else ''; k += n
        return o.replace('~', '-' if en else ' ').replace('=', '-').replace('|', ' ').strip()
    c = [x for t, k, x in K.bar(K.read('03system.bin')) if k == 'cmd'][0]; o = {}
    for i in range(struct.unpack_from('<I', c, 4)[0]): r = c[8 + 48*i:56 + 48*i]; t = show(struct.unpack_from('<I', r, 8)[0] & 0x7FFF); o[struct.unpack_from('<H', r)[0]] = (r[7], t if all(q in LETTERS for q in t) else ''.join(q for q in t if q in LETTERS))
    return {k: v for k, v in o.items() if v[1]}
if __name__ == '__main__':
    OUT = 'build/game/romfs/' if len(sys.argv) < 2 or sys.argv[1] == '-en' else sys.argv[1]
    pages = art() if os.path.exists(ART) else [page(k, l) for k in range(4) for l in (0, 1)]; blank = pages; pages = words(blank); f = open(OUT + 'panel.bin', 'wb'); fonts = [kh_letters(1, 15, 11), kh_letters(1.25, 18, 14, .98), kh_letters(1.85, 23, 18), kh_letters(3.1, 38, 29, .8)]; f.write(struct.pack('<4sII', b'KHP1', len(pages), len(fonts)))
    for h, b, o in fonts: f.write(struct.pack('<4I', h, b, len(o), sum(len(d) for n, d in o)) + b''.join(struct.pack('<H', n) for n, d in o) + bytes(len(o)*2 % 4) + b''.join(d for n, d in o) + bytes(-sum(len(d) for n, d in o) % 4))
    for a in pages: f.write(pack(a).tobytes())
    f.close(); ENG = True; more = words(blank); g = open(OUT + 'panel_en.bin', 'wb'); b_ = open(OUT + 'panel.bin', 'rb').read(); g.write(b_[:len(b_) - len(pages)*W*H*2] + b''.join(pack(a).tobytes() for a in more)); g.close(); open('build/game/panel_rects.h', 'w').write('/* made by gate7/panel.py */\nstruct Rect_ { short x, y, w, h; };\n' + ''.join('static const Rect_ R_%s[] = {%s};\n' % (k, ', '.join('{%d, %d, %d, %d}' % r for r in v)) for k, v in R.items()) + 'static const char32_t LETTERS_[] = U"%s";\n' % ''.join(c if c not in '"\\' else '\\' + c for c in LETTERS))
    N = names(); s = b''.join(struct.pack('<HBB', k, v[0], len(v[1].encode())) + v[1].encode() for k, v in sorted(N.items())); open('build/game/romfs/names.bin', 'wb').write(struct.pack('<4sI', b'KHN1', len(N)) + s)
    N2 = names(True); s = b''.join(struct.pack('<HBB', k, v[0], len(v[1].encode())) + v[1].encode() for k, v in sorted(N2.items())); open('build/game/romfs/names_en.bin', 'wb').write(struct.pack('<4sI', b'KHN1', len(N2)) + s); print(len(N2), 'English names:', [v[1] for k, v in sorted(N2.items())][:40])
    if '-en' in sys.argv: pages = more
    sheet = np.concatenate([np.concatenate(pages[i:i+2], 1) for i in range(0, 8, 2)], 0)[..., :3]; import zlib
    raw = b''.join(b'\0' + r.tobytes() for r in sheet.astype('u1')); chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d)); open('build/x_panel.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', sheet.shape[1], sheet.shape[0], 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b'')); print(len(N), 'names;', os.path.getsize('build/game/romfs/panel.bin'), 'bytes')
