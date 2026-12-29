/* Gate 5: the game's own code on the New 2DS XL, without picture and sound. The game runs in a thread on core 0, the clock it sees is the one of the PC version, so it does exactly the same; the real
 * time of every picture is written down. Results: screen and sdmc:/kh2gate5 (result.txt, pictures.bin). The PS2 system around the game is gate4/*.cpp, the same as on the PC */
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
#include "scenes.h"                                /* static const struct { const char* name; long from, to; bool rule; } scenes[] */
#ifdef DRAW                                         /* second part of the gate: the drawing of Gate 3 on core 2 beside the game (draw.cpp) */
#include "draw.h"
#define NAME "code and drawing"
#define FOLDER "sdmc:/kh2both/"
#define SCREEN GFX_BOTTOM
#define LINEAR_MB 40u
#else
#define NAME "the game's own code"
#define FOLDER "sdmc:/kh2gate5/"
#define SCREEN GFX_TOP
#define LINEAR_MB 4u
#endif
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
static u32* ticks; static std::vector<u32> hashes, places; static size_t hash_at = 0, place_at = 0; static u32 places_ok = 0, places_bad = 0, first_bad = 0; struct Cmp { long picture; u32 pages; std::string where; u32 other; }; static std::vector<Cmp> cmps;
#ifdef DRAW
static u32 ios[2]; static long begun = -1;
static void pace(long f)      /* in the two scenes a step (pictures f - 1 and f, as in results()) begins together with the drawing of a picture */
{
    int no = 0; for (auto& s : scenes) if (s.rule) {
        const int n = (s.to - s.from) / 2; if (f == s.from - 1) { begun = no; draw_begin(no, n); return; }
        if (f > s.from && f < s.to && (f - s.from) & 1) { draw_next((f - s.from) / 2, ms(ticks[f - 1] + ticks[f]), ms(ios[0] + ios[1])); return; }
        no++; }
}
#endif
void host_picture(long f)
{
#ifdef DRAW
    ios[f & 1] = io_now;
#endif
    static u64 t0 = 0; const u64 t = svcGetSystemTick(); if (t0 && f < last + 2) ticks[f] = (u32)(t - t0 - io_now); io_all += io_now; io_now = 0; g_picture = f;
    const u32 pl = *(u32*)(RAMAT + 0x341708); if (pl) { static u32 old[3]; const u32* v = (const u32*)(RAMAT + (pl & 0x1FFFFFF) + 0x70); if (memcmp(old, v, 12)) { memcpy(old, v, 12); const bool same = place_at + 4 <= places.size() && places[place_at] == (u32)f && !memcmp(&places[place_at + 1], v, 12); if (same) places_ok++; else if (!places_bad++) first_bad = f; place_at += 4; } }
    if (hash_at < hashes.size() && hashes[hash_at] == (u32)f) {
        static u32 h[8192]; page_hashes_c(h); Cmp c = {f, 0, "", 0}; char b[24]; for (u32 p = 0; p < 8192; p++) if (h[p] != hashes[hash_at + 1 + p]) { c.other += p != 0x38C && p != 0x395 && p != 0x396 && p != 0x39E;      /* there 0x2b6708 keeps arguments that nobody set: whatever the console had in its registers (GATES.md) */
            if (c.pages++ < 24) { snprintf(b, sizeof(b), " %lx", (unsigned long)p * 4096); c.where += b; } }
        cmps.push_back(c); hash_at += 8193; if (dumps) { snprintf(b, sizeof(b), "ram_%ld", f); if (FILE* d = fopen((std::string(FOLDER) + b).c_str(), "wb")) { fwrite((void*)RAMAT, 1, 0x2000000, d); fclose(d); } }
    }
#ifdef DRAW
    pace(f);
#endif
    t0 = svcGetSystemTick();
}
static void game_main(void*)
{
    asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000));      /* toward zero, tiny numbers are 0 */
    game_ctx(); game_run(last); both("the game came back\n"); host_end(false);
}
#ifdef DRAW
static float p95(std::vector<float> v, float q = .95f) { std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)(v.size() * q))]; }
static void line(const char* n, const std::vector<float>& v, const char* end = "") { double s = 0; for (float x : v) s += x; both(" %-8s%6.1f%6.1f%6.1f%6.1f%s\n", n, s / v.size(), p95(v), p95(v, .99f), p95(v, 1), end); }
static void results(void)      /* lines of at most 40 letters: the lower screen */
{
    float number = 0, ontime = 100; int no = 0, draws_bad = 0; const std::string ref = host_file("draws.bin"); const u16* want_draws = (const u16*)ref.data(); const int nref = ref.size() / 2;
    both("\nms (30 a second)  mean   95%%   99%% worst\n"); for (auto& s : scenes) if (s.rule) {
        const int n = (s.to - s.from) / 2; const Step* q = steps[no]; both("%s, %d enemies, %d steps\n", s.name, no ? 6 : 3, n); std::vector<float> g, c, u, m; int late = 0, filed = 0, latef = 0, worst = 0, slow = 0, notready = 0; double dr = 0, tr = 0;
        for (int k = 0; k < n; k++) { g.push_back(q[k].game); c.push_back(q[k].cpu); u.push_back(q[k].gpu); m.push_back(std::max(q[k].game, std::max(q[k].cpu, q[k].gpu))); dr += q[k].draws; tr += q[k].tris; if (!no && nref && q[k].draws != want_draws[k % nref]) draws_bad++;
            const int gap = k + 1 < n ? q[k + 1].gap : 2; const bool f = q[k].io > 0; filed += f; slow += m.back() > 2000 / 59.83f; const bool nr = q[k].ready > 3; notready += nr; if (gap > 2 || nr) { if (f) latef++; else late++; } worst = std::max(worst, gap); }
        line("game", g); line("drawing", c); line("chip", u); line("largest", m, " *"); const float ok = 100.0f * (n - filed - late) / (n - filed); both(" on time %.1f%%: %d late, %d over 33 ms\n", ok, late, slow); if (out) fprintf(out, " longest gap %.0f ms, pictures ready too late %d; steps with file reads %d, late %d; %.0f draw calls, %.0f triangles\n", worst * 1000 / 59.83f, notready, filed, latef, dr / n, tr / n);
        number = std::max(number, p95(m)); ontime = std::min(ontime, ok); no++; }
    const u32 want = places.size() / 4; u32 other = 0; for (auto& c : cmps) { other += c.other; if (out) fprintf(out, "Memory %ld: %lu parts differ, %lu not explained%s\n", c.picture, (unsigned long)c.pages, (unsigned long)c.other, c.where.c_str()); }
    int ns = 0; const u32 st = host_stacks(&ns); if (out) fprintf(out, "Files: %lu reads, %.1f MB, %.1f s; stacks %d, deepest %lu; graphics memory free %.1f MB\n", (unsigned long)io_n, io_bytes / 1048576.0, ms(io_all) / 1000, ns, (unsigned long)st, draw_free());
    const bool same = places_ok == want && !places_bad && !other && cmps.size() * 8193 == hashes.size() && !draws_bad && !draw_miscount; const float freemb = osGetMemRegionFree(MEMREGION_APPLICATION) / 1048576.0f + mallinfo().fordblks / 1048576.0f + draw_free();
    both("Free memory %.0f MB\nPlaces %lu of %lu, memory %lu, draws %d\n", freemb, (unsigned long)places_ok, (unsigned long)want, (unsigned long)other, draws_bad); if (places_bad) both("first other place in picture %lu\n", (unsigned long)first_bad);
    static const char* const V[] = {"GO", "GO for rooms, fights too tight", "REWORK", "TOO SLOW"}; int v = number <= 28 ? 0 : number <= 33.3f ? 1 : number <= 40 ? 2 : 3; if (ontime < 95 && v < 3) v++;
    if (!same) both("NOT VALID: not the same as on the PC\n"); else both("\n%.1f ms, %.1f%% on time\n%s\n", number, ontime, valid ? V[v] : "no verdict here, only on a 2DS");
    both("%s\n", same ? "Finished." : "Finished, not valid.");
    printf("Saving the times, up to a minute...\n"); if (FILE* f = fopen(FOLDER "steps.bin", "wb")) { std::vector<u16> b; no = 0; for (auto& s : scenes) if (s.rule) { for (int k = 0; k < (s.to - s.from) / 2; k++) { const Step& q = steps[no][k]; for (float x : {q.game, q.io, q.cpu, q.gpu}) b.push_back((u16)std::min(65535.0f, x * 100)); b.push_back(q.gap); b.push_back(q.draws); b.push_back(q.ready); } no++; } fwrite(b.data(), 2, b.size(), f); fclose(f); }
}
#else
static void results(void)
{
    both("\nTime of a step (1/30 s), without file reads, ms\n%-16s %5s %5s %5s %5s %5s\n", "", "steps", "mean", "95 %", "99 %", "worst"); float rule = 0;
    for (auto& s : scenes) { if (s.to > last) continue; std::vector<u32> v; for (long f = s.from; f + 1 < s.to; f += 2) v.push_back(ticks[f] + ticks[f + 1]); if (v.empty()) continue; std::sort(v.begin(), v.end()); double sum = 0; for (u32 x : v) sum += x; const float p95 = ms(v[v.size() * 95 / 100]); both("%-16s %5u %5.1f %5.1f %5.1f %5.1f%s\n", s.name, (unsigned)v.size(), ms((u64)(sum / v.size())), p95, ms(v[v.size() * 99 / 100]), ms(v.back()), s.rule ? " *" : ""); if (s.rule) rule = std::max(rule, p95); }
    int n = 0; const u32 st = host_stacks(&n); both("\nFiles: %lu reads, %.1f MB, %.1f s\nFree memory: %.1f MB; stacks: %d, deepest %lu bytes\n", (unsigned long)io_n, io_bytes / 1048576.0, ms(io_all) / 1000, osGetMemRegionFree(MEMREGION_APPLICATION) / 1048576.0 + mallinfo().fordblks / 1048576.0, n, (unsigned long)st);
    const u32 want = places.size() / 4; both("Roxas' places the same as on the PC: %lu of %lu\n", (unsigned long)places_ok, (unsigned long)want); if (places_bad) both("  first other place in picture %lu\n", (unsigned long)first_bad); u32 pages = 0; for (auto& c : cmps) { pages += c.pages; both("Memory %5ld: %lu parts differ, %lu not explained\n", c.picture, (unsigned long)c.pages, (unsigned long)c.other); if (c.pages && out) fprintf(out, " %s\n", c.where.c_str()); }
    const bool same = places_ok == want && !places_bad && cmps.size() * 8193 == hashes.size(); 
    if (!same) both("\nNOT VALID: the game did something else than on the PC\n"); else if (rule) both("\n95 %% of the steps in %.1f ms: %s\n", rule, !valid ? "no verdict here, only a 2DS can say" : rule <= 20 ? "GO" : rule <= 28 ? "go for the code alone" : rule <= 40 ? "rework" : "too slow");
    both("%s\n", same ? "Finished." : "Finished, not valid.");
    /* the time of every picture, in 1/100 ms. Last, because the card may need seconds for it */
    printf("Saving the times, up to a minute...\n"); std::vector<u16> v(last + 1); for (long i = 0; i <= last; i++) v[i] = (u16)std::min(65535.0f, ms(ticks[i]) * 100); if (FILE* f = fopen(FOLDER "pictures.bin", "wb")) { fwrite(v.data(), 2, v.size(), f); fclose(f); }
}
#endif
int main(void)
{
    LightLock_Init(&lock); gfxInitDefault(); consoleInit(SCREEN, NULL); mkdir("sdmc:/kh2gate5", 0777); mkdir("sdmc:/kh2both", 0777); remove(FOLDER "result_old.txt"); rename(FOLDER "result.txt", FOLDER "result_old.txt"); out = fopen(FOLDER "result.txt", "w"); both("KH2 Gate 5: " NAME "\nbuild " BUILD_ID "\n");
    bool n3 = false; APT_CheckNew3DS(&n3); u8 model = 0xFF; cfguInit(); CFGU_GetSystemModel(&model); cfguExit(); float lp[2]; for (int i = 0; i < 2; i++) { osSetSpeedupEnable(i); svcSleepThread(30000000); lp[i] = 1e9f; for (int k = 0; k < 4; k++) { const u64 t = svcGetSystemTick(); u32 n = 600000; asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(n) :: "cc"); lp[i] = std::min(lp[i], ms(svcGetSystemTick() - t)); } }
    s64 e = 0; const bool emu = R_SUCCEEDED(svcGetSystemInfo(&e, 0x20000, 0)) && e; const float clock = lp[0] / lp[1]; both("New: %s model %d, fast clock x%.2f%s\n", n3 ? "yes" : "NO", model, clock, emu ? ", emulator" : ""); valid = n3 && !emu && clock > 2.8f; if (!valid && !emu) both("NOT VALID as a result: needs a New 2DS/3DS at full speed\n");
    aptSetHomeAllowed(false); aptSetSleepAllowed(false); Thread th = NULL;
    /* the memory card starts empty, as on the PC */
    mkdir("sdmc:/kh2gate5/card", 0777); if (::DIR* d = opendir("sdmc:/kh2gate5/card")) { int n = 0; while (dirent* x = readdir(d)) n += x->d_name[0] != '.'; closedir(d); if (n) both("the test's own memory card is not empty\n"); }
    if (R_FAILED(romfsInit())) both("NOT VALID: no files in the app\n"); else if (!fixed(RAMAT - 0x8000, 0x2010000) || !fixed(CTXAT, 0x10000)) both("NOT VALID: no memory for the game's 32 MB\n");
    else {
        memset((void*)RAMAT, 0, 0x2000000); disc_open(); last = atol(host_file("last.txt").c_str()); ticks = (u32*)calloc(last + 4, 4); std::string s = host_file("hash.bin"); hashes.assign((u32*)s.data(), (u32*)(s.data() + s.size())); s = host_file("places.bin"); places.assign((u32*)s.data(), (u32*)(s.data() + s.size())); if (FILE* d = fopen(FOLDER "dump.txt", "r")) { dumps = true; fclose(d); }
        both("The game runs by itself now.\nPlease press nothing and leave the\nlid open until \"Press START to exit\"\nappears.\n\n"); 
#ifdef DRAW
        bool ok = draw_start(emu); for (int i = 0; ok && !draw_state && i < 600; i++) svcSleepThread(100000000); ok = ok && draw_state == 1; if (!ok) both(draw_chip() ? "STOPPED: the graphics chip hangs.\n" : "NOT VALID: the drawing did not start\n"); else
#endif
        th = threadCreate(game_main, NULL, 512 << 10, 0x31, 0, false); if (!th) both("NOT VALID: no thread\n");
    }
    const u64 t0 = svcGetSystemTick(); u64 shown = 0, moved = t0; long seen = -1; bool told = false; while (aptMainLoop()) {
        hidScanInput(); if ((g_done || !th || told) && hidKeysDown() & KEY_START) break; const u64 now = svcGetSystemTick(); if (g_picture != seen) { seen = g_picture; moved = now; }
#ifdef DRAW
        if (th && !g_done && !told && draw_chip() && now - moved > (u64)(CPU_TICKS_PER_MSEC * 8000.0)) { told = true; both("\nSTOPPED: the graphics chip hangs,\nin picture %ld.\nTake a photo, then hold POWER.\n", seen); }
#endif
        bool quiet = false;
#ifdef DRAW
        for (auto& s : scenes) if (s.rule && seen >= s.from - 1 && seen < s.to) quiet = true;      /* nothing on the screen while it counts */
#endif
        if (th && !g_done && !quiet && now - shown > (u64)(CPU_TICKS_PER_MSEC * 2000)) { shown = now; LightLock_Lock(&lock); printf("\x1b[2K\rpicture %ld of %ld, %lu s", seen, last, (unsigned long)(ms(now - t0) / 1000)); fflush(stdout); LightLock_Unlock(&lock); }
        if (g_done == 1) { g_done = 3; both("\nThe run took %lu s.\n", (unsigned long)(ms(now - t0) / 1000)); results(); if (out) { fclose(out); out = NULL; } printf("\nPress START to exit\n"); }
        else if (g_done == 2) { g_done = 3; both("\nSTOPPED in picture %ld.\n", seen); if (out) { fclose(out); out = NULL; } printf("Press START to exit\n"); }
        else if (th && !g_done && !told && now - moved > (u64)(CPU_TICKS_PER_MSEC * 60000.0)) { told = true; both("\nSTOPPED: nothing for a minute, in picture %ld.\nPress START to exit\n", seen); }
        svcSleepThread(100000000);
    }
    if (out) fclose(out); gfxExit(); _exit(0);
}
