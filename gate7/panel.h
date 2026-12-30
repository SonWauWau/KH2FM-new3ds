/* The lower screen, part of game.cpp: three pages to touch. BATTLE: the party with HP and MP, the command menu (also magic, items, forms as a list). OPTIONS: 30 or 60 pictures a second, the FPS number, the size of the picture. SYSTEM: the buttons, pause, end.
 * It only reads the game's memory; whatever is touched becomes presses of the game's own buttons (push), so it can do nothing the buttons cannot. Pictures: gate7/panel.py (own drawings), gate7/faces.py. Only what changes is drawn again */
#include "panel_rects.h"
namespace panel {
struct Font { u32 h, base, pad;  u16 w[128]; u32 at[128]; const u8* px; }; static Font font[4]; enum { TINY, MID, BIG, HUGE_ }; static u8* file_; static const char* say(const char* de, const char* en); static const u16* pages; static u32 letters_n;
struct Face { char name[20], who[12]; u32 n; const u16* px; }; static std::vector<Face> face; enum { FACE = 46 }; struct Name { u8 kind; const char* s; }; static std::vector<Name> names;
static bool ready = false, show_fps = true, english = false; static u16* fb; static int page = 0, drawn = -1;      /* page: 0 battle, 1 options, 2 system. drawn: which picture lies under it (panel.py's order) */
static float v_fps = 0, v_game = 0, v_draw = 0; static int v_speed = 0; static u32 v_n = 0;      /* from fps(), once a second */
/* ---- the game's memory. Everything is checked: a room may just be changing */
static u32 rd(u32 a) { return a < 0x2000000 - 4 ? *(const volatile u32*)(RAMAT + (a & ~3u)) : 0; }
enum : u32 { MENU = 0x1C5F554, MENU_SIZE = 0x74, STACK = 0x1C5FF18, PLAYERS = 0x341708 };
static u32 menu_top(int* depth = nullptr) { u32 top = 0; int d = 0; for (int i = 0; i < 4; i++) { const u32 m = rd(STACK + i * 4); if (m < MENU || m >= MENU + 4 * MENU_SIZE || (m - MENU) % MENU_SIZE) break; top = m; d++; } if (rd(STACK) != MENU) top = 0, d = 0; if (depth) *depth = d; return top; }
static u32 count(u32 m) { return std::min<u32>(8, rd(m + 8)); } static u32 cursor(u32 m) { return rd(m + 0x6C); } static u32 command(u32 m, u32 k) { return rd(m + 12 + k * 12) >> 16; } static u32 flag(u32 m, u32 k) { return rd(m + 16 + k * 12); }
struct Member { const Face* f; int hp, hpm, mp, mpm; bool there; };
static Member member(int i)
{
    Member r = {}; const u32 o = rd(PLAYERS + i * 4); if (o < 0x100000 || o >= 0x1FFF000) return r; const u32 e = rd(o + 8), s = rd(o + 0x48C); if (e < 0x100000 || e >= 0x1FFFF00 || s < 0x1C6B000 || s >= 0x1C6D000) return r; char n[24] = ""; for (int k = 0; k < 20; k += 4) { const u32 w = rd(e + 8 + k); memcpy(n + k, &w, 4); } if (n[0] != 'P' || n[1] != '_') return r;
    r.there = true; r.hp = rd(s); r.hpm = rd(s + 4); r.mp = rd(s + 0x180); r.mpm = rd(s + 0x184); if (r.hpm < 1 || r.hpm > 9999 || r.hp < 0 || r.hp > r.hpm) r.there = false; if (r.mpm < 0 || r.mpm > 9999 || r.mp < 0) r.mpm = 0; r.mp = std::min(r.mp, r.mpm);
    size_t best = 0; for (auto& f : face) { const size_t l = strlen(f.name); if (l > best && !strncmp(n, f.name, l)) best = l, r.f = &f; } return r;
}
/* ---- what was touched becomes buttons. The game's thread asks (push) every time it reads the controller: a press lasts four pictures of its clock, then four without; before each one it looks where the cursor really is */
enum { NOTHING, ROW, ENTRY, KEY }; static volatile u32 goal = 0; static long goal_from = 0; static void want(int kind, int k) { goal = kind << 16 | k | 0x80000000u; }
static u16 toward(u32 cur, u32 k, u32 n) { return n && (k + n - cur) % n <= n / 2 ? 0x40 : 0x10; }
static u16 push(void)
{
    static u16 now = 0; static long since = 0; static u32 was = 0; if (now) { if (frames - since < 4) return now; now = 0; since = frames; return 0; } if (frames - since < 4) return 0; const u32 g = goal; if (!g) { was = 0; return 0; } if (g != was) was = g, goal_from = frames; auto done = [&] { __sync_bool_compare_and_swap(&goal, g, 0u); };
    const int kind = g >> 16 & 0x7FFF; const u32 k = g & 0xFFFF; if (frames - goal_from > 180) { done(); return 0; } if (kind == KEY) { done(); now = k; since = frames; return now; }
    int depth; const u32 m = menu_top(&depth); if (!m) { done(); return 0; }
    if (kind == ROW) { const u32 cur = cursor(MENU); if (depth > 1) { if (cur == k && k) { done(); return 0; } now = 0x4000; } else if (cur == k) { done(); now = 0x2000; } else { now = toward(cur, k, count(MENU)); if (!k && ((k + count(MENU) - cur) % std::max<u32>(1, count(MENU)) == 1 || cur == 1)) done(); } }      /* COMMAND from somewhere else: only back to the top */
    else if (kind == ENTRY) { if (depth < 2 || k >= count(m)) { done(); return 0; } const u32 cur = cursor(m); if (cur == k) { done(); now = 0x2000; } else now = toward(cur, k, count(m)); }
    since = frames; return now;
}
static const char* say(const char* de, const char* en) { return english ? en : de; }
/* ---- drawing */
static void put(const Rect_& r, int pic) { const u16* p = pages + pic * 320 * 240; const int y = 240 - r.y - r.h; for (int x = r.x; x < r.x + r.w; x++) memcpy(fb + x * 240 + y, p + x * 240 + y, r.h * 2); }
static void dim(const Rect_& r, int n = 1) { const int y = 240 - r.y - r.h; for (int x = r.x; x < r.x + r.w; x++) for (int k = y; k < y + r.h; k++) for (int i = 0; i < n; i++) fb[x * 240 + k] = fb[x * 240 + k] >> 1 & 0x7BEF; }
static void box(int x, int y, int w, int h, u16 c) { for (int i = x; i < x + w; i++) for (int k = 240 - y - h; k < 240 - y; k++) fb[i * 240 + k] = c; }
static void flush(const Rect_& r) { GSPGPU_FlushDataCache(fb + r.x * 240, r.w * 480); }
static u16 mix(u16 a, u16 b, u32 k) { const u32 x = (a | (u32)a << 16) & 0x7E0F81F, y = (b | (u32)b << 16) & 0x7E0F81F, z = ((x * (32 - k) + y * k) >> 5) & 0x7E0F81F; return z | z >> 16; }      /* k: 0 to 32 */
static u32 next(const char*& s) { u32 c = (u8)*s++; if (c >= 0xE0) { c = (c & 15) << 12 | (s[0] & 63) << 6 | (s[1] & 63); s += 2; } else if (c >= 0xC0) c = (c & 31) << 6 | (*s++ & 63); for (u32 i = 0; i < letters_n; i++) if ((u32)LETTERS_[i] == c) return i; return 0; }
static int width(int f, const char* s) { int w = 0; while (*s) w += font[f].w[next(s)]; return w; }
static void letters(int x, int y, int f, const char* s, u16 c, int most) { const Font& F = font[f]; const int x0 = x; while (*s) { const u32 l = next(s); if (x + F.w[l] > x0 + most) break; const u8* p = F.px + F.at[l]; for (int z = x, e = x + F.w[l] + F.pad; z < e; z++) if (z >= 0 && z < 320) { u16* o = fb + z * 240 + 240 - y - F.h; for (u32 k = 0; k < F.h; k++, p++) if (*p > 7) o[k] = mix(o[k], c, (*p + 4) >> 3); } else p += F.h; x += F.w[l]; } }
static void text(int x, int y, int f, const char* s, u16 c, int most = 400, int side = 0) { if (f == MID && width(f, s) > most) f = TINY, y += 3; const int w = std::min(width(f, s), most); if (side) x -= side == 1 ? w : w / 2; letters(x + 1, y + 1, f, s, 0x0004, most); letters(x, y, f, s, c, most); }      /* side: 0 begins at x, 1 ends there, 2 middle */
enum : u16 { WHITE = 0xFFFF, GOLD = 0xFF11, GREEN = 0x57EA, YELLOW = 0xFF29, RED = 0xFB08, BLUE = 0x5DDF, GREY = 0x9CF3 };
static void bar(int x, int y, int w, int h, int v, int most, u16 c1, u16 c2) { box(x, y, w, h, 0x0001); box(x + 1, y + 1, w - 2, h - 2, 0x2124); const int n = most > 0 ? std::max<int>(v > 0, (w - 2) * v / most) : 0; if (n) { box(x + 1, y + 1, n, (h - 2) / 2, c1); box(x + 1, y + 1 + (h - 2) / 2, n, h - 2 - (h - 2) / 2, c2); } }
static void draw_face(const Face& f, int which, int x, int y) { const u16* p = f.px + std::min<u32>(which, f.n - 1) * FACE * FACE; for (int i = 0; i < FACE; i++) { u16* o = fb + (x + i) * 240 + 240 - y - FACE; for (int k = 0; k < FACE; k++, p++) if (const u32 a = *p & 15) o[k] = mix(o[k], (*p >> 12) << 12 | (*p >> 12 & 8) << 8 | (*p >> 8 & 15) << 7 | (*p >> 8 & 8) << 2 | (*p >> 4 & 15) << 1 | (*p >> 7 & 1), a * 32 / 15); } }
static const char* name_of(u32 id, u8* kind = nullptr) { if (kind) *kind = id < names.size() ? names[id].kind : 0; return id < names.size() && names[id].s ? names[id].s : "..."; }
/* ---- a place is drawn again when its number (all it shows) is another one */
enum { P_PARTY, P_BTN = P_PARTY + 3, P_FPS = P_BTN + 8, P_OPT, P_METER = P_OPT + 5, P_SYS, P_INFO = P_SYS + 3, P_HEAD, PLACES }; static u32 key[PLACES]; static bool changed(int p, u32 k) { k |= 1; if (key[p] == k) return false; key[p] = k; return true; }
static u32 num(const void* p, size_t n) { u32 h = 2166136261u; for (size_t i = 0; i < n; i++) h = (h ^ ((const u8*)p)[i]) * 16777619u; return h; }
static int held = -1; static u64 ask_end = 0; static bool save_it = false; static u64 save_at = 0;      /* held: the place under the finger */
static bool two(void) { return rate_sixty || wish_.smooth; } static int get(int i) { return i == 0 ? two() : i == 1 ? !show_fps : i == 2 ? wish_.full : i == 3 ? wish_.eight ? 2 : wish_.sharp : !wish_.ease; }      /* which one is chosen, from the left: 0, 1 (2) */
static void set(int i, int k) { if (get(i) == k) return; if (i == 0) rate_sixty = false, wish_.smooth = k; else if (i == 1) show_fps = !k; else if (i == 2) wish_.full = k; else if (i == 3) wish_.sharp = k == 1, wish_.eight = k == 2; else wish_.ease = !k; save_it = true; save_at = svcGetSystemTick(); }
static u16 fps_colour(void) { return v_fps >= (two() ? 55 : 28.5f) ? GREEN : v_fps >= 25 ? YELLOW : RED; }
static void draw(void)
{
    int depth; const u32 m = menu_top(&depth); const bool list = page == 0 && depth > 1, party = member(0).there; const int pic = page == 0 ? list ? 2 : 0 : page == 1 ? 4 : 6; char b[80];
    if (pic != drawn) { drawn = pic; put({0, 0, 320, 240}, pic); memset(key, 0, sizeof(key)); flush({0, 0, 320, 240}); }
    if (page == 0)
    {
        for (int i = 0; i < 3; i++)
        {
            const Member r = member(i); const Rect_& q = R_PARTY[i]; const int weak = r.hp * 4 <= r.hpm ? 2 : r.hp * 2 <= r.hpm ? 1 : 0; const u32 v[7] = {(u32)r.f, (u32)r.hp, (u32)r.hpm, (u32)r.mp, (u32)r.mpm, r.there, 0}; if (!changed(P_PARTY + i, num(v, sizeof(v)))) continue;
            put(q, pic); if (r.there) { if (r.f) draw_face(*r.f, weak, q.x + 2, q.y); const int x = q.x + 52, w = q.w - 56; text(x, q.y + 1, TINY, "HP", GOLD); snprintf(b, sizeof(b), "%d/%d", r.hp, r.hpm); text(x + w, q.y + 1, TINY, b, WHITE, 90, 1); if (weak == 2) bar(x, q.y + 16, w, 7, r.hp, r.hpm, 0xFC51, 0xE186); else if (weak) bar(x, q.y + 16, w, 7, r.hp, r.hpm, 0xFF72, 0xE5A5); else bar(x, q.y + 16, w, 7, r.hp, r.hpm, 0xA7F1, 0x2E67);
                if (r.mpm) { text(x, q.y + 24, TINY, "MP", GOLD); snprintf(b, sizeof(b), "%d/%d", r.mp, r.mpm); text(x + w, q.y + 24, TINY, b, WHITE, 90, 1); bar(x, q.y + 38, w, 7, r.mp, r.mpm, 0x9EBF, 0x2C9D); } } flush(q);
        }
        if (!list) for (int i = 0; i < 5; i++)
        {
            const Rect_& q = R_BTN[i]; const u32 n = m ? count(MENU) : 0, id = (u32)i < n ? command(MENU, i) : 0; const bool can = i == 4 ? party : (u32)i < n && id != 0x68 && id && (flag(MENU, i) & 0x701) == 1; const bool lit = held == P_BTN + i || (m && i < 4 && cursor(MENU) == (u32)i && can);
            const bool usual = i == 4 || !can || id == (u32)i + 1 || id == 0x88; if (!changed(P_BTN + i, 2 | lit << 2 | can << 3 | (usual ? 0 : id) << 4)) continue; put(q, pic + lit); if (!usual) { const int clean = q.x + q.w - 11; for (int x = q.x + 46; x < clean; x++) memcpy(fb + x * 240 + 240 - q.y - q.h, fb + clean * 240 + 240 - q.y - q.h, q.h * 2); text(q.x + 48, q.y + 7, BIG, name_of(id), WHITE, 104); } if (!can) dim(q); flush(q);
        }
        else
        {
            const u32 n = count(m), cur = cursor(m), top = n > 5 ? std::min<u32>(n - 5, cur > 2 ? cur - 2 : 0) : 0; const char* h = name_of(command(MENU, std::min<u32>(7, cursor(MENU)))); if (changed(P_HEAD, (u32)h)) { put(R_HEAD[0], pic); text(R_HEAD[0].x + 82, R_HEAD[0].y + 3, MID, h, GOLD, 150, 2); flush(R_HEAD[0]); }
            for (u32 i = 0; i < 5; i++) { const Rect_& q = R_ROW[i]; const u32 k = top + i, id = k < n ? command(m, k) : 0; const bool there = k < n && id, lit = there && (held == P_BTN + (int)i || cur == k), can = there && (flag(m, k) & 0x701) == 1; if (!changed(P_BTN + i, 2 | lit << 2 | can << 3 | there << 4 | id << 5 | k << 20)) continue; put(q, pic + lit); if (there) text(q.x + 22, q.y + 4, MID, name_of(id), can ? WHITE : GREY, 132); else dim(q, 2); flush(q); }
            const bool lit = held == P_BTN + 5; if (changed(P_BTN + 5, 2 | lit << 2)) { put(R_BACK[0], pic + lit); flush(R_BACK[0]); }
        }
        const u32 f = show_fps ? (u32)(v_fps + .5f) << 8 | v_speed | 2 : 4; if (changed(P_FPS, f)) { const Rect_& q = R_FPS[0]; put(q, pic); if (show_fps) { dim(q); snprintf(b, sizeof(b), "%d FPS", (int)(v_fps + .5f)); text(q.x + 6, q.y + 3, MID, b, fps_colour()); snprintf(b, sizeof(b), "%s %d %%", say("Tempo", "Speed"), v_speed); text(q.x + q.w - 6, q.y + 5, TINY, b, WHITE, 90, 1); } flush(q); }
    }
    else if (page == 1)
    {
        for (int i = 0; i < 5; i++) if (changed(P_OPT + i, 2 | get(i) << 2)) { put(R_OPT_A[i], pic + (get(i) == 0)); put(R_OPT_B[i], pic + (get(i) == 1)); if (i == 3) put(R_OPT_C[0], pic + (get(i) == 2)); flush({R_OPT_A[i].x, 0, (short)(316 - R_OPT_A[i].x), 240}); }
        const u32 v[7] = {(u32)(v_fps * 10), (u32)v_speed, (u32)(v_game * 10), (u32)(v_draw * 10), (u32)(chip_ms * 10), (u32)cut_w, (u32)cut_h}; static u32 was = 0; if (was != v_n || !key[P_METER]) { was = v_n; if (changed(P_METER, num(v, sizeof(v)))) { const Rect_& q = R_METER[0]; put(q, pic); snprintf(b, sizeof(b), "%d", (int)(v_fps + .5f)); text(q.x + 10, q.y + 1, HUGE_, b, fps_colour()); text(q.x + 50, q.y + 18, MID, "FPS", WHITE);
            snprintf(b, sizeof(b), "%s %d %%", say("Tempo", "Speed"), v_speed); text(q.x + 92, q.y + 5, TINY, b, WHITE); snprintf(b, sizeof(b), "%s %d x %d", say("Bild", "Size"), cut_h, cut_w); text(q.x + 92, q.y + 22, TINY, b, WHITE); snprintf(b, sizeof(b), "%s %.1f ms", say("Spiel", "Game"), v_game); text(q.x + 200, q.y + 1, TINY, b, GREY); snprintf(b, sizeof(b), "%s %.1f ms", say("Zeichnen", "Drawing"), v_draw); text(q.x + 200, q.y + 14, TINY, b, GREY); snprintf(b, sizeof(b), "%s %.1f ms", say("Grafikchip", "Graphics"), (float)chip_ms); text(q.x + 200, q.y + 27, TINY, b, GREY); flush(q); } }
    }
    else
    {
        for (int i = 0; i < 3; i++) { const bool lit = held == P_SYS + i || (i == 2 && ask_end); if (changed(P_SYS + i, 2 | lit << 2)) { put(R_SYS[i], pic + lit); flush(R_SYS[i]); } }
        if (changed(P_INFO, 2 | (ask_end != 0) << 2)) { const Rect_& q = R_INFO[0]; put(q, pic); if (ask_end) { text(q.x + 4, q.y + 2, MID, say("Zum Beenden noch einmal tippen.", "Tap once more to quit."), YELLOW); text(q.x + 4, q.y + 21, TINY, say("Was nicht gespeichert ist, geht verloren.", "Anything not saved will be lost."), WHITE); } else { snprintf(b, sizeof(b), "%s  ·  Version %s", say("Sprache: Deutsch", "Language: English"), BUILD_ID); text(q.x + 4, q.y + 4, TINY, b, WHITE); text(q.x + 4, q.y + 21, TINY, say("START + SELECT (1 Sekunde) beendet auch.", "START + SELECT (1 second) also quits."), GREY); } flush(q); }
    }
}
static bool in(const Rect_& r, int x, int y) { return x >= r.x - 1 && x < r.x + r.w + 1 && y >= r.y - 1 && y < r.y + r.h + 1; }
static void touched(int x, int y)      /* the finger has just come down */
{
    held = -1; for (int i = 0; i < 3; i++) if (in(R_TAB[i], x, y)) { page = i; ask_end = 0; return; }
    int depth; const u32 m = menu_top(&depth);
    if (page == 0 && depth < 2) { for (int i = 0; i < 5; i++) if (in(R_BTN[i], x, y)) { held = P_BTN + i; if (i == 4) want(KEY, 0x800); else if (m && (u32)i < count(MENU)) want(ROW, i); return; } }
    else if (page == 0) { if (in(R_BACK[0], x, y)) { held = P_BTN + 5; want(KEY, 0x4000); return; } const u32 n = count(m), cur = cursor(m), top = n > 5 ? std::min<u32>(n - 5, cur > 2 ? cur - 2 : 0) : 0; for (int i = 0; i < 5; i++) if (in(R_ROW[i], x, y) && top + i < n) { held = P_BTN + i; want(ENTRY, top + i); return; } }
    else if (page == 1) { for (int i = 0; i < 5; i++) { if (in(R_OPT_A[i], x, y)) set(i, 0); else if (in(R_OPT_B[i], x, y)) set(i, 1); else if (i == 3 && in(R_OPT_C[0], x, y)) set(i, 2); } }
    else for (int i = 0; i < 3; i++) if (in(R_SYS[i], x, y)) { held = P_SYS + i; if (i == 0) want(KEY, 8); else if (i == 1) want(KEY, 1); else if (ask_end) quit = true; else ask_end = svcGetSystemTick(); if (i != 2) ask_end = 0; return; }
}
static void save(void) { if (!save_it) return; save_it = false; card_door(true); FILE* f = fopen(FOLDER "options.txt", "r+"); if (!f) f = fopen(FOLDER "options.txt", "w"); if (!f) { card_door(false); return; } fprintf(f, "KHO2 %d %d %d %d %d\n", two(), show_fps, wish_.full, get(3), wish_.ease); fclose(f); card_door(false); }
static void load(void) { if (FILE* f = fopen(FOLDER "options.txt", "r")) { int v[6]; if (fscanf(f, "KHO%d %d %d %d %d %d", v + 5, v, v + 1, v + 2, v + 3, v + 4) == 6) wish_.smooth = v[0] && v[5] != 1, show_fps = v[1], wish_.full = v[2], wish_.sharp = v[3] == 1 && v[5] != 1, wish_.eight = v[3] == 2 || v[5] == 1, wish_.ease = v[4] || v[5] == 1; fclose(f); }      /* KHO1: a file of an older app. The owner wants 30 a second that never stumble, and 800 points */ }
static u8* whole_file(const char* n, u32* size) { FILE* f = fopen(n, "rb"); if (!f) return nullptr; fseek(f, 0, SEEK_END); *size = ftell(f); rewind(f); u8* p = (u8*)malloc(*size); if (p && fread(p, 1, *size, f) != *size) { free(p); p = nullptr; } fclose(f); return p; }
static bool start(void)
{
    u32 n, z; if (!(file_ = whole_file(say("romfs:/panel.bin", "romfs:/panel_en.bin"), &n)) || memcmp(file_, "KHP1", 4)) return false; const u32* h = (const u32*)file_; if (h[1] != 8 || h[2] != 4) return false; const u8* p = file_ + 12; for (auto& F : font) { const u32* q = (const u32*)p; F.h = q[0] & 0xFFFF; F.pad = q[0] >> 16; F.base = q[1]; letters_n = q[2]; if (letters_n > 128) return false; const u16* w = (const u16*)(p + 16); u32 at = 0; for (u32 i = 0; i < letters_n; i++) F.w[i] = w[i], F.at[i] = at, at += (w[i] + F.pad) * F.h; F.px = p + 16 + ((letters_n * 2 + 3) & ~3u); p = F.px + ((q[3] + 3) & ~3u); } pages = (const u16*)p; if (p + 8 * 320 * 240 * 2 != file_ + n) return false;
    if (u8* f = whole_file("romfs:/faces.bin", &z)) { const u32 k = ((u32*)f)[1]; const u8* q = f + 8; for (u32 i = 0; i < k; i++) { Face x; memcpy(&x, q, 36); x.px = (const u16*)(q + 36); q += 36 + x.n * FACE * FACE * 2; face.push_back(x); } }
    if (u8* f = whole_file(say("romfs:/names.bin", "romfs:/names_en.bin"), &z)) { const u32 k = ((u32*)f)[1]; std::vector<char>* s = new std::vector<char>; s->reserve(z + k); u8* q = f + 8; for (u32 i = 0; i < k; i++) { const u32 id = q[0] | q[1] << 8; if (id >= names.size()) names.resize(id + 1, Name{0, nullptr}); const char* at = s->data() + s->size(); s->insert(s->end(), (char*)q + 4, (char*)q + 4 + q[3]); s->push_back(0); names[id] = {q[2], at}; q += 4 + q[3]; } free(f); }
    fb = (u16*)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL); ready = true; return true;
}
static void off(void) { if (!on) return; on = false; drawn = -1; svcSleepThread(1000000); printf("\x1b[0m\x1b[2J\x1b[H"); }      /* the text again: something is wrong, or the end */
static std::vector<std::array<long, 3>> plan;      /* emulator only: panel.txt, lines "picture x y" = a finger for six pictures, "picture -1 0" = a photo */
static void tick(void (*photo)(const char*))      /* the main thread, 30 times a second */
{
    static bool down = false; int x = -1, y = -1; if (plan.empty()) { LightLock_Lock(&padlock); hidScanInput(); if (hidKeysHeld() & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); x = t.px; y = t.py; } LightLock_Unlock(&padlock); }
    else { static size_t at = 0; if (at < plan.size() && g_picture >= plan[at][0]) { if (plan[at][1] < 0) { char n[32]; snprintf(n, sizeof(n), "low_%ld.bmp", plan[at][0]); photo(n); at++; } else { static int n = 0; x = plan[at][1]; y = plan[at][2]; if (g_picture >= plan[at][0] + 6 && n > 1) at++, x = -1, n = 0; else n++; } } }
    if (x >= 0 && !down) touched(x, y); const u64 t0 = svcGetSystemTick(); if (x < 0) held = -1; down = x >= 0; if (ask_end && t0 - ask_end > (u64)(CPU_TICKS_PER_MSEC * 4000)) ask_end = 0; draw(); if (save_it && t0 - save_at > (u64)(CPU_TICKS_PER_MSEC * 2000)) save(); spent += svcGetSystemTick() - t0; ticks_n++;
}
}
