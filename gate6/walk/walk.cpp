/* Tram Common, steered by the player: the game's own code on core 0, its drawing on core 2 (stage.cpp). No sound. The way there is played from a script (keys.txt, until picture 18,600),
 * after that the controller of the console steers. The game's clock is the one of the PC version and every input is written down (play.bin), so the PC can play the same walk again and compare:
 * a number over all drawing lists and the whole memory at the end (gate6/walk/check.py). Results: lower screen and sdmc:/kh2walk (result.txt, play.bin). From ../app/host.cpp */
#include <3ds.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <algorithm>
#include <string>
#include <vector>
#include <array>
#include <new>
#include "stage.h"
#include "../window.h"
#define SCREEN GFX_BOTTOM
#define LINEAR_MB 44u
#define RAMAT 0x0A000000u
#define CTXAT 0x09F00000u
u32 __ctru_heap_size = 28u << 20, __ctru_linear_heap_size = LINEAR_MB << 20;      /* 0x08000000 to 0x09C00000; then the game's registers and its 32 MB at fixed places */
static bool fixed(u32 at, u32 size) { u32 a = 0; return R_SUCCEEDED(svcControlMemory(&a, at, 0, size, MEMOP_ALLOC, (MemPerm)(MEMPERM_READ | MEMPERM_WRITE))) && a == at; }
void game_run(long); u32 host_stacks(int*); void game_ctx(void); void page_hashes_c(u32*);
static FILE* out; static LightLock lock; static volatile long g_picture = 0; static volatile int g_done = 0; static bool valid = false, emu = false;
static void both(const char* f, ...) { LightLock_Lock(&lock); va_list a; va_start(a, f); vprintf(f, a); va_end(a); if (out) { va_start(a, f); vfprintf(out, f, a); va_end(a); fflush(out); } LightLock_Unlock(&lock); }
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }
void host_out(const char* l) { both("%s\n", l); }
[[noreturn]] void host_end(bool good) { g_done = good ? 1 : 2; for (;;) svcSleepThread(1000000000); }
u8* host_stack(u32 n) { u8* p = (u8*)memalign(64, n); if (!p) { both("no memory for a stack\n"); host_end(false); } return p; }
std::string host_file(const char* n) { std::string s; FILE* f = fopen((std::string("romfs:/") + n).c_str(), "rb"); if (!f) { both("missing: %s\n", n); host_end(false); } fseek(f, 0, SEEK_END); s.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(&s[0], 1, s.size(), f) != s.size()) { both("cannot read %s\n", n); host_end(false); } fclose(f); return s; }
/* the disc: only the sectors that this run needs, gate5/pack.py */
struct Ext { u32 lsn, n, at; }; static std::vector<Ext> ext; static FILE* disc; static u64 io_now = 0, io_all = 0; static u32 io_bytes = 0, io_n = 0;
static void disc_open(void) { disc = fopen("romfs:/disc.bin", "rb"); u32 n = 0; if (!disc || fread(&n, 4, 1, disc) != 1) { both("missing: the disc\n"); host_end(false); } setvbuf(disc, NULL, _IONBF, 0); ext.resize(n); fseek(disc, 4, SEEK_SET); if (fread(ext.data(), 12, n, disc) != n) host_end(false); }
static void missing_sector(u32 lsn);
bool host_disc(u32 lsn, u32 off, u32 n, u8* to)
{
    const u64 t = svcGetSystemTick(); lsn += off / 2048; off %= 2048; bool ok = true; io_bytes += n; io_n++;
    while (n && ok) { auto e = std::upper_bound(ext.begin(), ext.end(), lsn, [](u32 v, const Ext& x) { return v < x.lsn; }); if (e == ext.begin() || lsn >= (--e)->lsn + e->n) { missing_sector(lsn); }
        const u32 have = (e->lsn + e->n - lsn) * 2048 - off, k = std::min(have, n); fseek(disc, (e->at + lsn - e->lsn) * 2048 + off, SEEK_SET); ok = fread(to, 1, k, disc) == k; to += k; n -= k; lsn += (off + k) / 2048; off = (off + k) % 2048; }
    io_now += svcGetSystemTick() - t; return ok;
}
struct Pad { u16 buttons; u8 rx, ry, lx, ly; }; extern void (*pad_hook)(Pad&); extern long frames;      /* gate4/os.h */
struct Rec { u32 frame; u16 buttons; u8 rx, ry, lx, ly; u16 zero; };
/* ---- the controller. Small steps of the sticks are dropped, so that the recording stays small: 5 bits for each direction of the circle pad, 3 for the camera */
struct Input { u32 frame; u16 buttons, sticks; }; static std::vector<Input> inputs; static bool inputs_full = false; static LightLock padlock; static volatile bool quit = false, live = false; static volatile u32 window = 0; static u64 pad_ticks = 0;
static u16 pack(int lx, int ly, int rx, int ry) { return (lx + 15) | (ly + 15) << 5 | (rx + 3) << 10 | (ry + 3) << 13; }
static u8 stick(int k, int n) { return k == n ? 255 : k == -n ? 0 : 128 + k * 127 / n; }
static void unpack(const Input& i, Pad& p) { p.buttons = i.buttons; p.lx = stick((i.sticks & 31) - 15, 15); p.ly = stick(15 - (i.sticks >> 5 & 31), 15); p.rx = stick((i.sticks >> 10 & 7) - 3, 3); p.ry = stick(3 - (i.sticks >> 13 & 7), 3); }
static int level(int v, int full, int n) { return std::clamp((int)lroundf((float)v * n / full), -n, n); }
static u16 buttons(u32 k)
{
    static const struct { u32 key; u16 b; } T[] = {{KEY_A, 0x2000}, {KEY_B, 0x4000}, {KEY_X, 0x1000}, {KEY_Y, 0x8000}, {KEY_L, 0x0400}, {KEY_R, 0x0800}, {KEY_ZL, 0x0100}, {KEY_ZR, 0x0200}, {KEY_DUP, 0x0010}, {KEY_DRIGHT, 0x0020}, {KEY_DDOWN, 0x0040}, {KEY_DLEFT, 0x0080}, {KEY_START, 0x0008}, {KEY_SELECT, 0x0001}};
    u16 b = 0; for (auto& t : T) if (k & t.key) b |= t.b; if ((b & 9) == 9) b &= ~9; return b;      /* START and SELECT together are for the app, not for the game */
}
static std::vector<Rec> test; static size_t test_at = 0; static long test_end = 0, test_sixty = 0;      /* emulator only: a recorded walk instead of the controller, sdmc:/kh2walk/test.bin; it ends at the picture in test_end.txt */
static bool sixty_used = false; static u64 game_busy = 0, sixty_busy = 0, sixty_wait = 0; static u32 sixty_steps = 0;
static void steer(Pad& p)      /* the game's thread, once a picture of the game's clock */
{
    if (frames < RULE_FROM) return; live = true; if (test_sixty && frames >= test_sixty) rate_sixty = true;
    if (rate_sixty) sixty_used = true;
    if (frames % 16 == 0) window = window_text((const u8*)RAMAT);
    if (!test.empty()) { while (test_at + 1 < test.size() && (long)test[test_at + 1].frame <= frames) test_at++; const Rec& r = test[test_at]; if ((long)r.frame <= frames) p = {r.buttons, r.rx, r.ry, r.lx, r.ly}; if (test_end && frames >= test_end) quit = true; return; }
    static Input now = {0, 0, pack(0, 0, 0, 0)}; if (frames % 2 == 0) {
        const u64 t = svcGetSystemTick(); LightLock_Lock(&padlock); hidScanInput(); const u32 k = hidKeysHeld(); circlePosition c, s = {0, 0}; hidCircleRead(&c); hidCstickRead(&s); LightLock_Unlock(&padlock); pad_ticks += svcGetSystemTick() - t;
        static int held = 0; held = k & KEY_START && k & KEY_SELECT ? held + 2 : 0; if (held >= 60 || (test_end && frames >= test_end)) quit = true;      /* one second */
        static bool touched = false; const bool touch = k & KEY_TOUCH; if (touch && !touched) rate_sixty = !rate_sixty; touched = touch;
        if (c.dx * c.dx + c.dy * c.dy < 25 * 25) c.dx = c.dy = 0; if (s.dx * s.dx + s.dy * s.dy < 30 * 30) s.dx = s.dy = 0;
        const Input i = {(u32)frames, buttons(k), pack(level(c.dx, 140, 15), level(c.dy, 140, 15), level(s.dx, 120, 3), level(s.dy, 120, 3))};
        if (inputs.empty() || i.buttons != now.buttons || i.sticks != now.sticks) { if (inputs.size() < inputs.capacity()) inputs.push_back(i); else inputs_full = true; now = i; }
    }
    unpack(now, p);
}
/* ---- every 1/60 s of the game's clock */
static u16 *ticks, *copying; static u8* ios; enum { TICKS = STEPS * 2 + 400 }; static u32 last_hash[8192]; static long end_picture = 0; static u32 want_sector = 0;
static void missing_sector(u32 lsn) { want_sector = lsn; g_done = 5; for (;;) svcSleepThread(1000000000); }
void host_picture(long f)
{
    static u64 t0 = 0; const u64 t = svcGetSystemTick(); const long i = f - SHOW_FROM; if (t0 && i >= 0 && i < TICKS) ticks[i] = (u16)std::min(65535.f, ms(t - t0 - io_now - room_waited) * 100), copying[i] = (u16)std::min(65535.f, ms(room_copying) * 100), ios[i] = io_now != 0; if (t0) { if (rate_sixty) sixty_busy += t - t0 - io_now - room_waited, sixty_wait += room_waited, sixty_steps++; const float g = ms(t - t0 - io_now - room_waited); if (g > 0) game_busy += (u64)(g * CPU_TICKS_PER_MSEC); } io_all += io_now; io_now = 0; room_waited = 0; room_copying = 0; g_picture = f;
    if (quit) { end_picture = f; page_hashes_c(last_hash); if (emu) if (FILE* d = fopen(FOLDER "ram_end.bin", "wb")) { fwrite((void*)RAMAT, 1, 0x2000000, d); fclose(d); } room_end(); host_end(true); }
    t0 = svcGetSystemTick();
}
static void game_main(void*)
{
    asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000));      /* toward zero, tiny numbers are 0 */
    game_ctx(); pad_hook = steer; game_run(0x7FFFFFF0); both("the game came back\n"); host_end(false);
}
extern std::vector<u32> sun_log;      /* gate4/hw.cpp */
static float p95(std::vector<float> v, float q = .95f) { std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)(v.size() * q))]; }
static void line(const char* n, const std::vector<float>& v, const char* end = "") { double s = 0; for (float x : v) s += x; both(" %-9s%6.1f%6.1f%6.1f%6.1f%s\n", n, s / v.size(), p95(v), p95(v, .99f), p95(v, 1), end); }
static double sixty_s = 0, sixty_n = 0, sixty_f = 0;      /* time with 60 a second switched on: seconds, pictures shown, pictures of the game's clock */
static void save_walk(void)      /* also after a stop: the PC plays the same walk again and finds the place */
{
    printf("Saving your walk, up to a minute...\n"); if (FILE* f = fopen(FOLDER "play.bin", "wb")) { std::vector<u32> b = {0x4B4C4157, 2, (u32)end_picture, (u32)inputs.size(), (u32)room_checks.size(), room_steps, room_chain, (u32)inputs_full}; b.insert(b.end(), (u32*)inputs.data(), (u32*)(inputs.data() + inputs.size())); b.insert(b.end(), (u32*)room_checks.data(), (u32*)(room_checks.data() + room_checks.size())); if (end_picture) b.insert(b.end(), last_hash, last_hash + 8192); fwrite(b.data(), 4, b.size(), f); fclose(f); }
    if (FILE* f = fopen(FOLDER "sun.bin", "wb")) { fwrite(sun_log.data(), 4, sun_log.size(), f); fclose(f); }      /* the answers about the sun came from the picture: the PC needs them */
}
static void results(float seconds)      /* lines of at most 40 letters: the lower screen */
{
    std::vector<float> g, l, d, c, u, m, f2, cp; int late = 0, filed = 0, slow = 0, n = 0, worst = 0; double dr = 0, tr = 0; u32 most = 0; float wf = 0, wl = 0; u32 wfp = 0, wlp = 0;
    for (size_t i = 0; i + 1 < shown.size(); i++) { const Shown& s = shown[i]; const long k = (long)s.picture - SHOW_FROM; if (s.sixty || s.picture < RULE_FROM || k + 2 >= TICKS || shown[i + 1].picture != s.picture + 2) continue; const float gm = (ticks[k + 1] + ticks[k + 2]) / 100.f; const bool io = ios[k + 1] || ios[k + 2]; n++; g.push_back(gm); l.push_back(s.list); d.push_back(s.build); f2.push_back(s.flat); if (s.flat > wf) wf = s.flat, wfp = s.picture; if (m.empty() || std::max(gm, std::max(s.list + s.build + s.flat, s.gpu)) > wl) wl = std::max(gm, std::max(s.list + s.build + s.flat, s.gpu)), wlp = s.picture; cp.push_back((copying[k + 1] + copying[k + 2]) / 100.f); c.push_back(s.list + s.build + s.flat); u.push_back(s.gpu); m.push_back(std::max(gm, std::max(c.back(), s.gpu))); dr += s.draws; tr += s.tris; most = std::max<u32>(most, s.draws); filed += io; slow += m.back() > 2000 / 59.83f; const int gap = shown[i + 1].gap; if (!io) late += gap > 2; worst = std::max(worst, gap); }
    float number = 0, ontime = 0; if (n > 10) { number = p95(m); ontime = 100.0f * (n - filed - late) / std::max(1, n - filed); both("\nms (30 a second)  mean   95%%   99%% worst\n"); line("game", g); line("lists", l); line("commands", d); line("windows", f2); line("all three", c); line("chip", u); line("largest", m, " *"); both("%d steps, %.0f draws, %.0f triangles\non time %.1f%%: %d late, %d over 33 ms\n", n, dr / n, tr / n, ontime, late, slow); if (out) { double a = 0; for (float x : cp) a += x; fprintf(out, "copying what the game sends (inside its own time): %.2f ms, 95 %% %.2f, worst %.2f\n", a / cp.size(), p95(cp), p95(cp, 1)); } if (out) fprintf(out, "slowest windows in picture %lu, slowest of all in picture %lu; longest gap %.0f ms; steps with file reads %d; most draws %lu\n", (unsigned long)wfp, (unsigned long)wlp, worst * 1000 / 59.83f, filed, (unsigned long)most); }
    int ns = 0; const u32 st = host_stacks(&ns); if (out) fprintf(out, "Files: %lu reads, %.1f MB, %.1f s; stacks %d, deepest %lu; models %lu, %lu KB; graphics memory free %.1f MB\nInputs %u; reading the controller %.3f ms each; effect lists %lu\n", (unsigned long)io_n, io_bytes / 1048576.0, ms(io_all) / 1000, ns, (unsigned long)st, (unsigned long)room_models, (unsigned long)room_kb, room_free(), (unsigned)inputs.size(), ms(pad_ticks) / std::max<u32>(1, room_steps), (unsigned long)room_lists); if (out) { static char b[1600]; room_report(b, sizeof(b)); fputs(b, out); fprintf(out, "Heap: %.1f MB free of %.0f\n", (__ctru_heap_size - mallinfo().uordblks) / 1048576.0, __ctru_heap_size / 1048576.0); }
    const float freemb = osGetMemRegionFree(MEMREGION_APPLICATION) / 1048576.0f + mallinfo().fordblks / 1048576.0f + room_free();
    both("Free memory %.0f MB. Steps drawn: %lu\nwith something the app cannot draw: %lu\n", freemb, (unsigned long)room_steps, (unsigned long)room_missing);
    static const char* const V[] = {"GO", "GO for rooms, too tight for more", "REWORK", "TOO SLOW"}; int v = number <= 28 ? 0 : number <= 33.3f ? 1 : number <= 40 ? 2 : 3; if (ontime < 95 && v < 3) v++;
    if (sixty_used) both("60 FPS mode: %.0f s, %.1f a second,\nspeed %.0f %% (not counted above)\n", sixty_s, sixty_n / std::max(1., sixty_s), sixty_f / std::max(1., sixty_s) / .5983);
    if (sixty_used && out) fprintf(out, "60 mode, the game, ms for each 1/60 s: %.2f, waiting for core 2 %.2f; pictures of the game's clock %lu\n", ms(sixty_busy) / std::max<u32>(1, sixty_steps), ms(sixty_wait) / std::max<u32>(1, sixty_steps), (unsigned long)sixty_steps);
    if (n < 1800) both("Less than a minute: too short to judge\n"); else both("\n%.1f ms, %.1f%% on time\n%s\n", number, ontime, valid ? V[v] : "no verdict here, only on a 2DS");
    save_walk();
    if (emu) if (FILE* f = fopen(FOLDER "steps.bin", "wb")) { for (auto& s : shown) { const u32 r[4] = {s.picture, s.number, s.flats, (u32)s.draws | (u32)s.bad << 16}; fwrite(r, 4, 4, f); } fclose(f); }
    both("Finished.\n"); (void)seconds;
}
static void lower(const char* name)      /* emulator only: a picture of the lower screen */
{
    if (!emu) return; u16 w, h; const u16* fb = (const u16*)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h); FILE* f = fopen((std::string(FOLDER) + name).c_str(), "wb"); if (!f) return; const u32 row = 3 * h, size = 54 + row * 240; u8 hd[54] = {'B', 'M'}; auto p32 = [&](int o, u32 v) { memcpy(hd + o, &v, 4); }; p32(2, size); p32(10, 54); p32(14, 40); p32(18, h); p32(22, 240); hd[26] = 1; hd[28] = 24; fwrite(hd, 1, 54, f);
    static u8 l[960]; for (int y = 0; y < 240; y++) { for (int x = 0; x < h; x++) { const u16 c = fb[x * 240 + y]; l[3 * x] = (c & 31) << 3; l[3 * x + 1] = (c >> 5 & 63) << 2; l[3 * x + 2] = c >> 11 << 3; } fwrite(l, 1, row, f); } fclose(f);
}
/* ---- pictures a second, once a second, on the lower screen */
static void fps(void)
{
    static u64 t0 = 0, g0 = 0, b0 = 0; static u32 n0 = 0; static long f0 = 0; const u64 t = svcGetSystemTick(); if (t0 && t - t0 < (u64)(CPU_TICKS_PER_MSEC * 1000)) return; const u32 n = room_drawn; const long f = g_picture; const u64 g = game_busy, b = room_busy;
    if (t0) {
        const float s = ms(t - t0) / 1000, v = (n - n0) / s; const u32 k = std::max<u32>(1, n - n0); const int w = std::min(99, (int)(v + .5f)), speed = (int)((f - f0) / s / 59.83f * 100 + .5f); if (rate_sixty) sixty_s += s, sixty_n += n - n0, sixty_f += f - f0;
        static const u16 D[10] = {075557, 022222, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717}; const int c = v >= (rate_sixty ? 55 : 28.5f) ? 42 : v >= 25 ? 43 : 41;
        LightLock_Lock(&lock); printf("\x1b[21;1H Touch this screen: 30 <-> 60 FPS"); for (int y = 0; y < 5; y++) { printf("\x1b[%d;2H", 23 + y); for (int d : {w / 10, w % 10}) { for (int x = 0; x < 3; x++) printf(D[d] >> (3 * (4 - y) + 2 - x) & 1 ? "\x1b[%dm  " : "\x1b[0m  ", c); printf("\x1b[0m  "); } }
        printf("\x1b[23;19HFPS (set to %d)", rate_sixty ? 60 : 30); printf("\x1b[24;19Hspeed   %3d %%", speed); printf("\x1b[25;19Hgame   %5.1f ms", ms(g - g0) / k); printf("\x1b[26;19Hdrawing%5.1f ms", ms(b - b0) / k); fflush(stdout); LightLock_Unlock(&lock);
    }
    t0 = t; n0 = n; f0 = f; g0 = g; b0 = b;
}
static u32 keys(void) { LightLock_Lock(&padlock); hidScanInput(); const u32 k = hidKeysHeld(); LightLock_Unlock(&padlock); return k; }
int main(void)
{
    LightLock_Init(&lock); LightLock_Init(&padlock); gfxInitDefault(); consoleInit(SCREEN, NULL); mkdir("sdmc:/kh2gate5", 0777); mkdir("sdmc:/kh2walk", 0777); remove(FOLDER "result_old.txt"); rename(FOLDER "result.txt", FOLDER "result_old.txt"); out = fopen(FOLDER "result.txt", "w"); both("KH2: walk through Tram Common\nbuild " BUILD_ID "\n");
    bool n3 = false; APT_CheckNew3DS(&n3); u8 model = 0xFF; cfguInit(); CFGU_GetSystemModel(&model); cfguExit(); float lp[2]; for (int i = 0; i < 2; i++) { osSetSpeedupEnable(i); svcSleepThread(30000000); lp[i] = 1e9f; for (int k = 0; k < 4; k++) { const u64 t = svcGetSystemTick(); u32 n = 600000; asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(n) :: "cc"); lp[i] = std::min(lp[i], ms(svcGetSystemTick() - t)); } }
    s64 e = 0; emu = R_SUCCEEDED(svcGetSystemInfo(&e, 0x20000, 0)) && e; const float clock = lp[0] / lp[1]; both("New: %s model %d, fast clock x%.2f%s\n", n3 ? "yes" : "NO", model, clock, emu ? ", emulator" : ""); valid = n3 && !emu && clock > 2.8f; if (!valid && !emu) both("NOT VALID as a result: needs a New 2DS/3DS at full speed\n");
    aptSetHomeAllowed(false); aptSetSleepAllowed(false); Thread th = NULL;
    /* the memory card starts empty, as on the PC */
    mkdir("sdmc:/kh2gate5/card", 0777); if (::DIR* d = opendir("sdmc:/kh2gate5/card")) { int n = 0; while (dirent* x = readdir(d)) n += x->d_name[0] != '.'; closedir(d); if (n) both("the test's own memory card is not empty\n"); }
    if (R_FAILED(romfsInit())) both("NOT VALID: no files in the app\n"); else if (!fixed(RAMAT - 0x8000, 0x2010000) || !fixed(CTXAT, 0x10000)) both("NOT VALID: no memory for the game's 32 MB\n");
    else {
        memset((void*)RAMAT, 0, 0x2000000); disc_open(); ticks = (u16*)calloc(TICKS, 2); copying = (u16*)calloc(TICKS, 2); ios = (u8*)calloc(TICKS, 1); inputs.reserve(65536);
        if (emu) { if (FILE* f = fopen(FOLDER "test.bin", "rb")) { Rec r; while (fread(&r, sizeof(r), 1, f) == 1) test.push_back(r); fclose(f); printf("a recorded walk steers: %u inputs\n", (unsigned)test.size()); } if (FILE* f = fopen(FOLDER "test_end.txt", "r")) { if (fscanf(f, "%ld", &test_end) != 1) test_end = 0; fclose(f); } if (FILE* f = fopen(FOLDER "sixty.txt", "r")) { if (fscanf(f, "%ld", &test_sixty) != 1) test_sixty = 0; fclose(f); } }
        both("\nThe game plays the way to Tram Common\nby itself, about a minute of text.\nThen you steer Roxas.\n\n");
        bool ok = room_start(emu); for (int i = 0; ok && !room_state && i < 600; i++) svcSleepThread(100000000); ok = ok && room_state == 1; if (!ok) both("NOT VALID: the drawing did not start\n%s\n", room_error); else
        th = threadCreate(game_main, NULL, 512 << 10, 0x31, 0, false); if (!th) both("NOT VALID: no thread\n");
    }
    const u64 t0 = svcGetSystemTick(); u64 said = 0, moved = t0; long seen = -1; bool told = false, started = false; u32 shown_window = 0;
    while (aptMainLoop()) {
        const u64 now = svcGetSystemTick(); if (g_picture != seen) { seen = g_picture; moved = now; }
        if (g_done >= 3 && g_done != 5) { if (keys() & KEY_START) break; }
        else if (told) { if (keys() & KEY_START) break; }
        if (!th && !g_done) { g_done = 3; printf("Press START to exit\n"); }
        if (th && !g_done && !told && room_chip() && now - moved > (u64)(CPU_TICKS_PER_MSEC * 8000.0)) { told = true; both("\nSTOPPED: the graphics chip hangs,\nin picture %ld.\nTake a photo, then hold POWER.\n", seen); }
        if (th && !g_done && !live && now - said > (u64)(CPU_TICKS_PER_MSEC * 1000)) { said = now; LightLock_Lock(&lock); printf("\x1b[2K\ron the way: %d %%", (int)std::min(99L, std::max(0L, seen) * 100 / RULE_FROM)); fflush(stdout); LightLock_Unlock(&lock); }
        if (live && !started) { started = true; LightLock_Lock(&lock); printf("\x1b[2J\x1b[H\n YOU STEER ROXAS NOW\n\n Circle pad   walk, run\n C-stick      camera\n B            jump\n A            go on in messages\n X Y L R ZL ZR and the cross are\n              the ones of the PS2\n START        pause, help\n SELECT       through Roxas' eyes\n\n To end: hold START and SELECT\n together for a second.\n\n"); fflush(stdout); LightLock_Unlock(&lock); lower("low_start.bmp"); }
        if (live && !g_done && (window != 0) != (shown_window != 0)) { shown_window = window; lower(shown_window ? "low_window.bmp" : "low_after.bmp"); }
        if (g_done == 1 || g_done == 5) { const bool end = g_done == 5; g_done = 3; printf("\x1b[2J\x1b[H"); if (end) both("The game wants to go on into a part that\nis not in this app (sector %lu).\nThat is the end of this test.\n", (unsigned long)want_sector); results(ms(now - t0) / 1000); if (out) { fclose(out); out = NULL; } printf("\nPress START to exit\n"); lower("low_end.bmp"); }
        else if (g_done == 2) { g_done = 3; both("\nSTOPPED in picture %ld.\n", seen); end_picture = seen; int ns = 0; const u32 st = host_stacks(&ns); both("stacks %d, deepest %lu, heap free %.1f MB\n", ns, (unsigned long)st, mallinfo().fordblks / 1048576.0 + (__ctru_heap_size - mallinfo().arena) / 1048576.0); save_walk(); both("Take a photo, please.\n"); if (out) { fclose(out); out = NULL; } printf("Press START to exit\n"); }
        else if (th && !g_done && !told && now - moved > (u64)(CPU_TICKS_PER_MSEC * 60000.0)) { told = true; both("\nSTOPPED: nothing for a minute, in picture %ld.\nPress START to exit\n", seen); }
        if (started && !g_done && !told) fps(); if (emu && test_sixty && seen > test_sixty + 900 && !g_done) { static bool once = false; if (!once) lower("low_sixty.bmp"); once = true; }
        svcSleepThread(100000000);
    }
    if (out) fclose(out); gfxExit(); _exit(0);
}
