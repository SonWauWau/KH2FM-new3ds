/* The first room on the 3DS: the game's own code on core 0, its drawing lists translated and drawn on core 2 (room.cpp). No sound. The clock the game sees is the one of the PC version, so it does
 * exactly the same; the real time of every step is written down. Results: lower screen and sdmc:/kh2room (result.txt, steps.bin). From gate5/host.cpp; the PS2 system around the game is in gate4 */
#include <3ds.h>
#include <malloc.h>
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
#include <new>
#include "room.h"
#define SCREEN GFX_BOTTOM
#define LINEAR_MB 24u
#define RAMAT 0x0A000000u
#define CTXAT 0x09F00000u
u32 __ctru_heap_size = 28u << 20, __ctru_linear_heap_size = LINEAR_MB << 20;      /* 0x08000000 to 0x09C00000; then the game's registers and its 32 MB at fixed places */
static bool fixed(u32 at, u32 size) { u32 a = 0; return R_SUCCEEDED(svcControlMemory(&a, at, 0, size, MEMOP_ALLOC, (MemPerm)(MEMPERM_READ | MEMPERM_WRITE))) && a == at; }
void game_run(long); u32 host_stacks(int*); void game_ctx(void); void page_hashes_c(u32*);
static FILE* out; static LightLock lock; static volatile long g_picture = 0; static volatile int g_done = 0; static long last = 0; static bool valid = false, dumps = false;
static void both(const char* f, ...) { LightLock_Lock(&lock); va_list a; va_start(a, f); vprintf(f, a); va_end(a); if (out) { va_start(a, f); vfprintf(out, f, a); va_end(a); fflush(out); } LightLock_Unlock(&lock); }
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }
void host_out(const char* l) { both("%s\n", l); }
[[noreturn]] void host_end(bool good) { g_done = good ? 1 : 2; for (;;) svcSleepThread(1000000000); }
u8* host_stack(u32 n) { u8* p = (u8*)memalign(64, n); if (!p) { both("no memory for a stack\n"); host_end(false); } return p; }
std::string host_file(const char* n) { std::string s; FILE* f = fopen((std::string("romfs:/") + n).c_str(), "rb"); if (!f) { both("missing: %s\n", n); host_end(false); } fseek(f, 0, SEEK_END); s.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(&s[0], 1, s.size(), f) != s.size()) { both("cannot read %s\n", n); host_end(false); } fclose(f); return s; }
/* the disc: only the sectors that this run needs, gate5/pack.py */
struct Ext { u32 lsn, n, at; }; static std::vector<Ext> ext; static FILE* disc; static u64 io_now = 0, io_all = 0; static u32 io_bytes = 0, io_n = 0;
static void disc_open(void) { disc = fopen("romfs:/disc.bin", "rb"); u32 n = 0; if (!disc || fread(&n, 4, 1, disc) != 1) { both("missing: the disc\n"); host_end(false); } setvbuf(disc, NULL, _IONBF, 0); ext.resize(n); fseek(disc, 4, SEEK_SET); if (fread(ext.data(), 12, n, disc) != n) host_end(false); }
bool host_disc(u32 lsn, u32 off, u32 n, u8* to)
{
    const u64 t = svcGetSystemTick(); lsn += off / 2048; off %= 2048; bool ok = true; io_bytes += n; io_n++;
    while (n && ok) { auto e = std::upper_bound(ext.begin(), ext.end(), lsn, [](u32 v, const Ext& x) { return v < x.lsn; }); if (e == ext.begin() || lsn >= (--e)->lsn + e->n) { both("sector %lu is not in the app\n", (unsigned long)lsn); ok = false; break; }
        const u32 have = (e->lsn + e->n - lsn) * 2048 - off, k = std::min(have, n); fseek(disc, (e->at + lsn - e->lsn) * 2048 + off, SEEK_SET); ok = fread(to, 1, k, disc) == k; to += k; n -= k; lsn += (off + k) / 2048; off = (off + k) % 2048; }
    io_now += svcGetSystemTick() - t; return ok;
}
/* every 1/60 s of the game's clock */
static u32* ticks; static u8* ios; static std::vector<u32> hashes, places; static size_t hash_at = 0, place_at = 0; static u32 places_ok = 0, places_bad = 0, first_bad = 0; struct Cmp { long picture; u32 pages; std::string where; u32 other; }; static std::vector<Cmp> cmps;
void host_picture(long f)
{
    static u64 t0 = 0; const u64 t = svcGetSystemTick(); if (t0 && f < last + 2) ticks[f] = (u32)(t - t0 - io_now - room_waited), ios[f] = io_now != 0; io_all += io_now; io_now = 0; room_waited = 0; g_picture = f;
    const u32 pl = *(u32*)(RAMAT + 0x341708); if (pl) { static u32 old[3]; const u32* v = (const u32*)(RAMAT + (pl & 0x1FFFFFF) + 0x70); if (memcmp(old, v, 12)) { memcpy(old, v, 12); const bool same = place_at + 4 <= places.size() && places[place_at] == (u32)f && !memcmp(&places[place_at + 1], v, 12); if (same) places_ok++; else if (!places_bad++) first_bad = f; place_at += 4; } }
    if (hash_at < hashes.size() && hashes[hash_at] == (u32)f) {
        static u32 h[8192]; page_hashes_c(h); Cmp c = {f, 0, "", 0}; char b[24]; for (u32 p = 0; p < 8192; p++) if (h[p] != hashes[hash_at + 1 + p]) { c.other += p != 0x38C && p != 0x395 && p != 0x396 && p != 0x39E;      /* there 0x2b6708 keeps arguments that nobody set: whatever the console had in its registers (GATES.md) */
            if (c.pages++ < 24) { snprintf(b, sizeof(b), " %lx", (unsigned long)p * 4096); c.where += b; } }
        cmps.push_back(c); hash_at += 8193; if (dumps) { snprintf(b, sizeof(b), "ram_%ld", f); if (FILE* d = fopen((std::string(FOLDER) + b).c_str(), "wb")) { fwrite((void*)RAMAT, 1, 0x2000000, d); fclose(d); } }
    }
    if (f == SHOW_TO + 4) room_end();
    t0 = svcGetSystemTick();
}
static void game_main(void*)
{
    asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000));      /* toward zero, tiny numbers are 0 */
    game_ctx(); game_run(last); both("the game came back\n"); host_end(false);
}
static float p95(std::vector<float> v, float q = .95f) { std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)(v.size() * q))]; }
static void line(const char* n, const std::vector<float>& v, const char* end = "") { double s = 0; for (float x : v) s += x; both(" %-9s%6.1f%6.1f%6.1f%6.1f%s\n", n, s / v.size(), p95(v), p95(v, .99f), p95(v, 1), end); }
static void results(void)      /* lines of at most 40 letters: the lower screen */
{
    const std::string ref = host_file("lists.bin"); const u32* w = (const u32*)ref.data(); const size_t nref = ref.size() / 12; u32 same = 0, bad = 0, first = 0; for (size_t i = 0; i < shown.size(); i++) { const Shown& s = shown[i]; bad += s.bad != 0; if (i < nref && w[i * 3] == s.picture && w[i * 3 + 1] == s.number) same++; else if (!first) first = s.picture; }
    std::vector<float> g, l, d, c, u, m, k; int late = 0, filed = 0, slow = 0, n = 0, worst = 0; double dr = 0, tr = 0;
    for (size_t i = 0; i + 1 < shown.size(); i++) { const Shown& s = shown[i]; if (s.picture < RULE_FROM || s.picture + 2 > SHOW_TO) continue; const float gm = ms(ticks[s.picture + 1] + ticks[s.picture + 2]); const bool io = ios[s.picture + 1] || ios[s.picture + 2]; n++; g.push_back(gm); l.push_back(s.list); d.push_back(s.build); c.push_back(s.list + s.build); u.push_back(s.gpu); k.push_back(s.check); m.push_back(std::max(gm, std::max(c.back(), s.gpu))); dr += s.draws; tr += s.tris; filed += io; slow += m.back() > 2000 / 59.83f; const int gap = shown[i + 1].gap; if (!io) late += gap > 2; worst = std::max(worst, gap); }
    float number = 0, ontime = 0; if (n) { number = p95(m); ontime = 100.0f * (n - filed - late) / std::max(1, n - filed); both("\nms (30 a second)  mean   95%%   99%% worst\n"); line("game", g); line("lists", l); line("commands", d); line("both", c); line("chip", u); line("largest", m, " *"); both("%d steps, %.0f draws, %.0f triangles\non time %.1f%%: %d late, %d over 33 ms\n", n, dr / n, tr / n, ontime, late, slow); if (out) fprintf(out, " comparing with the PC (not part of a real game):\n"); if (out) { double s = 0; for (float x : k) s += x; fprintf(out, " %.1f ms; longest gap %.0f ms; steps with file reads %d\n", s / n, worst * 1000 / 59.83f, filed); } }
    const u32 want = places.size() / 4; u32 other = 0; for (auto& c : cmps) { other += c.other; if (out) fprintf(out, "Memory %ld: %lu parts differ, %lu not explained%s\n", c.picture, (unsigned long)c.pages, (unsigned long)c.other, c.where.c_str()); }
    int ns = 0; const u32 st = host_stacks(&ns); if (out) fprintf(out, "Files: %lu reads, %.1f MB, %.1f s; stacks %d, deepest %lu; models %lu, %lu KB; graphics memory free %.1f MB\n", (unsigned long)io_n, io_bytes / 1048576.0, ms(io_all) / 1000, ns, (unsigned long)st, (unsigned long)room_models, (unsigned long)room_kb, room_free());
    const bool lists = same == nref && shown.size() == nref && !bad, ok = places_ok == want && !places_bad && !other && cmps.size() * 8193 == hashes.size() && lists; const float freemb = osGetMemRegionFree(MEMREGION_APPLICATION) / 1048576.0f + mallinfo().fordblks / 1048576.0f + room_free();
    both("Free memory %.0f MB\nPlaces %lu of %lu, memory %lu\nDrawing lists as on the PC: %lu of %lu\n", freemb, (unsigned long)places_ok, (unsigned long)want, (unsigned long)other, (unsigned long)same, (unsigned long)nref); if (places_bad) both("first other place in picture %lu\n", (unsigned long)first_bad); if (first) both("first other list in picture %lu\n", (unsigned long)first); if (bad) both("%lu lists with unknown pieces\n", (unsigned long)bad);
    static const char* const V[] = {"GO", "GO for rooms, too tight for more", "REWORK", "TOO SLOW"}; int v = number <= 28 ? 0 : number <= 33.3f ? 1 : number <= 40 ? 2 : 3; if (ontime < 95 && v < 3) v++;
    if (!ok) both("NOT VALID: not the same as on the PC\n"); else both("\n%.1f ms, %.1f%% on time\n%s\n", number, ontime, valid ? V[v] : "no verdict here, only on a 2DS"); both("%s\n", ok ? "Finished." : "Finished, not valid.");
    printf("Saving the times, up to a minute...\n"); if (FILE* f = fopen(FOLDER "steps.bin", "wb")) { std::vector<u16> b; for (auto& s : shown) { b.push_back(s.picture); for (float x : {(float)ms(ticks[s.picture + 1] + ticks[s.picture + 2]), s.list, s.build, s.gpu}) b.push_back((u16)std::min(65535.0f, x * 100)); b.push_back(s.gap); b.push_back(s.draws); b.push_back(s.tris); } fwrite(b.data(), 2, b.size(), f); fclose(f); }
}
int main(void)
{
    LightLock_Init(&lock); gfxInitDefault(); consoleInit(SCREEN, NULL); mkdir("sdmc:/kh2gate5", 0777); mkdir("sdmc:/kh2room", 0777); remove(FOLDER "result_old.txt"); rename(FOLDER "result.txt", FOLDER "result_old.txt"); out = fopen(FOLDER "result.txt", "w"); both("KH2: the first room\nbuild " BUILD_ID "\n");
    bool n3 = false; APT_CheckNew3DS(&n3); u8 model = 0xFF; cfguInit(); CFGU_GetSystemModel(&model); cfguExit(); float lp[2]; for (int i = 0; i < 2; i++) { osSetSpeedupEnable(i); svcSleepThread(30000000); lp[i] = 1e9f; for (int k = 0; k < 4; k++) { const u64 t = svcGetSystemTick(); u32 n = 600000; asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(n) :: "cc"); lp[i] = std::min(lp[i], ms(svcGetSystemTick() - t)); } }
    s64 e = 0; const bool emu = R_SUCCEEDED(svcGetSystemInfo(&e, 0x20000, 0)) && e; const float clock = lp[0] / lp[1]; both("New: %s model %d, fast clock x%.2f%s\n", n3 ? "yes" : "NO", model, clock, emu ? ", emulator" : ""); valid = n3 && !emu && clock > 2.8f; if (!valid && !emu) both("NOT VALID as a result: needs a New 2DS/3DS at full speed\n");
    aptSetHomeAllowed(false); aptSetSleepAllowed(false); Thread th = NULL;
    /* the memory card starts empty, as on the PC */
    mkdir("sdmc:/kh2gate5/card", 0777); if (::DIR* d = opendir("sdmc:/kh2gate5/card")) { int n = 0; while (dirent* x = readdir(d)) n += x->d_name[0] != '.'; closedir(d); if (n) both("the test's own memory card is not empty\n"); }
    if (R_FAILED(romfsInit())) both("NOT VALID: no files in the app\n"); else if (!fixed(RAMAT - 0x8000, 0x2010000) || !fixed(CTXAT, 0x10000)) both("NOT VALID: no memory for the game's 32 MB\n");
    else {
        memset((void*)RAMAT, 0, 0x2000000); disc_open(); last = atol(host_file("last.txt").c_str()); ticks = (u32*)calloc(last + 8, 4); ios = (u8*)calloc(last + 8, 1); std::string s = host_file("hash.bin"); hashes.assign((u32*)s.data(), (u32*)(s.data() + s.size())); s = host_file("places.bin"); places.assign((u32*)s.data(), (u32*)(s.data() + s.size())); if (FILE* d = fopen(FOLDER "dump.txt", "r")) { dumps = true; fclose(d); }
        both("The game runs by itself. For a few\nminutes there is only text here, then\nthe room appears on the upper screen.\nPlease press nothing until\n\"Press START to exit\" appears.\n\n"); 
        bool ok = room_start(emu); for (int i = 0; ok && !room_state && i < 600; i++) svcSleepThread(100000000); ok = ok && room_state == 1; if (!ok) both("NOT VALID: the drawing did not start\n%s\n", room_error); else
        th = threadCreate(game_main, NULL, 512 << 10, 0x31, 0, false); if (!th) both("NOT VALID: no thread\n");
    }
    const u64 t0 = svcGetSystemTick(); u64 shown = 0, moved = t0; long seen = -1; bool told = false; while (aptMainLoop()) {
        hidScanInput(); if ((g_done || !th || told) && hidKeysDown() & KEY_START) break; const u64 now = svcGetSystemTick(); if (g_picture != seen) { seen = g_picture; moved = now; }
        if (th && !g_done && !told && room_chip() && now - moved > (u64)(CPU_TICKS_PER_MSEC * 8000.0)) { told = true; both("\nSTOPPED: the graphics chip hangs,\nin picture %ld.\nTake a photo, then hold POWER.\n", seen); }
        const bool quiet = seen >= SHOW_FROM && seen <= SHOW_TO;      /* nothing new on the lower screen while it counts */
        if (th && !g_done && !quiet && now - shown > (u64)(CPU_TICKS_PER_MSEC * 2000)) { shown = now; LightLock_Lock(&lock); printf("\x1b[2K\rpicture %ld of %ld, %lu s", seen, last, (unsigned long)(ms(now - t0) / 1000)); fflush(stdout); LightLock_Unlock(&lock); }
        if (g_done == 1) { g_done = 3; both("\nThe run took %lu s.\n", (unsigned long)(ms(now - t0) / 1000)); results(); if (out) { fclose(out); out = NULL; } printf("\nPress START to exit\n"); }
        else if (g_done == 2) { g_done = 3; both("\nSTOPPED in picture %ld.\n", seen); if (out) { fclose(out); out = NULL; } printf("Press START to exit\n"); }
        else if (th && !g_done && !told && now - moved > (u64)(CPU_TICKS_PER_MSEC * 60000.0)) { told = true; both("\nSTOPPED: nothing for a minute, in picture %ld.\nPress START to exit\n", seen); }
        svcSleepThread(100000000);
    }
    if (out) fclose(out); gfxExit(); _exit(0);
}
