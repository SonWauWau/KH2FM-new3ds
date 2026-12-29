/* The PS2's second processor, as far as its sound program needs it (threads, timer, transfers, the library LIBSD), and the connection to the game. The program itself is translated (build/snd/ssl.cpp, made by sndgen.py from the owner's disc) and runs on the game's thread by the game's clock, so every run is the same. The sound itself is made by a second Spu, elsewhere: snd_mix */
#include "../gate4/os.h"
#include "snd.h"
#include "movie.h"
#include "spu.h"
#include "stretch.h"
#include <atomic>
void* side_new(std::function<void()> f); void side_run(void* s); void side_wait(void);      /* gate4/kernel.cpp */
u8 iop[2 << 20] __attribute__((aligned(16))); bool snd_on = false; static bool ready = false; static u8 flags[1 << 17]; static Spu front(false), *back = nullptr; static u16 echo_table[9][34]; static u16 fn_at[0x4000];
u64 spu_t[4]; u32 spu_k[2]; enum { STACKS = 0x1F0000, HEAP = 0x126000 };
void broke(u32 a) { die("sound program: stopped itself at %x", a); } void r3_bad(u32 a) { die("sound program: address %x", a); }
void r3_call(R3& c, u32 a) { const u32 i = (a - r3_base) >> 2; if (i >= 0x4000 || !fn_at[i]) die("sound program: no function at %x (from %x)", a, c.r[31]); r3_table[fn_at[i] - 1].f(c); }
static u32 run3(u32 fn, u32 sp, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0) { R3 c; memset(&c, 0, sizeof(c)); c.r[4] = a0; c.r[5] = a1; c.r[6] = a2; c.r[7] = a3; c.r[28] = r3_gp; c.r[29] = sp - 0x40; r3_call(c, fn); return c.r[2]; }
/* ---- orders for the other sound chip */
enum { RING = 16384 }; static Order* ring; static std::atomic<u32> put_, got_, told; u32 snd_lost = 0, snd_starved = 0, snd_skipped = 0, snd_voices = 0;
static u32 sample(void) { return (u32)(now / SPU_CYCLES); }
static void catch_up(void) { const s32 d = sample() - front.time; if (d > 0) front.silent(d); }
static void give(Order o) { catch_up(); o.time = front.time; const u32 p = put_; const bool room = back && p - got_ < RING; if (o.kind != 6) front.order(o); if (room) { ring[p % RING] = o; put_ = p + 1; } else { if (back) snd_lost++; free(o.data); } }
#ifdef __3DS__
static void pc_mix(void) {}
#else
static void pc_mix(void);
#endif
void snd_time(void) { if (snd_on && ready) { catch_up(); told = front.time; pc_mix(); } }      /* so far the orders are complete */
u32 snd_told(void) { return told; }
/* n samples (at most 256, even). behind: how far the game is ahead of the sound, in samples */
s32 snd_behind(void) { return back ? (s32)(told - back->time) : 0; }
static u32 made = 0; static bool first_ = true;      /* made: the game's time up to which the sound exists */
/* n samples (even, at most 256) exactly by the game's clock. false: the game has not come that far */
static bool exact(s16* out, u32 n, s32* wide = nullptr)
{
    if (first_) { made = told; first_ = false; } if ((s32)(told - made) < (s32)n) return false; const u32 end = made + n, p = put_; u32 g = got_;
    while (g != p && (s32)(ring[g % RING].time - end) <= 0) { back->order(ring[g % RING]); g++; } got_ = g; if (wide) { back->wide = true; back->render(nullptr, n); memcpy(wide, back->end, n * 8); movie_mix(wide, n, made); } else if (out) { back->wide = false; back->render(out, n); movie_mix(out, n, made); } else back->silent(n); back->time = made = end; snd_voices = back->active; return true;
}
void snd_exact(s16* out, u32 n) { if (!exact(out, n)) memset(out, 0, n * 4); }
/* n = 256 samples for the loudspeaker, 32728 a second (stretch.h): the pitch stays, however fast the game is. keep: samples that lie ready on average. Never lets the voices run ahead of the game: what a voice reads arrives by the game's clock, so that would crackle */
float snd_ratio = 1; u32 snd_spliced = 0, snd_held = 0, snd_turned = 0; static Stretch* stretch; void snd_speaker(bool on) { if (stretch) stretch->speaker = on; }
void snd_mix(s16* out, u32 n, u32 keep)
{
    Stretch& s = *stretch; if (n != Stretch::W) { memset(out, 0, n * 4); return; } if (first_) { if (!told) { memset(out, 0, n * 4); return; } made = told; first_ = false; }
    auto behind = [] { return (s32)((s32)(told - made) * (32728.498f / 48000)); };
    if (behind() > (s32)(keep * 5)) { snd_skipped++; while ((s32)(told - made) > (s32)(keep * 3 / 2)) if (!exact(nullptr, 128)) break; s.leave(keep); }      /* far behind (after a stop): leave some out */
    s.out(out, behind(), keep, [&](u32 step) { static s32 b[256]; if (!exact(nullptr, 128, b)) return false; s.feed(b, step); return true; }); snd_ratio = s.ratio; snd_starved = s.silent; snd_spliced = s.spliced; snd_held = s.held; snd_turned = s.turned;
}
bool snd_open(void) { ring = (Order*)calloc(RING, sizeof(Order)); Spu* s = new Spu(true); s->ram = (u8*)calloc(2 << 20, 1); s->table = echo_table; if (!ring || !s->ram) return false; back = s; stretch = new Stretch; return true; }
#ifdef __3DS__
__attribute__((weak)) std::string host_snd(const char*) { return ""; }
#else
#include <chrono>
std::string host_snd(const char* n) { std::string s; if (FILE* f = fopen((std::string(getenv("HOME")) + "/kh2-3ds/build/snd/" + n).c_str(), "rb")) { char b[4096]; size_t k; while ((k = fread(b, 1, sizeof(b), f)) > 0) s.append(b, k); fclose(f); } return s; }
/* PC: SOUND=1: with the sound program; SOUND=file.wav: writes the sound, too */
static FILE* wav; static u32 wav_n = 0; static double mix_s = 0; static struct PcSound { PcSound() { const char* e = getenv("SOUND"); if (!e) return; snd_on = true; if (strlen(e) > 4 && snd_open()) { wav = fopen(e, "wb"); if (wav) fseek(wav, 44, SEEK_SET); } } void head(void) { const long p = ftell(wav); static const u32 rate_ = getenv("SNDSLOW") ? 32728 : 48000; const u32 n = wav_n * 4; u32 h[11] = {0x46464952, n + 36, 0x45564157, 0x20746D66, 16, 0x20001, rate_, rate_ * 4, 0x100004, 0x61746164, n}; rewind(wav); fwrite(h, 4, 11, wav); fseek(wav, p, SEEK_SET); fflush(wav); static u32 say = 0; if (wav_n - say < 4800000) return; say = wav_n; printf("SOUND: %.1f s written, lost orders %u, voices now %u, most memory %x, %.2f %% of this PC's core\n", wav_n / 48000., snd_lost, snd_voices, snd_most, mix_s * 100 / (wav_n / 48000. + .001)); } } pc_sound;
int r3_trace = 0; static int deep = 0; void r3_in(u32 a, R3& c) { printf("%*s%x(%x, %x, %x, %x)\n", deep++ * 2, "", a, c.r[4], c.r[5], c.r[6], c.r[7]); } void r3_out(u32 a, R3& c) { printf("%*s%x = %x\n", --deep * 2, "", a, c.r[2]); }
static void pc_mix(void) { static const char* tr = getenv("SNDTRACE"); if (tr) r3_trace = frames >= atol(tr) && frames < atol(tr) + 40; if (r3_trace && frames < atol(tr) + 12) for (Spu* q : {&front, back}) if (q) { const Spu::Voice& o = q->v[0]; const u8* m = back ? back->ram + (o.at & 0x1FFFF0) : (const u8*)"                "; printf("VOICE %ld %s phase %d env %d at %x loop %x own %d flags %d pos %x pitch %x vol %d %d; data %02x %02x %02x %02x; mix %x %x master %x %x; time %u told %u\n", frames, q->sound ? "sound" : "front", o.phase, o.env, o.at, o.loop, o.own_loop, o.flags, o.pos, o.pitch, o.volL, o.volR, m[0], m[1], m[2], m[3], q->core[0].vmixl, q->core[1].reg[8], q->core[0].reg[9], q->core[1].reg[9], q->time, (u32)told); }
    if (!wav) return; s16 b[512]; static u32 at = 0;
    static const double slow = getenv("SNDSLOW") ? atof(getenv("SNDSLOW")) : 0;      /* the 3DS's way: the loudspeaker's clock runs on while the game is at this speed (1 = full), two pictures at once */
    if (slow > 0) { static const u32 keep_ = getenv("SNDKEEP") ? atoi(getenv("SNDKEEP")) : 2048; if (stretch) stretch->speaker = getenv("SPEAKER"); static double due = 0; if (frames & 1) return; due += 1092.04 / slow; { static const double late = getenv("SNDLATE") ? atof(getenv("SNDLATE")) : 0; static u32 z = 12345; static bool bad = false; auto dice = [&] { z = z * 1664525 + 1013904223; return (z >> 8) / 16777216.; }; if (late > 0) { bad = bad ? dice() > .05 : dice() < .005; if (bad && dice() < late) due += 546.02; } }      /* SNDLATE=share: in bad stretches (20 steps, a tenth of the time) so many steps come one refresh late */
        static const long hang = getenv("SNDHANG") ? atol(getenv("SNDHANG")) : 0; if (hang && frames % 600 == 0) due += hang * 32.728;      /* SNDHANG=ms: every ten seconds the game stands still for so long */
        while (due >= 256) { snd_mix(b, 256, keep_); fwrite(b, 4, 256, wav); wav_n += 256; due -= 256; } static u32 s2 = 0; if (wav_n - s2 > 480000) { s2 = wav_n; pc_sound.head(); printf("SNDSLOW: %s step %.4f, silent %u, skipped %u, moved %u, held %u, turned down %u\n", stretch->speaker ? "speaker" : "headphones", snd_ratio, snd_starved, snd_skipped, snd_spliced, snd_held, snd_turned); } return; } if (!at) at = snd_told(); const auto t = std::chrono::steady_clock::now(); while ((s32)(snd_told() - at) >= 256) { snd_exact(b, 256); fwrite(b, 4, 256, wav); wav_n += 256; at += 256; } static u32 said = 0; if (wav_n - said > 480000) { said = wav_n; pc_sound.head(); } mix_s += std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); }
#endif
/* ---- threads: they run until they wait, always between two things of the game */
struct Thread3 { void* side = nullptr; u32 fn, sp, arg; int sema = 0; bool waits = false, started = false; }; static std::vector<Thread3*> th; static int cur3 = 0; static std::map<int, int> semas; static int next_sema = 1;
static void block(void) { if (!cur3) die("sound program: something waits outside a thread"); th[cur3 - 1]->waits = true; const int me = cur3; side_wait(); cur3 = me; }
static void go_on(void) { for (bool any = true; any;) { any = false; for (size_t i = 0; i < th.size(); i++) { Thread3* t = th[i]; if (!t->started) continue; if (t->waits) { if (t->sema <= 0 || semas[t->sema] <= 0) continue; semas[t->sema]--; t->sema = 0; t->waits = false; } cur3 = i + 1; side_run(t->side); cur3 = 0; any = true; } } }
#ifdef __3DS__
#define TRACE false
#else
#define TRACE r3_trace
#endif
#define F3(n) void r3_##n(R3& c)
#define a0 c.r[4]
#define a1 c.r[5]
#define a2 c.r[6]
#define a3 c.r[7]
#define v0 c.r[2]
#define ARG3(n) r32(c.r[29] + 4 * (n))      /* argument 5 = n 4 */
F3(thbase_4) { Thread3* t = new Thread3; t->fn = r32(a0 + 8); th.push_back(t); t->sp = STACKS + 0x1000 * (th.size() + 4); v0 = th.size(); note("sound program: thread %u at %x", v0, t->fn); }
F3(thbase_6) { Thread3* t = th[a0 - 1]; t->arg = a1; t->started = true; t->side = side_new([t] { run3(t->fn, t->sp, t->arg); for (;;) block(); }); v0 = 0; }
F3(thbase_20) { v0 = cur3; } F3(thbase_33) { Thread3* t = th[cur3 - 1]; if (!cur3) die("sound program: waits outside a thread"); at(now + (u64)a0 * 295, [t] { t->waits = false; go_on(); }); block(); v0 = 0; }
F3(thsemap_4) { v0 = next_sema++; semas[v0] = r32(a0 + 8); } F3(thsemap_6) { semas[a0]++; v0 = 0; } F3(thsemap_7) { semas[a0]++; v0 = 0; } F3(thsemap_8) { if (semas[a0] > 0) semas[a0]--; else { th[cur3 - 1]->sema = a0; block(); } v0 = 0; }
F3(intrman_17) { if (a0) w32(a0, 1); v0 = 0; } F3(intrman_18) { v0 = 0; } F3(loadcore_5) { v0 = 0; } F3(cdvdman_28) { v0 = 0; }
F3(sysmem_14) { std::string s; for (u32 p = a0; r8(p); p++) s += (char)r8(p); note("sound program says: %s (%x %x %x)", s.c_str(), a1, a2, a3); v0 = 0; }
F3(sysclib_12) { const u32 d = a0; for (u32 i = 0; i < a2; i++) w8(d + i, r8(a1 + i)); v0 = d; } F3(sysclib_14) { for (u32 i = 0; i < a2; i++) w8(a0 + i, a1); v0 = a0; } F3(sysclib_22) { u32 i = 0; while (r8(a0 + i) && r8(a0 + i) == r8(a1 + i)) i++; v0 = r8(a0 + i) - r8(a1 + i); }
/* ---- its memory: one heap for the game's blocks and the program's */
static std::map<u32, u32> blocks; u32 snd_most = 0; u32 snd_alloc(u32 n) { n = (n + 255) & ~255u; u32 p = HEAP; for (auto& b : blocks) { if (b.first - p >= n) break; p = b.first + b.second; } if (p + n > STACKS) { note("sound program: memory is full, %x wanted", n); return 0; } blocks[p] = n; snd_most = std::max(snd_most, p + n); return p; } void snd_free(u32 p) { blocks.erase(p); }
static u32 room(void) { u32 n = STACKS - HEAP; for (auto& b : blocks) n -= b.second; return n; }
F3(sysmem_7) { v0 = room(); } F3(sysmem_8) { v0 = room(); } static u32 pool_size, pool_used; F3(thvpool_4) { pool_size = r32(a0 + 8); pool_used = 0; note("sound program: pool of %x", pool_size); v0 = 1; } F3(thvpool_5) { v0 = 0; } F3(thvpool_7) { v0 = pool_used + a1 <= pool_size ? snd_alloc(a1) : 0; if (v0) pool_used += blocks[v0]; else v0 = -1; } F3(thvpool_9) { if (blocks.count(a1)) pool_used -= blocks[a1]; snd_free(a1); v0 = 0; } F3(thvpool_11) { for (int i = 0; i < 8; i++) w32(a1 + 4 * i, 0); w32(a1 + 8, pool_size); w32(a1 + 12, pool_size - pool_used); v0 = 0; }
/* ---- its clock: 36.864 MHz = the game's / 8 */
static struct { u32 fn, arg, every; u64 last; bool on; } tm; static void tick(void) { if (!tm.on) return; tm.last += (u64)tm.every * 8; const u32 n = run3(tm.fn, STACKS + 0x1000, tm.arg); if (n) tm.every = n; else tm.on = false; go_on(); if (tm.on) at(tm.last + (u64)tm.every * 8, tick); }
F3(timrman_4) { note("sound program: clock, source %u, prescale %u", a0, a2); v0 = 1; } F3(timrman_10) { v0 = (u32)((now - tm.last) / 8); } F3(timrman_20) { tm.every = a1; tm.fn = a2; tm.arg = a3; note("sound program: every %u ticks = %.1f a second", a1, 36864000. / a1); v0 = 0; } F3(timrman_22) { v0 = 0; } F3(timrman_23) { tm.last = now; tm.on = true; at(now + (u64)tm.every * 8, tick); v0 = 0; }
/* ---- the game calls */
static struct { u32 sid, fn, buf; } serv; F3(sifcmd_14) { v0 = 0; } F3(sifcmd_19) { v0 = 0; } F3(sifcmd_17) { serv = {a1, a2, a3}; note("sound program: answers as server %x", a1); v0 = 0; } F3(sifcmd_22) { for (;;) block(); } F3(sifman_29) { v0 = 1; } F3(sifman_5) { v0 = 0; }
F3(sifcmd_23) { if (TRACE) note("sound program takes %x -> %x, %x bytes", a1, a2, a3); if ((a2 & IOPM) + a3 <= sizeof(iop)) memcpy(iop + (a2 & IOPM), RAM + (a1 & 0x1FFFFFF), a3); v0 = 0; }
F3(sifman_7) { for (u32 i = 0; i < a1; i++) { const u32 s = r32(a0 + 16 * i), d = r32(a0 + 16 * i + 4), n = r32(a0 + 16 * i + 8); if (verbose > 1) note("sound program -> game: %x -> %x, %x bytes", s, d, n); memcpy(RAM + (d & 0x1FFFFFF), iop + (s & IOPM), n); } static u32 id = 1; v0 = id++; }
bool snd_dma(u32 src, u32 dst, u32 n) { if (!snd_on || !ready) return false; if ((dst & IOPM) + n > sizeof(iop)) die("sound program: %x bytes to %x", n, dst); if (verbose > 1) note("game -> sound program: %x -> %x, %x bytes: %x %x %x %x", src, dst, n, M32(src), M32(src + 4), M32(src + 8), M32(src + 12)); memcpy(iop + (dst & IOPM), RAM + (src & 0x1FFFFFF), n); return true; }
bool snd_call(u32 sid, u32 f, u32 from, u32 n, u32 to, u32 m) { if (!snd_on || !ready || sid != serv.sid) return false; if (n) memcpy(iop + (serv.buf & IOPM), RAM + (from & 0x1FFFFFF), n); const u32 r = run3(serv.fn, STACKS + 0x2000, f, serv.buf, n); if (TRACE) note("sound program answers call %x at %x: %x %x (serv buf %x, to %x, %x bytes)", f, r, r32(r), r32(r + 4), serv.buf, to, m); if (m && r) memcpy(RAM + (to & 0x1FFFFFF), iop + (r & IOPM), m); go_on(); return true; }
/* ---- LIBSD: the sound chip */
F3(libsd_4) { v0 = 0; } F3(libsd_5) { if (TRACE) note("sound: value %x = %x", a0, a1); give({0, 0, 0, (u16)a0, a1 & 0xFFFF, nullptr}); v0 = 0; } F3(libsd_7) { if (TRACE) note("sound: switch %x = %x", a0, a1); give({0, 1, 0, (u16)a0, a1, nullptr}); v0 = 0; } F3(libsd_9) { if (TRACE) note("sound: address %x = %x", a0, a1); give({0, 2, 0, (u16)a0, a1, nullptr}); v0 = 0; } F3(libsd_11) { give({0, 3, 0, (u16)a0, a1 & 0xFFFF, nullptr}); v0 = 0; }
F3(libsd_6) { catch_up(); front.look((a0 >> 1 & 31) % 24 + 24 * (a0 & 1)); const Spu::Voice& o = front.v[(a0 >> 1 & 31) % 24 + 24 * (a0 & 1)]; const u32 p = a0 >> 8 & 0xFF; v0 = p == 5 ? o.env : p < 8 ? o.reg[p] : 0; } F3(libsd_10) { catch_up(); front.look((a0 >> 1 & 31) % 24 + 24 * (a0 & 1)); const Spu::Voice& o = front.v[(a0 >> 1 & 31) % 24 + 24 * (a0 & 1)]; const u32 p = a0 >> 8 & 0xFF; v0 = p == 0x22 ? o.at + 2 + (o.pos >> 13) : p == 0x21 ? o.loop : o.start; }
F3(libsd_17) { const u32 n = ARG3(4); if (TRACE) note("sound: %x bytes from %x to the chip at %x, mode %x", n, a2, a3, a1); if (a1 & 1) { v0 = n; return; } u8* d = (u8*)malloc(n + 4); if (!d) die("sound: no memory for %u bytes", n); memcpy(d, &n, 4); for (u32 i = 0; i < n; i++) d[4 + i] = iop[(a2 + i) & IOPM]; give({0, 4, 0, 0, a3 & 0x1FFFFF, d}); v0 = n; }
F3(libsd_19) { v0 = 1; } F3(libsd_24) { const Spu::Echo& e = front.echo[a0 & 1]; w32(a1, a0 & 1); w32(a1 + 4, e.mode); w16(a1 + 8, front.core[a0 & 1].reg[11]); w16(a1 + 10, front.core[a0 & 1].reg[12]); w32(a1 + 12, 0); w32(a1 + 16, 0); v0 = 0; }
F3(libsd_23) { const int k = r32(a1) & 1; give({0, 5, (u8)k, (u16)(r32(a1 + 4) & 0xFF), (r32(a1 + 12) & 0xFFFF) | r32(a1 + 16) << 16, nullptr}); give({0, 0, 0, (u16)(0xB00 | k), r16(a1 + 8), nullptr}); give({0, 0, 0, (u16)(0xC00 | k), r16(a1 + 10), nullptr}); v0 = 0; } F3(libsd_25) { v0 = 0; }
static u32 half_fn = 0, half_arg = 0; static struct { u32 buf = 0, size = 0, pos = 0, id = 0; bool on = false, loop = false; } st;      /* the stream of plain samples: 256 left, 256 right, ... */
static void piece(void)
{
    const u32 n = std::min<u32>(4096, st.size / 2 - st.pos % (st.size / 2)); u8* d = (u8*)malloc(4096); if (!d) die("sound: no memory"); memset(d, 0, 4096); memcpy(d, iop + (st.buf + st.pos & IOPM), n); give({0, 6, 0, 0, std::max<u32>(1, n / 1024), d}); st.pos += n; const u32 id = st.id; const u64 when = now + (u64)(n / 4) * SPU_CYCLES;
    at(when, [id] { if (!st.on || st.id != id) return; if (st.pos >= st.size) { st.pos = 0; if (!st.loop) st.on = false; } const bool half = st.pos % (st.size / 2) == 0; if (st.on) piece(); if (half && half_fn) { run3(half_fn, STACKS + 0x3000, 0, half_arg); go_on(); } });
}
F3(libsd_18) { const u32 mode = a1 & 3; if (verbose > 1) note("sound: stream core %u mode %x buffer %x size %x", a0, a1, a2, a3); if (mode == 2) { st.on = false; st.id++; give({0, 7, 0, 0, 0, nullptr}); v0 = 0; return; } if (a0 & 1) { v0 = 0; return; } st.buf = a2 & IOPM; st.size = a3; st.pos = mode == 3 ? (ARG3(4) - a2) % a3 : 0; st.loop = a1 & 0x10; st.on = true; st.id++; piece(); v0 = a3; }
F3(libsd_20) { v0 = st.on ? (st.pos > st.size / 2 || !st.pos ? 1u << 24 : 0) | ((st.buf + st.pos) & 0xFFFFFF) : 0; } F3(libsd_26) { if (!a0) half_fn = a1, half_arg = a2; v0 = 0; } F3(libsd_27) { v0 = 0; } F3(libsd_30) { v0 = 0; }
#undef a0
#undef a1
#undef a2
#undef a3
#undef v0
/* the game loads the program: LIBSD brings the tables of the echo, LIBSSL is the program */
bool snd_module(const std::string& name)
{
    if (!snd_on || name.find("LIBSSL") == std::string::npos) return false; const std::string s = host_snd("ssl.img"), e = host_snd("echo.bin"); if (s.empty() || e.size() < sizeof(echo_table)) { note("no sound: build/snd is missing"); snd_on = false; return false; }
    memset(iop, 0, sizeof(iop)); memcpy(iop + r3_base, s.data(), s.size()); memcpy(echo_table, e.data(), sizeof(echo_table)); front.flag = flags; for (u32 i = 0; i < r3_table_n; i++) fn_at[(r3_table[i].at - r3_base) >> 2] = i + 1; front.time = sample(); for (u32& u : front.upto) u = front.time; ready = true; const u32 r = run3(r3_entry, STACKS + 0x3000); go_on(); note("sound program: started, answer %x", r); return true;
}
