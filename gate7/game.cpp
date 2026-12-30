/* Kingdom Hearts II Final Mix on the New 3DS/2DS: the game's own code on core 0, its drawing on core 2 (stage.cpp). From gate6/walk/walk.cpp. The disc (disc.0, disc.1) and the converted models (models.idx, models.bin) are on the SD card in the folder kh2; gate7/pack.py and gate7/card.sh make them from the owner's own disc file.
 * The game's clock is the one of the PC version and every input is written down (play.bin), so the PC can play the same again */
#include <3ds.h>
#include <new>
#include <exception>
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
#include "../gate6/window.h"
#include "audio.h"
#include "snd.h"
#include "movie.h"
#include "../gate4/lang.h"
extern uint32_t gm_latin;
#define SCREEN GFX_BOTTOM
#define LINEAR_MB 88u
#define RAMAT 0x0A000000u
#define CTXAT 0x09F00000u
u32 __ctru_heap_size = 28u << 20, __ctru_linear_heap_size = LINEAR_MB << 20;      /* 0x08000000 to 0x09C00000; then the game's registers and its 32 MB at fixed places */
static bool fixed(u32 at, u32 size) { u32 a = 0; return R_SUCCEEDED(svcControlMemory(&a, at, 0, size, MEMOP_ALLOC, (MemPerm)(MEMPERM_READ | MEMPERM_WRITE))) && a == at; }
void game_run(long); extern bool os_idle; float os_phase(void); extern std::vector<u16> disc_log, disc_plan; extern long frames; u32 host_stacks(int*); void game_ctx(void); void page_hashes_c(u32*);
extern bool card_beside; extern float card_took, card_longest; void card_rest(void); bool card_works(void); void card_door(bool in); extern const char* card_folder;      /* gate4/card.cpp */
static FILE* out; static LightLock lock; std::string host_snd(const char* n) { std::string s; if (FILE* f = fopen((std::string("romfs:/") + n).c_str(), "rb")) { static char b[4096]; size_t k; while ((k = fread(b, 1, sizeof(b), f)) > 0) s.append(b, k); fclose(f); } return s; } static volatile long g_picture = 0; static volatile int g_done = 0; static bool valid = false, emu = false;
namespace panel { static volatile bool on = false; }      /* the lower screen shows its pages: then the text goes only into the file */
static void both(const char* f, ...) { LightLock_Lock(&lock); va_list a; if (!panel::on) { va_start(a, f); vprintf(f, a); va_end(a); } if (out) { va_start(a, f); vfprintf(out, f, a); va_end(a); fflush(out); } LightLock_Unlock(&lock); }
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }
void host_out(const char* l) { both("%s\n", l); }
static volatile bool hold = false, parked = false, leaving = false;      /* HOME button and the end, see hold_all */
[[noreturn]] static void stand(void) { for (;;) { if (leaving) threadExit(0); svcSleepThread(20000000); } }
[[noreturn]] void host_end(bool good) { g_done = good ? 1 : 2; stand(); }
u8* host_stack(u32 n) { u8* p = (u8*)memalign(64, n); if (!p) { both("no memory for a stack\n"); host_end(false); } return p; }
std::string host_file(const char* n) { std::string s; const bool test = !strcmp(n, "keys.txt") || !strcmp(n, "warp.txt"); if (test && !emu) return s; FILE* f = fopen((std::string(test ? FOLDER : "romfs:/") + n).c_str(), "rb"); if (!f && test) return s; if (!f) { both("missing: %s\n", n); host_end(false); } fseek(f, 0, SEEK_END); s.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(&s[0], 1, s.size(), f) != s.size()) { both("cannot read %s\n", n); host_end(false); } fclose(f); return s; }
/* the disc, as two files, because the SD card allows no file of 4 GB: disc.0 up to the file KH2.IMG, disc.1 = KH2.IMG */
static Handle disc[2]; static u64 disc_split = 0; static u64 io_now = 0, io_all = 0, io_busy = 0; static u32 io_bytes = 0, io_n = 0;      /* ticks: the game waited for the card in this picture, altogether; the reader worked */
static std::vector<std::array<u32, 2>> holes;      /* the movies are not in disc.0 (disc.idx: first sector, sectors) */
static bool disc_open(void)
{
    for (int i = 0; i < 2; i++) { char n[32]; snprintf(n, sizeof(n), "/kh2/disc.%d", i); if (R_FAILED(FSUSER_OpenFileDirectly(&disc[i], ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, n), FS_OPEN_READ, 0))) { both("MISSING ON THE SD CARD: kh2/disc.%d\n", i); return false; } }
    if (FILE* f = fopen(FOLDER "disc.idx", "rb")) { u32 h[3]; bool ok = fread(h, 4, 3, f) == 3 && h[0] == 0x3130444B && h[2] < 100; if (ok) { holes.resize(h[2]); ok = fread(holes.data(), 8, h[2], f) == h[2]; disc_split = h[1] * 2048ull; } fclose(f); if (ok) return true; both("kh2/disc.idx is broken\n"); return false; }
    return R_SUCCEEDED(FSFILE_GetSize(disc[0], &disc_split));
}
static Handle lang_file = 0;      /* kh2/german.bin, if German is chosen (gate4/lang.h, made by gate8/german.py) */
static bool disc_direct(u32 lsn, u32 off, u32 n, u8* to)
{
    if (!n) return true; u64 at = (u64)lsn * 2048 + off; bool ok = true; io_bytes += n; io_n++;
    while (n && ok) { u32 got = 0; bool other = false; u64 there = 0; const u32 one = (u32)lang.part(at, n, other, there); if (other) { ok = R_SUCCEEDED(FSFILE_Read(lang_file, &got, there, to, one)) && got == one; at += one; to += one; n -= one; continue; }
        const int i = at >= disc_split; u32 k = i ? one : (u32)std::min<u64>(one, disc_split - at); u64 place = i ? at - disc_split : at; bool gone = false; if (!i) for (auto& h : holes) { const u64 a = h[0] * 2048ull, b = a + h[1] * 2048ull; if (at >= b) place -= b - a; else { if (at >= a) gone = true, k = (u32)std::min<u64>(k, b - at); else k = (u32)std::min<u64>(k, a - at); break; } }
        if (gone) memset(to, 0, k); else ok = R_SUCCEEDED(FSFILE_Read(disc[i], &got, place, to, k)) && got == k; at += k; to += k; n -= k; }
    return ok;
}
bool host_disc(u32 lsn, u32 off, u32 n, u8* to) { const u64 t = svcGetSystemTick(); const bool ok = disc_direct(lsn, off, n, to); io_now += svcGetSystemTick() - t; return ok; }      /* the game waits for it: only while it starts */
/* ---- the reader: a thread that does nothing but wait for the SD card, so that the game, its music and its pictures go on. One read of the disc at a time (the PS2's drive cannot do more either), with the models of that file, and the next pictures of a movie */
struct DiscLine { u32 picture, lsn; u16 sectors, ms, still, late; }; static std::vector<DiscLine> disc_lines;      /* for later: which read took how long, and how long the game stood still for it */
static struct { u32 lsn, n; u8* to; volatile bool want; bool ok; float took; } job; static LightEvent io_go, io_done; static u8* io_small; static bool io_wait = false; enum { SMALL = 65536, PAGE = 4096 };
static bool disc_direct(u32 lsn, u32 off, u32 n, u8* to);
/* The system lends whole pages to the card's driver. What lies beside the target in the same page belongs to the game, which goes on writing: so only whole pages are read directly, the rest over a place of its own */
static u32 edge(const u8* to, u32 n) { return std::min<u32>(n, -(u32)to & (PAGE - 1)); }
static bool disc_job(void) { if (job.n * 2048 <= SMALL) return disc_direct(job.lsn, 0, job.n * 2048, io_small); const u32 n = job.n * 2048, a = edge(job.to, n), z = (n - a) & (PAGE - 1); return disc_direct(job.lsn, a, n - a - z, job.to + a) && (!a || disc_direct(job.lsn, 0, a, io_small)) && (!z || disc_direct(job.lsn, n - z, z, io_small + PAGE)); }
/* movies: two blocks of eight pictures in turn; while one is shown the other one is read */
static Handle film; enum { BLOCK = 33792 * 8 }; static struct Reel { u8* b; u64 at; u32 got; volatile bool want; LightEvent done; } reel[2]; static u64 film_size = 0;
static void reel_order(int k, u64 at) { reel[k].at = at; reel[k].got = 0; LightEvent_Clear(&reel[k].done); reel[k].want = true; LightEvent_Signal(&io_go); }
static Thread io_th = NULL; static volatile bool io_leave = false;
static void reader(void*)
{
    for (;;)
    {
        if (io_leave) return;
        if (job.want) { const u64 t = svcGetSystemTick(); job.want = false; job.ok = disc_job(); room_fetch(lang.home(job.lsn)); const u64 d = svcGetSystemTick() - t; job.took = ms(d); io_busy += d; LightEvent_Signal(&io_done); continue; }
        bool any = false; for (int first = reel[1].want && reel[1].at < reel[0].at, i = 0; i < 2 && !any; i++) { Reel& r = reel[i ^ first]; if (!r.want) continue; any = true; const u64 t = svcGetSystemTick(); r.want = false; u32 got = 0; if (r.at < film_size) FSFILE_Read(film, &got, r.at, r.b, (u32)std::min<u64>(BLOCK, film_size - r.at)); r.got = got; io_busy += svcGetSystemTick() - t; LightEvent_Signal(&r.done); }
        if (!any) LightEvent_Wait(&io_go);
    }
}
static bool film_read(u64 at, u8* to, u32 n)
{
    const u64 t = svcGetSystemTick(); int k = -1; for (int i = 0; i < 2; i++) if (at >= reel[i].at && at + n <= reel[i].at + BLOCK) k = i; if (k < 0) { for (Reel& r : reel) LightEvent_Wait(&r.done); k = 0; reel_order(0, at); reel_order(1, at + BLOCK); }
    Reel& r = reel[k]; LightEvent_Wait(&r.done); const bool ok = at + n <= r.at + r.got; if (ok) memcpy(to, r.b + (at - r.at), n); if (reel[k ^ 1].at != r.at + BLOCK) { LightEvent_Wait(&reel[k ^ 1].done); reel_order(k ^ 1, r.at + BLOCK); } io_now += svcGetSystemTick() - t; return ok;
}
static bool reader_start(bool blocking)      /* blocking: the game waits for every read, so that every run is the same (tests) */
{
    io_wait = blocking; io_small = (u8*)memalign(PAGE, SMALL); LightEvent_Init(&io_go, RESET_ONESHOT); LightEvent_Init(&io_done, RESET_STICKY); for (Reel& r : reel) { r.b = (u8*)memalign(PAGE, BLOCK); r.at = ~0ull - BLOCK * 4; LightEvent_Init(&r.done, RESET_STICKY); LightEvent_Signal(&r.done); if (!r.b) return false; } disc_lines.reserve(2048);
    return io_small && (io_th = threadCreate(reader, NULL, 32 << 10, 0x2C, 0, false)) != NULL;
}
static bool reader_stop(void) { if (!io_th) return true; io_leave = true; LightEvent_Signal(&io_go); if (R_FAILED(threadJoin(io_th, 10000000000ull))) return false; threadFree(io_th); io_th = NULL; return true; }
static u64 picture_began = 0;      /* on the real clock */
void host_disc_start(u32 lsn, u32 n, u8* to) { LightEvent_Clear(&io_done); job.lsn = lsn; job.n = n; job.to = to; job.want = true; LightEvent_Signal(&io_go); if (disc_lines.size() < 2048) disc_lines.push_back({(u32)frames, lsn, (u16)n, 0, 0, 0}); }
bool host_disc_ready(void)      /* asked by the game's clock, every quarter of a picture. While the game only waits itself, its clock must not run ahead of the real one: wait here until the real clock is as far */
{
    if (io_wait || LightEvent_TryWait(&io_done)) return true; if (!os_idle) return false; const s64 left = (s64)(os_phase() * (CPU_TICKS_PER_MSEC * 16.7)) - (s64)(svcGetSystemTick() - picture_began); if (left <= 0) return false;
    const u64 t = svcGetSystemTick(); const bool there = LightEvent_WaitTimeout(&io_done, (s64)(left * 1e6 / CPU_TICKS_PER_MSEC)) == 0; io_now += svcGetSystemTick() - t; return there;
}
bool host_disc_finish(void)
{
    const u64 t = svcGetSystemTick(); LightEvent_Wait(&io_done); room_deliver(); const u32 n = job.n * 2048; if (job.ok) { if (n <= SMALL) memcpy(job.to, io_small, n); else { const u32 a = edge(job.to, n), z = (n - a) & (PAGE - 1); memcpy(job.to, io_small, a); memcpy(job.to + n - z, io_small + PAGE, z); } }
    const u64 d = svcGetSystemTick() - t; io_now += d; if (!disc_lines.empty()) { DiscLine& l = disc_lines.back(); l.ms = (u16)std::min(65535.f, job.took); l.still = (u16)ms(d); l.late = disc_log.empty() ? 0 : disc_log.back(); } return job.ok;
}
static void film_open(void) { if (movie_list(FOLDER "movies.idx") && R_SUCCEEDED(FSUSER_OpenFileDirectly(&film, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, "/kh2/movies.bin"), FS_OPEN_READ, 0))) { FSFILE_GetSize(film, &film_size); movie_get = film_read, movie_show = room_movie; } else both("no movies on the SD card (kh2/movies.*)\n"); }
struct Pad { u16 buttons; u8 rx, ry, lx, ly; }; extern void (*pad_hook)(Pad&); extern long frames;      /* gate4/os.h */
struct Rec { u32 frame; u16 buttons; u8 rx, ry, lx, ly; u16 zero; };
/* ---- the controller. Small steps of the sticks are dropped, so that the recording stays small: 5 bits for each direction of the circle pad, 3 for the camera */
struct Input { u32 frame; u16 buttons, sticks; }; static std::vector<Input> inputs; static bool inputs_full = false; static LightLock padlock; static volatile bool quit = false, live = false, lid = false; static volatile u32 window = 0; static u64 pad_ticks = 0;
/* the game's thread, between two of its pictures: stand still while the home menu is there. The time counts as waiting for the card, not as work */
static void park(void) { if (!hold) return; const u64 t = svcGetSystemTick(); parked = true; while (hold) { if (leaving) threadExit(0); svcSleepThread(10000000); } const u64 d = svcGetSystemTick() - t; io_now += d; io_all -= d; parked = false; }
static u16 pack(int lx, int ly, int rx, int ry) { return (lx + 15) | (ly + 15) << 5 | (rx + 3) << 10 | (ry + 3) << 13; }
static u8 stick(int k, int n) { return k == n ? 255 : k == -n ? 0 : 128 + k * 127 / n; }
static void unpack(const Input& i, Pad& p) { p.buttons = i.buttons; p.lx = stick((i.sticks & 31) - 15, 15); p.ly = stick(15 - (i.sticks >> 5 & 31), 15); p.rx = stick((i.sticks >> 10 & 7) - 3, 3); p.ry = stick(3 - (i.sticks >> 13 & 7), 3); }
static int level(int v, int full, int n) { return std::clamp((int)lroundf((float)v * n / full), -n, n); }
static u16 buttons(u32 k)
{
    static const struct { u32 key; u16 b; } T[] = {{KEY_A, 0x2000}, {KEY_B, 0x4000}, {KEY_X, 0x1000}, {KEY_Y, 0x8000}, {KEY_L, 0x0400}, {KEY_R, 0x0800}, {KEY_ZL, 0x0100}, {KEY_ZR, 0x0200}, {KEY_DUP, 0x0010}, {KEY_DRIGHT, 0x0020}, {KEY_DDOWN, 0x0040}, {KEY_DLEFT, 0x0080}, {KEY_START, 0x0008}, {KEY_SELECT, 0x0001}};
    u16 b = 0; for (auto& t : T) if (k & t.key) b |= t.b; if ((b & 9) == 9) b &= ~9; if ((b & 0x201) == 0x201) b = (b & ~0x201) | 4; if ((b & 0x101) == 0x101) b = (b & ~0x101) | 2; return b;      /* the PS2's R3 and L3 (pressing a stick, the 3DS has none): ZR or ZL together with SELECT. START and SELECT together are for the app, not for the game */
}
static std::vector<Rec> test; static size_t test_at = 0; static long test_end = 0, test_sixty = 0;      /* emulator only: a recorded walk instead of the controller, sdmc:/kh2walk/test.bin; it ends at the picture in test_end.txt */
static bool sixty_used = false; static u64 spent = 0; static u32 ticks_n = 0;      /* time for the lower screen */
#include "panel.h"
 static u64 game_busy = 0, sixty_busy = 0, sixty_wait = 0; static u32 sixty_steps = 0;
static void steer(Pad& p)      /* the game's thread, once a picture of the game's clock */
{
    while (lid && !quit) { park(); svcSleepThread(50000000); } park();      /* closed: the game waits */
    if (frames < RULE_FROM) return; live = true; if (test_sixty && frames >= test_sixty) rate_sixty = true;
    if (rate_sixty) sixty_used = true;
    if (frames % 16 == 0) window = window_text((const u8*)RAMAT);
    if (!test.empty()) { while (test_at + 1 < test.size() && (long)test[test_at + 1].frame <= frames) test_at++; const Rec& r = test[test_at]; if ((long)r.frame <= frames) p = {r.buttons, r.rx, r.ry, r.lx, r.ly}; static u16 pressed = 0; if (frames % 2 == 0) pressed = panel::push(); p.buttons |= pressed; if (test_end && frames >= test_end) quit = true; return; }
    static Input now = {0, 0, pack(0, 0, 0, 0)}; if (frames % 2 == 0) {
        const u64 t = svcGetSystemTick(); LightLock_Lock(&padlock); hidScanInput(); const u32 k = hidKeysHeld(); circlePosition c, s = {0, 0}; hidCircleRead(&c); hidCstickRead(&s); LightLock_Unlock(&padlock); pad_ticks += svcGetSystemTick() - t;
        static int held = 0; held = k & KEY_START && k & KEY_SELECT ? held + 2 : 0; if (held >= 60 || (test_end && frames >= test_end)) quit = true;      /* one second */
        if (c.dx * c.dx + c.dy * c.dy < 25 * 25) c.dx = c.dy = 0; if (s.dx * s.dx + s.dy * s.dy < 30 * 30) s.dx = s.dy = 0;
        const Input i = {(u32)frames, (u16)(buttons(k) | panel::push()), pack(level(c.dx, 140, 15), level(c.dy, 140, 15), -level(s.dx, 120, 3), level(s.dy, 120, 3))};      /* the camera left and right mirrored: the owner wants it that way (2026-12-30) */
        if (inputs.empty() || i.buttons != now.buttons || i.sticks != now.sticks) { if (inputs.size() < inputs.capacity()) inputs.push_back(i); else inputs_full = true; now = i; }
    }
    unpack(now, p);
}
/* ---- every 1/60 s of the game's clock */
static u16 *ticks, *copying; static u8* ios; enum { TICKS = STEPS * 2 + 400 }; static u32 last_hash[8192]; static long end_picture = 0;
void host_picture(long f)
{
    park();
    static u64 t0 = 0; const u64 t = svcGetSystemTick(); const long i = f - SHOW_FROM; if (t0 && i >= 0 && i < TICKS) ticks[i] = (u16)std::min(65535.f, ms(t - t0 - io_now - room_waited) * 100), copying[i] = (u16)std::min(65535.f, ms(room_copying) * 100), ios[i] = io_now != 0; if (t0) { if (rate_sixty) sixty_busy += t - t0 - io_now - room_waited, sixty_wait += room_waited, sixty_steps++; const float g = ms(t - t0 - io_now - room_waited); if (g > 0) game_busy += (u64)(g * CPU_TICKS_PER_MSEC); } io_all += io_now; picture_began = t; { const float g = t0 ? ms(t - t0 - io_now - room_waited) : 0; if (g > 0) __atomic_add_fetch(&room_game, (u32)(g * 100), __ATOMIC_RELAXED); __atomic_add_fetch(&room_blocked, (u32)(ms(io_now) + .5f), __ATOMIC_RELAXED); } io_now = 0; room_waited = 0; room_copying = 0; g_picture = f;
    if (emu && f % 100 == 0) { static FILE* h = fopen(FOLDER "heap.txt", "w"); static u64 w0 = 0, g0 = 0, b0 = 0, i0 = 0, v0 = 0, v1 = 0, a0 = 0; static u32 k0 = 0, k1 = 0; extern u64 spu_t[4]; extern u32 spu_k[2]; const u64 w1 = svcGetSystemTick(); if (h) { fprintf(h, "%ld heap %.2f MB used, arena %.2f (%s), graphics free %.1f, models %lu, thrown out %lu; ms for each picture: %.1f, game %.1f, core 2 %.1f, disc %.1f; sound: step %.4f, silent %lu, skipped %lu, moved %lu, held %lu, voices %.1f, for a second: voices %.0f ms, rest %.0f ms, all %.0f ms\n", f, mallinfo().uordblks / 1048576.0, mallinfo().arena / 1048576.0, room_sizes(), room_free(), (unsigned long)room_models, (unsigned long)room_evicted, ms(w1 - w0) / 100, ms(game_busy - g0) / 100, ms(room_busy - b0) / 100, ms(io_all - i0) / 100, snd_ratio, (unsigned long)snd_starved, (unsigned long)snd_skipped, (unsigned long)snd_spliced, (unsigned long)snd_held, (double)(spu_k[1] - k1) / std::max<u32>(1, spu_k[0] - k0), ms(spu_t[0] - v0) * 48000 / std::max<u32>(1, spu_k[0] - k0), ms(spu_t[1] - v1) * 48000 / std::max<u32>(1, spu_k[0] - k0), ms(audio_busy - a0) * 48000 / std::max<u32>(1, spu_k[0] - k0)); k0 = spu_k[0]; k1 = spu_k[1]; v0 = spu_t[0]; v1 = spu_t[1]; a0 = audio_busy; w0 = w1; g0 = game_busy; b0 = room_busy; i0 = io_all; fflush(h); } }
    if (quit) { card_rest(); end_picture = f; page_hashes_c(last_hash); if (emu) if (FILE* d = fopen(FOLDER "ram_end.bin", "wb")) { fwrite((void*)RAMAT, 1, 0x2000000, d); fclose(d); } room_end(); host_end(true); }
    t0 = svcGetSystemTick();
}
/* the program ends itself (no memory, a broken container): say so, keep the thread, so the main thread can save and show it */
static void dead(const char* why) { static volatile bool once = false; if (!once) { once = true; panel::off(); both("\n%s, picture %ld\nheap %.1f of %.0f MB used, graphics %.1f MB free\n", why, (long)g_picture, mallinfo().uordblks / 1048576.0, __ctru_heap_size / 1048576.0, room_free()); g_done = 2; } stand(); }
static void no_memory(size_t n, void* from) { static char s[80]; snprintf(s, sizeof(s), "OUT OF MEMORY: %u KB\nfor %lx", (unsigned)(n >> 10), (unsigned long)from); dead(s); } static void ended(void) { dead("THE PROGRAM ENDED ITSELF"); }
static void game_main(void*)
{
    asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000));      /* toward zero, tiny numbers are 0 */
    game_ctx(); pad_hook = steer; game_run(0x7FFFFFF0); both("the game came back\n"); host_end(false);
}
extern std::vector<u32> sun_log, rate_log, rate_plan;      /* gate4/hw.cpp, gate4/lib.cpp */
static float p95(std::vector<float> v, float q = .95f) { std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)(v.size() * q))]; }
static void line(const char* n, const std::vector<float>& v, const char* end = "") { double s = 0; for (float x : v) s += x; both(" %-9s%6.1f%6.1f%6.1f%6.1f%s\n", n, s / v.size(), p95(v), p95(v, .99f), p95(v, 1), end); }
static double sixty_s = 0, sixty_n = 0, sixty_f = 0;      /* time with 60 a second switched on: seconds, pictures shown, pictures of the game's clock */
/* Everything about a session in one file, for the PC (build/x_rec.py): the inputs, the rhythm, the reads, the time of every step. New space on the owner's card takes seconds for every 32 KB, so the file lies there from the start (gate7/card.sh, 4 MB) and is written over; without it only the short parts are written */
static void save_session(void)
{
    FILE* f = fopen(FOLDER "session.bin", "r+b"); const bool room = f; if (!f) f = fopen(FOLDER "session.bin", "wb"); if (!f) return; const u32 head[2] = {0x3245534B, 0}; fwrite(head, 4, 2, f);
    auto put = [&](u32 id, const void* p, u32 n) { const u32 h[2] = {id, n}, z = 0; fwrite(h, 4, 2, f); fwrite(p, 1, n, f); if (n & 3) fwrite(&z, 1, 4 - (n & 3), f); };
    const u32 k[8] = {(u32)end_picture, room_steps, room_chain, (u32)inputs_full, took_n, std::min<u32>(took_n, room ? TOOK : 3000), (u32)frames, 0}; put(1, k, sizeof(k)); put(2, inputs.data(), inputs.size() * sizeof(Input)); put(3, room_checks.data(), room_checks.size() * sizeof(Check)); put(4, sun_log.data(), sun_log.size() * 4); put(5, rate_log.data(), rate_log.size() * 4); put(6, disc_log.data(), disc_log.size() * 2); put(7, disc_lines.data(), disc_lines.size() * sizeof(DiscLine)); put(8, BUILD_ID, sizeof(BUILD_ID));
    if (took) { const u32 n = k[5], a = (took_n - n) % TOOK, n1 = std::min<u32>(n, TOOK - a), h[2] = {9, n * (u32)sizeof(Took)}; fwrite(h, 4, 2, f); fwrite(took + a, sizeof(Took), n1, f); fwrite(took, sizeof(Took), n - n1, f); } put(0, NULL, 0); fclose(f);
}
static void save_walk(void)      /* also after a stop: the PC plays the same walk again and finds the place */
{
    save_session(); if (!emu) return;
    printf("Saving your walk, up to a minute...\n"); if (FILE* f = fopen(FOLDER "play.bin", "wb")) { std::vector<u32> b = {0x4B4C4157, 2, (u32)end_picture, (u32)inputs.size(), (u32)room_checks.size(), room_steps, room_chain, (u32)inputs_full}; b.insert(b.end(), (u32*)inputs.data(), (u32*)(inputs.data() + inputs.size())); b.insert(b.end(), (u32*)room_checks.data(), (u32*)(room_checks.data() + room_checks.size())); if (end_picture) b.insert(b.end(), last_hash, last_hash + 8192); fwrite(b.data(), 4, b.size(), f); fclose(f); }
    if (FILE* f = fopen(FOLDER "rates.bin", "wb")) { fwrite(rate_log.data(), 4, rate_log.size(), f); fclose(f); }      /* one or two refreshes for each step: without it a session with 60 cannot be played again */
    if (FILE* f = fopen(FOLDER "sun.bin", "wb")) { fwrite(sun_log.data(), 4, sun_log.size(), f); fclose(f); }      /* the answers about the sun came from the picture: the PC needs them */
}
static void results(float seconds)      /* lines of at most 40 letters: the lower screen */
{
    std::vector<float> g, l, d, c, u, m, f2, cp; int late = 0, filed = 0, slow = 0, n = 0, worst = 0; double dr = 0, tr = 0; u32 most = 0; float wf = 0, wl = 0; u32 wfp = 0, wlp = 0;
    for (size_t i = 0; i + 1 < shown.size(); i++) { const Shown& s = shown[i]; const long k = (long)s.picture - SHOW_FROM; if (s.sixty || s.picture < RULE_FROM || k + 2 >= TICKS || shown[i + 1].picture != s.picture + 2) continue; const float gm = (ticks[k + 1] + ticks[k + 2]) / 100.f; const bool io = ios[k + 1] || ios[k + 2]; n++; g.push_back(gm); l.push_back(s.list); d.push_back(s.build); f2.push_back(s.flat); if (s.flat > wf) wf = s.flat, wfp = s.picture; if (m.empty() || std::max(gm, std::max(s.list + s.build + s.flat, s.gpu)) > wl) wl = std::max(gm, std::max(s.list + s.build + s.flat, s.gpu)), wlp = s.picture; cp.push_back((copying[k + 1] + copying[k + 2]) / 100.f); c.push_back(s.list + s.build + s.flat); u.push_back(s.gpu); m.push_back(std::max(gm, std::max(c.back(), s.gpu))); dr += s.draws; tr += s.tris; most = std::max<u32>(most, s.draws); filed += io; slow += m.back() > 2000 / 59.83f; const int gap = shown[i + 1].gap; if (!io) late += gap > 2; worst = std::max(worst, gap); }
    float number = 0, ontime = 0; if (n > 10) { number = p95(m); ontime = 100.0f * (n - filed - late) / std::max(1, n - filed); both("\nms (30 a second)  mean   95%%   99%% worst\n"); line("game", g); line("lists", l); line("commands", d); line("windows", f2); line("all three", c); line("chip", u); line("largest", m, " *"); both("%d steps, %.0f draws, %.0f triangles\non time %.1f%%: %d late, %d over 33 ms\n", n, dr / n, tr / n, ontime, late, slow); if (out) { double a = 0; for (float x : cp) a += x; fprintf(out, "copying what the game sends (inside its own time): %.2f ms, 95 %% %.2f, worst %.2f\n", a / cp.size(), p95(cp), p95(cp, 1)); } if (out) fprintf(out, "slowest windows in picture %lu, slowest of all in picture %lu; longest gap %.0f ms; steps with file reads %d; most draws %lu\n", (unsigned long)wfp, (unsigned long)wlp, worst * 1000 / 59.83f, filed, (unsigned long)most); }
    if (out) fprintf(out, "Saving: %.0f ms beside the game, the longest work %.0f ms\n", card_took, card_longest); int ns = 0; const u32 st = host_stacks(&ns); if (out) fprintf(out, "Files: %lu reads, %.1f MB; the card worked %.1f s, the game stood still for %.1f s; stacks %d, deepest %lu; models %lu, %lu KB; graphics memory free %.1f MB\nInputs %u; reading the controller %.3f ms each; effect lists %lu\n", (unsigned long)io_n, io_bytes / 1048576.0, ms(io_busy) / 1000, ms(io_all) / 1000, ns, (unsigned long)st, (unsigned long)room_models, (unsigned long)room_kb, room_free(), (unsigned)inputs.size(), ms(pad_ticks) / std::max<u32>(1, room_steps), (unsigned long)room_lists); if (out) { static char b[1600]; room_report(b, sizeof(b)); fputs(b, out); fprintf(out, "Heap: %.1f MB free of %.0f\n", (__ctru_heap_size - mallinfo().uordblks) / 1048576.0, __ctru_heap_size / 1048576.0); }
    const float freemb = osGetMemRegionFree(MEMREGION_APPLICATION) / 1048576.0f + mallinfo().fordblks / 1048576.0f + room_free();
    both("Free memory %.0f MB. Steps drawn: %lu\nwith something the app cannot draw: %lu\n", freemb, (unsigned long)room_steps, (unsigned long)room_missing); extern u32 greyed, coloured; both("models: %lu fetched, %lu thrown out,\ngrey %lu, back %lu, %lu failed, %.1f s\n", (unsigned long)room_fetched, (unsigned long)room_evicted, (unsigned long)greyed, (unsigned long)coloured, (unsigned long)room_failed, ms(room_fetching) / 1000); if (out && try_text[0]) fputs(try_text, out); both("windows sharper than the scene: %lu pictures\n", (unsigned long)room_huds()); both("between two steps: %lu shown, %lu late,\nno time %lu, cut %lu, menu %lu, copies %lu\n", (unsigned long)mid_drawn, (unsigned long)mid_late, (unsigned long)mid_no[0], (unsigned long)mid_no[1], (unsigned long)mid_no[2], (unsigned long)mid_no[3]); both("lower screen: %.2f ms, 30 times a second\n", ms(spent) / std::max<u32>(1, ticks_n)); if (out) { fprintf(out, "sizes of the picture (800 720 640 560 480 400 320 288 256 224 lines): "); for (int i = 0; i < 10; i++) fprintf(out, "%lu ", (unsigned long)cut_steps[i]); fprintf(out, "\n"); } both("movies: %lu pictures, %lu not read\n", (unsigned long)movie_shown, (unsigned long)movie_bad); both("parts of the sound made on core 1: %lu, on core 2: %lu, moves %lu\nsound: %s, core 1 to %lu %%, %.2f ms for %.1f ms,\nsilent %lu, skipped %lu, lost %lu\nmoved %lu, held %lu, turned down %lu, gaps %lu\n", (unsigned long)audio_at[1], (unsigned long)audio_at[2], (unsigned long)audio_moves, audio_way, (unsigned long)audio_limit, ms(audio_busy) / std::max<u32>(1, audio_parts), 256 / 32.728, (unsigned long)snd_starved, (unsigned long)snd_skipped, (unsigned long)snd_lost, (unsigned long)snd_spliced, (unsigned long)snd_held, (unsigned long)snd_turned, (unsigned long)audio_gaps);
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
static bool fps_again = false;
static void fps(void)
{
    static u64 t0 = 0, g0 = 0, b0 = 0; static u32 n0 = 0; static long f0 = 0; const u64 t = svcGetSystemTick(); if (t0 && t - t0 < (u64)(CPU_TICKS_PER_MSEC * 1000)) return; const u32 n = room_drawn; const long f = g_picture; const u64 g = game_busy, b = room_busy; if (fps_again) { fps_again = false; t0 = 0; }
    if (t0) {
        const float s = ms(t - t0) / 1000, v = (n - n0) / s; const u32 k = std::max<u32>(1, n - n0); const int w = std::min(99, (int)(v + .5f)), speed = (int)((f - f0) / s / 59.83f * 100 + .5f); if (rate_sixty) sixty_s += s, sixty_n += n - n0, sixty_f += f - f0;
        static const u16 D[10] = {075557, 022222, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717}; const int c = v >= (rate_sixty || wish_.smooth ? 55 : 28.5f) ? 42 : v >= 25 ? 43 : 41;
        panel::v_fps = v; panel::v_speed = speed; { static u32 s0 = 0; panel::v_game = ms(g - g0) / std::max<u32>(1, room_steps - s0); s0 = room_steps; } panel::v_draw = ms(b - b0) / k; panel::v_n++; if (!panel::on) {
        LightLock_Lock(&lock); printf("\x1b[21;1H Touch this screen: 30 <-> 60 FPS"); for (int y = 0; y < 5; y++) { printf("\x1b[%d;2H", 23 + y); for (int d : {w / 10, w % 10}) { for (int x = 0; x < 3; x++) printf(D[d] >> (3 * (4 - y) + 2 - x) & 1 ? "\x1b[%dm  " : "\x1b[0m  ", c); printf("\x1b[0m  "); } }
        printf("\x1b[23;19HFPS (set to %d)", rate_sixty ? 60 : 30); printf("\x1b[24;19Hspeed   %3d %%", speed); printf("\x1b[25;19Hgame   %5.1f ms", ms(g - g0) / k); printf("\x1b[26;19Hdrawing%5.1f ms", ms(b - b0) / k); fflush(stdout); LightLock_Unlock(&lock); }
    }
    t0 = t; n0 = n; f0 = f; g0 = g; b0 = b;
}
static u32 keys(void) { LightLock_Lock(&padlock); hidScanInput(); const u32 k = hidKeysHeld(); LightLock_Unlock(&padlock); return k; }
void* operator new(size_t n) { void* p = malloc(n ? n : 1); if (!p) no_memory(n, __builtin_return_address(0)); return p; } void* operator new[](size_t n) { void* p = malloc(n ? n : 1); if (!p) no_memory(n, __builtin_return_address(0)); return p; } void operator delete(void* p) noexcept { free(p); } void operator delete[](void* p) noexcept { free(p); } void operator delete(void* p, size_t) noexcept { free(p); } void operator delete[](void* p, size_t) noexcept { free(p); }
/* ---- the HOME button and the end. While the home menu is there the graphics chip, the DSP and core 1 belong to it: first the game stands still between two pictures, then the drawing, then the sound; only then the system may switch.
 * At the end every thread really ends before the memory goes: up to build 648c86d7 the sound thread went on while the library gave its memory back, and the DSP was never told to stop. That can take the whole console down when the app closes */
static Thread game_th = NULL; static bool stopped = false; static u32 homes = 0; extern long card_wrote; bool card_stop(void);
static bool hold_all(void)
{
    hold = true; for (int i = 0; i < 2500 && game_th && !g_done && !stopped && !parked; i++) svcSleepThread(4000000); if (!room_hold() && g_done < 2) { room_go_on(); hold = false; return false; } audio_hold(); return true;
}
static void go_on_all(void) { audio_go_on(); room_go_on(); hold = false; for (int i = 0; i < 100 && parked; i++) svcSleepThread(2000000); fps_again = true; }
static bool loop(void)      /* instead of aptMainLoop */
{
    static u64 asked = 0; aptHandleSleep();
    if (aptShouldJumpToHome())
    {
        const u64 now = svcGetSystemTick(); if (!asked) asked = now; const bool runs = game_th && !g_done && !stopped;      /* never in the middle of saving; but not for ever either */
        if (runs && (card_works() || (long)g_picture - card_wrote < 60) && now - asked < (u64)(CPU_TICKS_PER_MSEC * 40000.0)) return !aptShouldClose();
        if (hold_all()) { panel::save(); homes++; asked = 0; aptJumpToHomeMenu(); if (aptShouldClose()) return false;      /* back again */ gfxScreenSwapBuffers(SCREEN, false); go_on_all(); }
    }
    return !aptShouldClose();
}
extern "C" void __appExit(void); extern "C" void aptDspSleep(void); extern "C" void aptDspWakeup(void);      /* libctru, inside aptJumpToHomeMenu; here only for the emulator's test */
[[noreturn]] static void leave(void)
{
    const bool wanted = aptShouldClose(); FILE* c = fopen(FOLDER "close.txt", "r+"); if (!c) c = fopen(FOLDER "close.txt", "w"); auto step = [&](const char* s, bool ok) { if (c) fprintf(c, "%-10s %-7s\n", s, ok ? "ended" : "HANGS"), fflush(c); return ok; };      /* every line at once: the last one says how far it came */
    if (c) fprintf(c, "%s\n%-24s HOME %4lu\n", BUILD_ID, wanted ? "closed by the system" : "ended by the player", (unsigned long)homes); if (out) { fprintf(out, "Closed in picture %ld, HOME button %lu times\n", (long)g_picture, (unsigned long)homes); fclose(out); out = NULL; }
    leaving = true; hold = true; bool ok = step("game", !game_th || R_SUCCEEDED(threadJoin(game_th, 5000000000ull))); panel::save(); ok &= step("card", card_stop()); ok &= step("reader", reader_stop()); ok &= step("sound", audio_stop()); ok &= step("drawing", room_stop()); if (c) fprintf(c, "%-18s\n", ok ? "all ended" : "NOT ALL ENDED"), fclose(c);
    ptmuExit(); gfxExit(); if (ok) _exit(0); __appExit(); svcExitProcess();      /* if one hangs: its memory stays until the process is gone */
}
/* ---- the language. Asked on the lower screen at every start, if the card has the German files (without them: English); the last choice is taken after some seconds. In the emulator's tests kh2/language.txt decides alone */
/* german.bin: the German files; english.bin: the English ones (gate8/german.py, gate8/english.py). Without either the game is the one on the disc: Japanese texts, English voices */
static bool files_open(bool german)
{
    if (FILE* f = fopen(german ? FOLDER "german.idx" : FOLDER "english.idx", "rb")) fclose(f); else if (!german && lang.load(FOLDER "original.idx") && R_SUCCEEDED(FSUSER_OpenFileDirectly(&lang_file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, "/kh2/original.bin"), FS_OPEN_READ, 0))) return false; else { lang = Lang(); return false; }      /* original.bin: the disc as it is, only with our buttons */
    if (!lang.load(german ? FOLDER "german.idx" : FOLDER "english.idx")) return false; if (R_SUCCEEDED(FSUSER_OpenFileDirectly(&lang_file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, german ? "/kh2/german.bin" : "/kh2/english.bin"), FS_OPEN_READ, 0))) { gm_latin = german ? 1 : 2; return true; } lang = Lang(); return false;
}
static void language(void)
{
    if (FILE* f = fopen(FOLDER "german.idx", "rb")) fclose(f); else { files_open(false); return; } int want = -1; if (FILE* f = fopen(FOLDER "language.txt", "r")) { char s[16] = ""; if (fscanf(f, "%15s", s) == 1) want = !strcmp(s, "german") ? 1 : 0; fclose(f); }
    bool ask = !emu; if (emu) if (FILE* f = fopen(FOLDER "ask.txt", "r")) { fclose(f); ask = true; }      /* emulator: ask.txt = show the question there too */
    if (!ask) { if (want < 0) want = 0; }
    else
    {
        const int before = want; const u64 t0 = svcGetSystemTick(); int left = -1; printf("\x1b[2J\x1b[2;13HSprache  Language"); auto field = [](int y, int c, const char* a, const char* b) { for (int i = 0; i < 7; i++) printf("\x1b[%d;4H\x1b[%dm%34s\x1b[0m", y + i, c, ""); printf("\x1b[%d;6H\x1b[%d;37m%s\x1b[%d;6H%s\x1b[0m", y + 2, c, a, y + 4, b); };
        field(5, 42, "DEUTSCH", "Text und Stimmen deutsch"); field(15, 44, "ENGLISH", "English text and voices"); printf("\x1b[24;4HFeld antippen, oder A / B druecken\x1b[25;4HTap one, or press A / B"); want = -1; fflush(stdout); svcSleepThread(100000000); lower("low_language.bmp");
        while (want < 0 && loop())
        {
            hidScanInput(); const u32 k = hidKeysDown(); touchPosition p; hidTouchRead(&p); if (k & KEY_A) want = 1; else if (k & KEY_B) want = 0; else if (k & KEY_TOUCH) { const int row = p.py / 8 + 1; if (row >= 5 && row < 12) want = 1; else if (row >= 15 && row < 22) want = 0; }
            if (before >= 0) { const int s = 6 - (int)(ms(svcGetSystemTick() - t0) / 1000); if (s <= 0) want = before; else if (s != left) { left = s; printf("\x1b[27;4H%s in %d s ", before ? "Sonst Deutsch" : "Otherwise English", s); fflush(stdout); } } svcSleepThread(20000000);
        }
        printf("\x1b[2J\x1b[H"); if (want < 0) want = 0; if (want != before) if (FILE* f = fopen(FOLDER "language.txt", "w")) { fputs(want ? "german\n" : "english\n", f); fclose(f); }
    }
    if (want == 1) { if (files_open(true)) { both("Sprache: Deutsch\n"); return; } both("kh2/german.bin fehlt oder ist kaputt: Englisch\n"); } both(files_open(false) ? "Language: English\n" : "kh2/english.bin is missing or broken: Japanese texts\n");
}
int main(void)
{
    std::set_terminate(ended);
    LightLock_Init(&lock); LightLock_Init(&padlock); gfxInitDefault(); consoleInit(SCREEN, NULL); mkdir("sdmc:/kh2", 0777); mkdir("sdmc:/kh2/save", 0777); card_folder = "sdmc:/kh2/save"; remove(FOLDER "result_old.txt"); rename(FOLDER "result.txt", FOLDER "result_old.txt"); out = fopen(FOLDER "result.txt", "w"); both("KINGDOM HEARTS II FINAL MIX\nbuild " BUILD_ID "\n");
    bool n3 = false; APT_CheckNew3DS(&n3); u8 model = 0xFF; cfguInit(); CFGU_GetSystemModel(&model); cfguExit(); float lp[2]; for (int i = 0; i < 2; i++) { osSetSpeedupEnable(i); svcSleepThread(30000000); lp[i] = 1e9f; for (int k = 0; k < 4; k++) { const u64 t = svcGetSystemTick(); u32 n = 600000; asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(n) :: "cc"); lp[i] = std::min(lp[i], ms(svcGetSystemTick() - t)); } }
    s64 e = 0; emu = R_SUCCEEDED(svcGetSystemInfo(&e, 0x20000, 0)) && e; const float clock = lp[0] / lp[1]; both("New: %s model %d, fast clock x%.2f%s\n", n3 ? "yes" : "NO", model, clock, emu ? ", emulator" : ""); valid = n3 && !emu && clock > 2.8f; if (!valid && !emu) both("NOT VALID as a result: needs a New 2DS/3DS at full speed\n");
    aptSetSleepAllowed(false); Thread& th = game_th;
    if (R_FAILED(romfsInit())) both("NOT VALID: no files in the app\n"); else if (audio_hello("romfs:/start.pcm"), !fixed(RAMAT - 0x8000, 0x2010000) || !fixed(CTXAT, 0x10000)) both("NOT VALID: no memory for the game's 32 MB\n");
    else if (!disc_open()) {} else {
        language(); if (aptShouldClose()) leave(); panel::english = gm_latin != 1; if (!panel::start()) both("no pictures for the lower screen\n"); if (!emu) panel::load(); else if (FILE* f = fopen(FOLDER "panel.txt", "r")) { long a, b, c; while (fscanf(f, "%ld %ld %ld", &a, &b, &c) == 3) panel::plan.push_back({a, b, c}); fclose(f); panel::load(); }
        memset((void*)RAMAT, 0, 0x2000000); ticks = (u16*)calloc(TICKS, 2); copying = (u16*)calloc(TICKS, 2); ios = (u8*)calloc(TICKS, 1); inputs.reserve(65536);
        if (emu) { if (FILE* f = fopen(FOLDER "test.bin", "rb")) { Rec r; while (fread(&r, sizeof(r), 1, f) == 1) test.push_back(r); fclose(f); printf("a recorded walk steers: %u inputs\n", (unsigned)test.size()); } if (FILE* f = fopen(FOLDER "test_end.txt", "r")) { if (fscanf(f, "%ld", &test_end) != 1) test_end = 0; fclose(f); } if (FILE* f = fopen(FOLDER "sixty.txt", "r")) { if (fscanf(f, "%ld", &test_sixty) != 1) test_sixty = 0; fclose(f); } }
        both("\nLoading...\n");
        if (emu) if (FILE* f = fopen(FOLDER "plan.bin", "rb")) { u32 v; while (fread(&v, 4, 1, f) == 1) rate_plan.push_back(v); fclose(f); } if (emu) if (FILE* f = fopen(FOLDER "rplan.bin", "rb")) { u16 v; while (fread(&v, 2, 1, f) == 1) disc_plan.push_back(v); fclose(f); }
        { bool blocking = emu; if (emu) if (FILE* f = fopen(FOLDER "async.txt", "r")) { blocking = false; fclose(f); } card_beside = !blocking; if (!reader_start(blocking)) both("no memory for the reader\n"); took = (Took*)calloc(TOOK, sizeof(Took)); }
        bool numbers = false; if (FILE* f = fopen(FOLDER "numbers.txt", "r")) { numbers = true; fclose(f); } room_locks(); { FILE* q = emu ? fopen(FOLDER "nomovie.txt", "r") : NULL; if (q) fclose(q); else film_open(); } bool ok = room_start(emu, numbers); for (int i = 0; ok && !room_state && i < 600; i++) svcSleepThread(100000000); ok = ok && room_state == 1; both("%s\n", bank_text); both("a command to the chip: %.3f ms, with 80 %% of core 1 %.3f,\nused up %.3f, with 5 %% %.3f\n", beat_ms[0], beat_ms[1], beat_ms[2], beat_ms[3]); audio_two = beat_ms[2] > beat_ms[3] + .3f || beat_ms[1] > beat_ms[3] + .3f; if (emu) if (FILE* f = fopen(FOLDER "sound2.txt", "r")) { audio_two = true; fclose(f); } { FILE* q = emu ? fopen(FOLDER "nosound.txt", "r") : NULL; if (q) fclose(q); else audio_start(room_memory, emu); } if (!ok) both("NOT VALID: the drawing did not start\n%s\n", room_error); else
        th = threadCreate(game_main, NULL, 512 << 10, 0x31, 0, false); if (!th) both("NOT VALID: no thread\n");
    }
    const u64 t0 = svcGetSystemTick(); u64 said = 0, moved = t0; long seen = -1; bool told = false, started = false; u32 shown_window = 0; const bool shell = R_SUCCEEDED(ptmuInit());
    while (loop()) {
        static u32 homes_before = 0; if (homes != homes_before) { homes_before = homes; moved = svcGetSystemTick(); } stopped = told;
        if (emu) { static long at = -1; static bool leave_ = false; static std::vector<long> ats; auto next = [] { at = 0; if (!ats.empty()) { at = ats[0]; ats.erase(ats.begin()); } }; if (at < 0) { if (FILE* f = fopen(FOLDER "pause.txt", "r")) { long v; while (fscanf(f, "%ld", &v) == 1) ats.push_back(v); fclose(f); } next(); if (FILE* f = fopen(FOLDER "leave.txt", "r")) { leave_ = true; fclose(f); } } if (at && g_picture >= at && !g_done) { next(); const long p0 = g_picture; const u32 d0 = room_drawn, a0 = audio_parts; const u64 t = svcGetSystemTick(); const bool ok = hold_all(); const float took_ = ms(svcGetSystemTick() - t); const long p1 = g_picture; const u32 d1 = room_drawn, a1 = audio_parts; if (ok) { GSPGPU_SaveVramSysArea(); aptDspSleep(); GSPGPU_ReleaseRight(); } svcSleepThread(1500000000ll); if (ok) { GSPGPU_AcquireRight(0); GSPGPU_RestoreVramSysArea(); aptDspWakeup(); gfxScreenSwapBuffers(SCREEN, false); } both("pause: %s after %.0f ms, pictures %ld %ld %ld, drawn %lu %lu, sound %lu %lu\n", ok ? "all still" : "NOT STILL", took_, p0, p1, (long)g_picture, (unsigned long)d1, (unsigned long)room_drawn, (unsigned long)a1, (unsigned long)audio_parts); (void)d0; (void)a0; go_on_all(); } if (leave_ && g_done >= 3) break; }      /* emulator: pause.txt = all of it as for the HOME button in these pictures, leave.txt = close the app at the end */
        if (shell) { u8 open = 1; if (R_SUCCEEDED(PTMU_GetShellState(&open)) && audio_pause == (open != 0)) audio_pause = lid = !open; } const u64 now = svcGetSystemTick(); static u64 card_from = 0; if (!card_works()) card_from = now; if (lid || now - card_from < (u64)(CPU_TICKS_PER_MSEC * 300000.0) && card_from != now) moved = now; if (g_picture != seen) { seen = g_picture; moved = now; if (told) { told = false; both("It goes on, in picture %ld.\n", seen); if (live && panel::ready) panel::on = true; } }      /* only slow, not stopped: a slow card made the old app say STOPPED while saving, and START ended it (2DS, build 9870255c) */
        if (g_done >= 3) { if (keys() & KEY_START) break; }
        else if (told) { if (keys() & KEY_START) { end_picture = seen; save_walk(); break; } }
        if (!th && !g_done) { g_done = 3; printf("Press START to exit\n"); }
        if (th && !g_done && !told && room_chip() && now - moved > (u64)(CPU_TICKS_PER_MSEC * 8000.0)) { told = true; panel::off(); both("\nSTOPPED: the graphics chip hangs,\nin picture %ld.\nTake a photo, then hold POWER.\n", seen); }
        if (th && !g_done && !live && now - said > (u64)(CPU_TICKS_PER_MSEC * 1000)) { said = now; LightLock_Lock(&lock); printf("."); fflush(stdout); LightLock_Unlock(&lock); }
        { static bool said_it = false; if (live && !said_it) { said_it = true; if (const int h = audio_hello_state(); h >= 0) both("start sound: %s\n", h ? "played" : "still playing"); } }
        if (live && !started && panel::ready) { started = true; panel::on = true; fps(); panel::tick(lower); lower("low_start.bmp"); }
        if (live && !started) { started = true; LightLock_Lock(&lock); printf("\x1b[2J\x1b[H\n KINGDOM HEARTS II FINAL MIX\n\n Circle pad   walk, run\n C-stick      camera\n B            jump\n A            go on in messages\n X Y L R ZL ZR and the cross are\n              the ones of the PS2\n START        pause, help\n SELECT       first person view\n\n To end: hold START and SELECT\n together for a second.\n\n"); fflush(stdout); LightLock_Unlock(&lock); lower("low_start.bmp"); }
        if (live && !g_done && (window != 0) != (shown_window != 0)) { shown_window = window; lower(shown_window ? "low_window.bmp" : "low_after.bmp"); }
        if (g_done == 1) { g_done = 3; panel::off(); panel::save(); printf("\x1b[2J\x1b[H"); results(ms(now - t0) / 1000); if (out) { fclose(out); out = NULL; } if (!emu) break; printf("\nPress START to exit\n"); lower("low_end.bmp"); }
        else if (g_done == 2) { g_done = 3; panel::off(); both("\nSTOPPED in picture %ld.\n", seen); end_picture = seen; int ns = 0; const u32 st = host_stacks(&ns); both("stacks %d, deepest %lu, heap free %.1f MB\n", ns, (unsigned long)st, mallinfo().fordblks / 1048576.0 + (__ctru_heap_size - mallinfo().arena) / 1048576.0); save_walk(); both("Take a photo, please.\n"); if (out) { fclose(out); out = NULL; } printf("Press START to exit\n"); }
        else if (th && !g_done && !told && now - moved > (u64)(CPU_TICKS_PER_MSEC * 60000.0)) { told = true; panel::off(); both("\nSTOPPED: nothing for a minute, in picture %ld.\nPress START to exit\n", seen); }
        if (started && !g_done && !told) fps(); if (emu && test_sixty && seen > test_sixty + 900 && !g_done) { static bool once = false; if (!once) lower("low_sixty.bmp"); once = true; }
        if (panel::on && !g_done && !told) panel::tick(lower); svcSleepThread(panel::on ? 30000000 : 100000000);
    }
    leave();
}
