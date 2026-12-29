/* The test itself, see tools/mass_test.py. Every function runs from the same random registers and memory in PS2Recomp's version and in ours; then the
 * whole 32 MB and all registers that a caller may look at must be equal. Runs in which PS2Recomp's version itself goes astray do not count. */
#include "mass_table.h"
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <vector>
#include <map>
#include <string>
enum { STACK = 0x1E00000 };
#include <array>
#include <xmmintrin.h>
typedef uint32_t u32; typedef uint64_t u64;
enum { SIZE = 0x2000000, PAD = 0x10000, SOUPS = 6 };
uint8_t* const ram = (uint8_t*)0x68000000; static int fds[SOUPS]; static sigjmp_buf out; static volatile int why;
static u32 rs; static u32 rnd(void) { return (rs = rs * 1664525u + 1013904223u) >> 8; }
static bool is(const u64* m, int b) { return m[b >> 6] >> (b & 63) & 1; }
/* what the functions may call */
static const Fun* find(u32 a) { int l = 0, h = nfuns; while (h - l > 1) { int m = (l + h) / 2; if (funs[m].a <= a) l = m; else h = m; } return &funs[l]; }
/* the slow way: only the scratchpad, which is the first 16 KB here (lean_rt.h). An unaligned store that is not put together gets there */
static uint8_t* pad_of(uint32_t a) { if (a - 0x70000000u >= 0x4000u) abort(); return ram + (a & 0x3FFFu); }
/* hardware registers (0x10000000 to 0x1FFFFFFF): what is read depends only on the place and on how many accesses there were. Every access is written down, and both sides must do the same ones */
struct Hw { u32 a, n; u64 v; bool operator==(const Hw& o) const { return a == o.a && n == o.n && v == o.v; } }; static std::vector<Hw> hws[2]; static u32 mix(u32 a, u32 b); static int calls_so_far(int side);
static u64 hw(int side, u32 a, u64 v, unsigned n, bool write)
{
    if (a >> 28 != 1) { if (side && a - 0x70000000u >= 0x4000u) abort(); if (a - 0x70000000u < 0x4000u) { if (write) memcpy(pad_of(a), &v, n); else { v = 0; memcpy(&v, pad_of(a), n); } return v; } abort(); }
    if (a & (n - 1) || hws[side].size() >= 20000) abort();
    if (!write) { const u32 h = mix((u32)hws[side].size(), a); v = h % 3 == 0 ? 0 : h % 3 == 1 ? (u64)mix(h, 5) << 32 | mix(h, 6) : 1ull << (h >> 5) % (8 * n); }
    if (n < 8) v &= (1ull << 8 * n) - 1; hws[side].push_back({a, n | write << 8 | (u32)calls_so_far(side) << 9, v}); return v;
}
uint64_t gm_slow_read(LCtx*, uint32_t a, unsigned n) { return hw(1, a, 0, n, false); } void gm_slow_write(LCtx*, uint32_t a, uint64_t v, unsigned n) { hw(1, a, v, n, true); }
void gm_overflow(LCtx*, uint32_t) { abort(); } void gm_noreturn(LCtx*) { abort(); } void gm_break(uint32_t) { abort(); }
uint8_t* gm_host(uint32_t a) { return (a & 0x1E000000u) == 0 && a >> 28 != 7 ? ram + (a & 0x1FFFFFFu) : (uint8_t*)0x8000; }
static R5900Context o0, o; static LCtx l0; static LCtx& l = *(LCtx*)GM_CTX; static u32 csr; static u64 half(const R5900Context& c, int i, int h);
static bool poison; extern uint32_t mass_w; uint32_t mass_w; extern const char* mass_who; const char* mass_who;      /* to find out who in the original wrote a word last */
/* The stand-in for library code, other modules and calls through a register: writes down what it was given, then sets every register such a call may
 * change, to values that depend only on how many calls there were. Arguments nobody set are "dead": different on both sides, and that is right. */
struct Given { u32 target; u64 g[32], h[32]; float f[32]; bool lib, dg[32], dh[32], df[32]; };
enum { GIVEN = 2000 }; static Given given[2][GIVEN]; static int ngiven[2]; static u32 salt;
static u32 mix(u32 a, u32 b) { u32 h = (a ^ salt) * 2654435761u + b * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h; }
static u32 value(u32 h) { const u32 k = h % 100; h = h * 1664525u + 1013904223u; return k < 45 ? 0x800000 + (h >> 7) % 0x1000000 & ~15u : k < 65 ? 0 : k < 85 ? (h >> 9) % 20 : k < 95 ? gm_f2b((float)(int)(h >> 16) / 64 - 300) : h; }
static u64 dead(int i) { return 0xFFFFFFFFBADA0000ull + i; } static float deadf(int i) { return gm_b2f(0x4BAD0000u + i); }
static int calls_so_far(int side) { return ngiven[side]; }
static int note(int side, u32 target, bool lib) { int n = ngiven[side]++; if (n >= GIVEN) abort(); given[side][n].target = target; given[side][n].lib = lib; const u32 h = mix(n, 777); u32* w = (u32*)(ram + 0x800000 + (h & 0xFFFFFC)); *w ^= h % 3 ? 0 : h; return n; }
static u64 newg(int n, int i, int high) { const u32 v = value(mix(n, i + 100 * high)); return i > 3 ? dead(i) : high ? (u64)v << 32 | mix(n, i) : mix(n, i + 50) % 5 ? (u64)(int64_t)(int32_t)v : (u64)v << 32 ^ v; }
static float newf(int n, int i) { return i ? deadf(i) : gm_b2f(value(mix(n, 300))); }
static struct { u64 g[32], h[32]; u32 f[32]; bool on; } old;        /* the original: argument registers after the last call. Still the same at the next one: nobody set them for it */
static void after_call(R5900Context* c, const u64* need)           /* need: registers that somebody may still want (0: none of these) */
{
    old.on = true;
    for (int i = 4; i < 20; i++) {
        u64 q[2]; memcpy(q, &c->r[i], 16); old.g[i] = need && is(need, i) ? ~q[0] : q[0]; old.h[i] = need && is(need, 32 + i) ? ~q[1] : q[1]; const u32 f = gm_f2b(c->f[i]); old.f[i] = need && is(need, 64 + i) ? ~f : f;
    }
}
static void stand_in(R5900Context* c, u32 target, bool lib)
{
    const int n = note(0, target, lib); Given& G = given[0][n]; const u64* W = lib ? opq_w : ind_w;
    for (int i = 0; i < 32; i++) { u64 q[2]; memcpy(q, &c->r[i], 16); G.g[i] = q[0]; G.h[i] = q[1]; G.f[i] = c->f[i]; G.dg[i] = old.on && old.g[i] == q[0]; G.dh[i] = old.on && old.h[i] == q[1]; G.df[i] = old.on && old.f[i] == gm_f2b(c->f[i]); if (i && is(W, i)) q[0] = newg(n, i, 0); if (i && is(W, 32 + i)) q[1] = newg(n, i, 1); memcpy(&c->r[i], q, 16); if (is(W, 64 + i)) c->f[i] = newf(n, i); }
    after_call(c, 0);
}
static void stand_in(LCtx* c, u32 target, bool lib)
{
    const int n = note(1, target, lib); Given& G = given[1][n]; const u64* W = lib ? opq_w : ind_w;
    for (int i = 0; i < 32; i++) { G.g[i] = c->g[i]; G.h[i] = c->h_[i]; G.f[i] = c->f_[i]; if (i && is(W, i)) c->g[i] = newg(n, i, 0); if (i && is(W, 32 + i)) c->h_[i] = newg(n, i, 1); if (is(W, 64 + i)) c->f_[i] = newf(n, i); }
}
static u32 named(const char* s) { while (*s == ' ') s++; u32 h = 1; while (*s && *s != '(') h = h * 31 + *s++; return h; }
void mass_library(R5900Context* c, const char* name) { stand_in(c, named(name), true); u64 q[2]; memcpy(q, &c->r[31], 16); c->pc = (u32)q[0]; }
void mass_syscall(R5900Context* c) { stand_in(c, named("runtime->handleSyscall"), true); }
/* the same shift register as in lean_rt.h; its state lives beside the registers */
static u32 vrr; void mass_vrget(R5900Context* c, int r, int lanes) { float f[4]; memcpy(f, &c->vu0_vf[r], 16); for (int i = 0; i < 4; i++) if (lanes >> i & 1) f[i] = gm_b2f(vrr); if (r) memcpy(&c->vu0_vf[r], f, 16); }
void mass_vrnext(R5900Context* c, int r, int lanes) { const u32 b = (vrr >> 4 ^ vrr >> 22) & 1; vrr = 0x3F800000u | ((vrr * 2 + b) & 0x7FFFFF); mass_vrget(c, r, lanes); }
void mass_vrinit(R5900Context* c, int r, int lane) { u32 w[4]; memcpy(w, &c->vu0_vf[r], 16); vrr = 0x3F800000u | (w[lane] & 0x7FFFFF); }
void mass_vrxor(R5900Context* c, int r, int lane) { u32 w[4]; memcpy(w, &c->vu0_vf[r], 16); vrr = 0x3F800000u | ((vrr ^ w[lane]) & 0x7FFFFF); }
void mass_opaque(LCtx* c, const char* name) { stand_in(c, named(name), true); }
static long stops; static int every; int32_t gm_yield(int32_t) { stops++; return every; }      /* a safe point */
void gm_lost(uint32_t) { abort(); }
/* where the original saves registers on its stack and ours does not: pend: is going to, saved: has done so. peeks: somebody else read such a place */
extern const char *saved[0x110000 / 4], *pend[0x110000 / 4]; extern u32 shadow[0x110000 / 4]; const char *saved[0x110000 / 4], *pend[0x110000 / 4]; u32 shadow[0x110000 / 4]; static std::vector<u32> marks; static std::map<std::string, std::string> peeks; static u32 now; static int nowseed;
static std::vector<std::pair<u32, const char*>> going;      /* place, whose it was before */
static void back(R5900Context* c);
void mass_frame(R5900Context* c, const char*) { back(c); }      /* a function starts: the places below its stack pointer are from calls that are over */
void mass_slot(R5900Context* c, int at, int size, const char* f) { u64 q[2]; memcpy(q, &c->r[29], 16); for (int i = 0; i < size; i += 4) { const u32 w = ((u32)q[0] + at + i - STACK) >> 2; if (w < 0x110000 / 4) { going.push_back({w, pend[w]}); pend[w] = f; saved[w] = 0; marks.push_back(w); } } }
/* Two very different things: the function that saved it has returned: then this is a variable that the game never filled in, and on the PS2 its value is whatever was left there
 * (our code leaves something else: such a run says nothing and is not counted). Or it is still running: that would really be looking at somebody else's saved registers */
static std::vector<u32> alive; static bool isalive[0x110000 / 4]; static bool unset, looked;
void mass_live(u32 w) { alive.push_back(w); isalive[w] = true; }
static void back(R5900Context* c) { u64 q[2]; memcpy(q, &c->r[29], 16); while (!alive.empty() && STACK + alive.back() * 4 < (u32)q[0]) { isalive[alive.back()] = false; alive.pop_back(); }
    while (!going.empty() && STACK + going.back().first * 4 < (u32)q[0]) { pend[going.back().first] = going.back().second; going.pop_back(); } }      /* a call is over: frames below the stack pointer are gone */
void mass_peek(u32 w, const char* f)
{
    unset = true;
    /* read by hand: 14fbf8 adds up a table from an index in memory (random here) and never uses the stack; 1e2450 makes an array of a given size (random here) on the stack;
     * 192cc0 goes through as many letters as vsprintf says it wrote (random here), in a buffer on its caller's stack */
    if (strstr(f, "0x14fbf8") || strstr(f, "0x1e2450") || strstr(f, "0x192cc0")) return;
    if (isalive[w]) looked = true; char x[60] = ""; if (isalive[w]) sprintf(x, " (tested: %x seed %d, at %x)", now, nowseed, STACK + w * 4); auto& p = peeks[std::string(f) + (isalive[w] ? " LOOKS INTO THE RUNNING " : " reads, never set, what is left of ") + saved[w]]; if (p.empty()) p = x; if (!isalive[w]) p = " "; }
/* somebody writes over registers that a running function has saved: a copy with a random length ran over the end of a buffer on the stack. The game would crash: such a run is not counted */
void mass_over(u32 w, const char* f) { if (!isalive[w]) return; unset = true; auto& p = peeks[std::string(f) + " WRITES OVER WHAT IS SAVED BY " + saved[w]]; if (p.empty()) { char x[60]; sprintf(x, " (tested: %x seed %d, at %x)", now, nowseed, STACK + w * 4); p = x; } }
static void unmark(void) { unset = looked = false; going.clear(); for (u32 w : alive) isalive[w] = false; alive.clear(); for (u32 w : marks) saved[w] = pend[w] = 0; marks.clear(); }

void mass_call(LCtx* c, u32 target) { stand_in(c, target, false); }
static bool hit; void mass_hit(void) { hit = true; }
GmFn gm_lookup_call(u32) { abort(); }
#define NO(r, n, ...) r PS2Runtime::n(__VA_ARGS__) { abort(); }
#define HWR(T, k) T PS2Runtime::Load##k(uint8_t*, R5900Context*, uint32_t a) { return (T)hw(0, a, 0, k / 8, false); } void PS2Runtime::Store##k(uint8_t*, R5900Context*, uint32_t a, T v) { hw(0, a, v, k / 8, true); }
HWR(uint8_t, 8) HWR(uint16_t, 16) HWR(uint32_t, 32) HWR(uint64_t, 64)
__m128i PS2Runtime::Load128(uint8_t*, R5900Context*, uint32_t a) { const u64 l = hw(0, a, 0, 8, false), h = hw(0, a + 8, 0, 8, false); return _mm_set_epi64x(h, l); } void PS2Runtime::Store128(uint8_t*, R5900Context*, uint32_t a, __m128i v) { u64 q[2]; memcpy(q, &v, 16); hw(0, a, q[0], 8, true); hw(0, a + 8, q[1], 8, true); }
NO(void, handleBreak, uint8_t*, R5900Context*) NO(void, SignalException, R5900Context*, PS2Exception)
bool PS2Runtime::eeCheckpointDue(uint32_t) noexcept { return false; }
bool PS2Runtime::hasFunction(uint32_t a) const { return find(a)->a == a; }
PS2Runtime::RecompiledFunction PS2Runtime::lookupFunction(uint32_t a) { if (find(a)->a != a) abort(); return find(a)->orig; }
bool PS2Runtime::isStopRequested() const { return false; }
bool PS2Runtime::dispatchGuestBranch(uint8_t* rdram, R5900Context* ctx, uint32_t target, uint32_t, uint32_t ret, GuestBranchKind kind, const char*)
{
    const bool call = kind == GuestBranchKind::DirectCall || kind == GuestBranchKind::IndirectCall; const Fun* f = find(target);
    if (kind == GuestBranchKind::IndirectCall || kind == GuestBranchKind::IndirectJump || f->a != target) {
        stand_in(ctx, target, false); u64 q[2]; memcpy(q, &ctx->r[31], 16); ctx->pc = call ? ret : (u32)q[0]; return call;
    }
    ctx->pc = target; if (!call) { back(ctx); return false; }
    f->orig(rdram, ctx, this); back(ctx); if (ctx->pc == target) ctx->pc = ret;
    u64 got[4]; for (int i = 0; i < 4; i++) got[i] = f->need[i] & f->may[i]; after_call(ctx, got);      /* what it does not touch it has not given either */
    return ctx->pc == ret;
}
static void map(int s) { if (mmap(ram - PAD, SIZE + 2 * PAD, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED, fds[s], 0) == MAP_FAILED) { perror("mmap"); _exit(3); } }
typedef std::map<u32, std::array<u32, 1024>> Pages;
static void changed(Pages& p)                       /* pages written since map(): they are no longer the file's */
{
    static int fd = open("/proc/self/pagemap", O_RDONLY); static u64 e[SIZE / 4096]; p.clear();
    if (pread(fd, e, sizeof(e), (off_t)((uintptr_t)ram / 4096 * 8)) != sizeof(e)) { perror("pagemap"); _exit(3); }
    for (u32 i = 0; i < SIZE / 4096; i++) if ((e[i] >> 63 & 1 || e[i] >> 62 & 1) && !(e[i] >> 61 & 1)) memcpy(p[i].data(), ram + i * 4096, 4096);
}
/* one in four lies close to the one before: accesses that overlap */
static u32 pointer(void)
{
    static u32 last = 0x900000; const u32 q = rnd(); if (q % 4 == 0) return last < 0x1800000 && last >= 0x800040 ? last + ((q >> 4) % 9 - 4) * ((q >> 9) % 3 ? 16 : 4) : last;
    const u32 r = rnd(); return last = r % 16 ? 0x800000 + (r >> 4) % 0x100000 * 16 : 0x70000000u + (r >> 4) % 0x400 * 16;
}
/* BIG=1: many numbers near or above the end of the host's range (exponent 250 to 255), so that calculations have to be done again in the exact way */
static u32 huge(void) { return (rnd() & 1) << 31 | (250 + rnd() % 6) << 23 | (rnd() & 0x7FFFFF); } static bool BIG;
static u32 word(void)
{
    if (BIG && rnd() % 6 == 0) return huge();
    const u32 k = rnd() % 100; static const u32 odd[] = {0x7FFFFFFF, 0xFFFFFFFF, 0x7F800000, 0xFF800000, 0x7F7FFFFF, 0x80000000, 1, 0x80400000, 0x00800000, 0x3F800000};
    if (k < 38) return pointer(); if (k < 52) return 0; if (k < 72) return rnd() % 20; if (k < 77) return -(rnd() % 20); if (k < 94) { const float f = ((int)(rnd() % 20001) - 10000) / (float)(1 << rnd() % 12); return gm_f2b(f); }
    return k < 97 ? odd[rnd() % 10] : rnd() << 12 ^ rnd();
}
static void soup(int s)
{
    char n[32]; sprintf(n, "soup%d", s); fds[s] = memfd_create(n, 0); if (ftruncate(fds[s], SIZE + 2 * PAD)) _exit(3);
    uint8_t* m = (uint8_t*)mmap(0, SIZE + 2 * PAD, PROT_READ | PROT_WRITE, MAP_SHARED, fds[s], 0); rs = 77 + s * 1000003; for (u32 i = 0; i < SIZE + 2 * PAD; i += 4) *(u32*)(m + i) = word();
    char path[300]; sprintf(path, "%s/kh2-3ds/assets/SLPM_666.75", getenv("HOME")); int f = open(path, O_RDONLY); if (f < 0 || pread(f, m + PAD + 0x100000, 0x27a800, 0x1000) != 0x27a800) { puts("no game file"); _exit(3); } close(f); munmap(m, SIZE + 2 * PAD);
}
static void registers(const Fun& F)
{
    memset((void*)&o0, 0, sizeof(o0)); memset((LHot*)&l0, 0, sizeof(LHot)); o0.vu0_vf[0] = _mm_setr_ps(0, 0, 0, 1);
    for (int i = 1; i < 32; i++) {
        u32 v = i == 29 ? 0x1f00000 : i == 31 ? 0x100008 : i == 28 ? 0x36c000 : word(); if (i > 3 && i < 8 && rnd() % 2) v = pointer();
        u64 q[2] = {(u64)(int64_t)(int32_t)v, i == 28 || i == 29 || i == 31 ? 0 : (u64)word() << 32 | word()}; if (!(F.sxin >> i & 1) && rnd() % 5 == 0) q[0] ^= (u64)word() << 32;
        memcpy(&o0.r[i], q, 16); l0.g[i] = q[0]; l0.h_[i] = q[1];
        float x[4]; for (int k = 0; k < 4; k++) { u32 w = BIG && rnd() % 4 == 0 ? huge() : rnd() % 12 ? gm_f2b(((int)(rnd() % 20001) - 10000) / (float)(1 << rnd() % 12)) : word(); memcpy(&x[k], &w, 4); } memcpy(&o0.vu0_vf[i], x, 16); memcpy(l0.v_[i], x, 16);
    }
    for (int i = 0; i < 32; i++) { u32 w = BIG && rnd() % 4 == 0 ? huge() : rnd() % 12 ? gm_f2b(((int)(rnd() % 20001) - 10000) / (float)(1 << rnd() % 12)) : word(); memcpy(&o0.f[i], &w, 4); memcpy(&l0.f_[i], &w, 4); }
    l0.cc = rnd() & 1; o0.fcr31 = l0.cc << 23; o0.f_acc = l0.fa = 2.5f; o0.vu0_q = l0.q_ = 0.75f; float x[4] = {1.5f, -2.25f, 3.0f, 0.5f}; memcpy(&o0.vu0_acc, x, 16); memcpy(l0.a_, x, 16);
    o0.lo = l0.lo_ = 5; o0.hi = l0.hi_ = 6; o0.lo1 = l0.lo1_ = 7; o0.hi1 = l0.hi1_ = 8; o0.sa = l0.sa_ = 3; o0.pc = F.a; l0.npc = F.a;
    for (int i = 1; i < 32; i++) {                  /* junk where nobody should look */
        if (!is(F.rd, i) && !is(F.need, i) && i != 29 && i != 31) l0.g[i] = 0xDEADDEAD00000000ull + i * 77777; if (!is(F.rd, 32 + i) && !is(F.need, 32 + i)) l0.h_[i] = 0xDEADDEAD11111111ull * i;
        for (int q = 0; q < 4; q++) if (!is(F.rd, 96 + 4 * i + q) && !is(F.need, 96 + 4 * i + q)) l0.v_[i][q] = 1e9f * i;
    }
    for (int i = 0; i < 32; i++) if (!is(F.rd, 64 + i) && !is(F.need, 64 + i)) l0.f_[i] = -7e8f * i;
    if (!is(F.rd, 229) && !is(F.need, 229)) l0.cc ^= 1;
}
static u64 half(const R5900Context& c, int i, int h) { u64 q[2]; memcpy(q, &c.r[i], 16); return q[h]; }
static u32 lane(const R5900Context& c, int i, int q) { u32 x[4]; memcpy(x, &c.vu0_vf[i], 16); return x[q]; }
/* wrapped: a loop with random numbers comes up from below address 0. Ours made its host pointer from the address below 0, so at 0 it stands 256 MB behind the memory.
 * The game never does that with real numbers; such a run does not count, but a function in which it happens often is reported */
static volatile bool wrapped;
static void onsig(int s, siginfo_t* i, void*) { why = s; wrapped = s == SIGSEGV && (uintptr_t)i->si_addr - (uintptr_t)(ram + 0x10000000) < 0x8000; siglongjmp(out, 1); }
static void timer(int ms) { itimerval t = {{0, 0}, {ms / 1000, ms % 1000 * 1000}}; setitimer(ITIMER_VIRTUAL, &t, 0); }
template<class T> static int guarded(int ms, T run) { why = 0; if (sigsetjmp(out, 1)) { timer(0); _mm_setcsr(csr); return why; } timer(ms); run(); timer(0); return 0; }
struct Sum { long given, roots, ran, never, runs, astray, late, calls, stops, bad, facts, badroots, peeks, unset, live, looks, wraps, excused; };
/* functions with any number of arguments (like printf) save all argument registers on the stack, also those that nobody set: ours have other garbage in them. The same garbage can sit in
 * a register that a function saves for its caller. tools/mass_test.py marks both (SVWRITE in mass_orig.h). Such places do not count when they lie below the stack pointer of the tested
 * function, where everything is over after the return; if somebody had used the garbage before, it would still show elsewhere */
static bool garbage(u32 at, const char* who) { return at >= STACK && at < (u32)half(o0, 29, 0) && !strcmp(who, "a saved register"); }
static void worker(int id, int n, int seeds, Sum& S)
{
    Pages P, Q; long lines = 0; const bool plant = getenv("PLANT"); FILE* ran = getenv("RAN") ? fopen(getenv("RAN"), "a") : 0; char name[16];
    for (int x = id; x < nfuns; x += n) {
        const Fun& F = funs[x]; if (!F.top) continue; static const char* only = getenv("ONLY"); if (only && !strstr(only, (sprintf(name, "%x", F.a), name))) continue;
        S.roots++; int done = 0, looks = 0, wraps = 0; hit = false; long b0 = S.bad + S.facts;
        #define SAY(...) do { if (S.bad + S.facts - b0 <= 2 && lines++ < 4000) { printf("%x seed %d: ", F.a, s); printf(__VA_ARGS__); puts(""); } } while (0)
        for (int s = 0; s < seeds; s++) {
            if (plant && S.bad != b0) break;
            const int so = (x + s) % SOUPS; rs = x * 7919 + s * 104729 + 1; for (int i = 0; i < 5; i++) rnd(); registers(F); const u32 r0 = rs;
            salt = r0; hws[0].clear(); vrr = 0x3F800000u | mix(1, 2) & 0x7FFFFF; ngiven[0] = 0; old.on = false; unmark(); now = F.a; nowseed = s; map(so); o = o0; int e = guarded(30, [&] { F.orig(ram, &o, 0); }); if (e) { (e == SIGVTALRM ? S.late : S.astray)++; continue; }
            if (o.pc != 0x100008) { S.astray++; continue; }
            if (unset) { S.unset++; if (looked) { S.looks++; looks++; } continue; }
            S.runs++; done++; changed(P);
            /* is what lean_sum.py says about the function true? */
            for (int i = 1; i < 32; i++) {
                if (!is(F.may, i) && half(o, i, 0) != half(o0, i, 0)) { S.facts++; SAY("changes register %d", i); } if (!is(F.may, 32 + i) && half(o, i, 1) != half(o0, i, 1)) { S.facts++; SAY("changes high half of %d", i); }
                if (F.sxret >> i & 1 && half(o, i, 0) != (u64)(int64_t)(int32_t)half(o, i, 0)) { S.facts++; SAY("register %d is not sign extended", i); }
                for (int q = 0; q < 4; q++) if (!is(F.may, 96 + 4 * i + q) && lane(o, i, q) != lane(o0, i, q)) { S.facts++; SAY("changes vf%d.%d", i, q); }
            }
            for (int i = 0; i < 32; i++) if (!is(F.may, 64 + i) && gm_f2b(o.f[i]) != gm_f2b(o0.f[i])) { S.facts++; SAY("changes f%d", i); }
            for (int v = 0; v < (F.pauses ? 4 : 2); v++) {
                static const char* nm[] = {"fast", "junk", "fast with stops", "junk with stops"}; rs = r0 + v; every = v < 2 ? 1 << 30 : 1 + rnd() % (rnd() & 1 ? 60 : 1000); poison = v & 1; const long b1 = S.bad;
                map(so); (LHot&)l = (LHot&)l0; (R5900Context&)l = o0; l.vu0_rr = 0x3F800000u | mix(1, 2) & 0x7FFFFF; hws[1].clear(); ngiven[1] = 0; stops = 0; l.budget = every;
                e = guarded(plant ? 60 : v > 1 ? 2000 : 600, [&] {
                    (poison ? F.poison : F.fast)(); });
                S.calls++; S.stops += stops;
                if (e == SIGSEGV && wrapped) { S.wraps++; wraps++; break; }
                if (e) { S.bad++; SAY("%s: %s", nm[v], e == SIGVTALRM ? "does not end" : e == SIGABRT ? "abort" : "wild access"); continue; }
                if (hws[0] != hws[1]) { S.bad++; size_t i = 0; while (i < hws[0].size() && i < hws[1].size() && hws[0][i] == hws[1][i]) i++; const Hw no{}; const Hw &a = i < hws[0].size() ? hws[0][i] : no, &b = i < hws[1].size() ? hws[1][i] : no;
                    SAY("%s: hardware access %zu is %x %x %llx, expected %x %x %llx", nm[v], i, b.a, b.n, (long long)b.v, a.a, a.n, (long long)a.v); }
                if (ngiven[0] != ngiven[1]) { S.bad++; SAY("%s: %d calls, expected %d", nm[v], ngiven[1], ngiven[0]); }
                else for (int c = 0; c < ngiven[0] && S.bad == b1; c++) {
                    const Given &a = given[0][c], &b = given[1][c]; const u64* R = a.lib ? opq_r : ind_r; S.given++;
                    if (a.target != b.target) { S.bad++; SAY("%s: call %d goes to %x, expected %x", nm[v], c, b.target, a.target); }
                    for (int i = 1; i < 32; i++) {
                        const bool arg = i > 3 && i < 12;
                        if (is(R, i) && (i == 28 || i == 29 || i == 31 ? (u32)a.g[i] != (u32)b.g[i] : a.g[i] != b.g[i]) && !(arg && (a.dg[i] || a.g[i] == half(o0, i, 0) && !is(F.rd, i)))) { S.bad++; SAY("%s: call %d (to %x%s) gets register %d %016llx, expected %016llx", nm[v], c, a.target, a.lib ? " library" : "", i, (long long)b.g[i], (long long)a.g[i]); }
                        if (is(R, 32 + i) && a.h[i] != b.h[i] && !(arg && (a.dh[i] || a.h[i] == half(o0, i, 1) && !is(F.rd, 32 + i)))) { S.bad++; SAY("%s: call %d (to %x%s) gets high half of %d %016llx, expected %016llx", nm[v], c, a.target, a.lib ? " library" : "", i, (long long)b.h[i], (long long)a.h[i]); }
                    }
                    for (int i = 0; i < 32; i++) { const u32 x = gm_f2b(a.f[i]), y = gm_f2b(b.f[i]); if (is(R, 64 + i) && x != y && !(i > 11 && i < 20 && (a.df[i] || x == gm_f2b(o0.f[i]) && !is(F.rd, 64 + i)))) { S.bad++; SAY("%s: call %d gets f%d %08x, expected %08x", nm[v], c, i, y, x); } }
                }
                changed(Q); map(so);
                for (int k = 0; k < 2; k++) for (auto& pg : k ? Q : P) {
                    auto& other = k ? P : Q; auto it = other.find(pg.first); if (k && it != other.end()) continue;
                    const u32* a = pg.second.data(); const u32* b = it != other.end() ? it->second.data() : (const u32*)(ram + pg.first * 4096);
                    for (int w = 0; w < 1024; w++) if (a[w] != b[w]) { static const char* all = getenv("ALL"); if (all) { printf("%x seed %d %s: memory %x: %08x, expected %08x\n", F.a, s, nm[v], pg.first * 4096 + w * 4, k ? a[w] : b[w], k ? b[w] : a[w]); continue; } const u32 is_ = k ? a[w] : b[w], want = k ? b[w] : a[w], at = pg.first * 4096 + w * 4;
                        { const int n0 = ngiven[0]; const R5900Context oo = o; auto hk = hws[0]; mass_w = at; mass_who = "nobody"; hws[0].clear(); vrr = 0x3F800000u | mix(1, 2) & 0x7FFFFF; ngiven[0] = 0; old.on = false; unmark(); map(so); o = o0; guarded(30, [&] { F.orig(ram, &o, 0); }); mass_w = 0; map(so); o = oo; ngiven[0] = n0; hws[0] = hk; }
                        if (garbage(at, mass_who)) { S.excused++; continue; } S.bad++;
                        SAY("%s: memory %x is %08x, expected %08x, written by %s", nm[v], at, is_, want, mass_who); goto regs; }
                }
            regs:
                for (int i = 1; i < 32; i++) {
                    if (is(F.need, i) && half(o, i, 0) != l.g[i]) { S.bad++; SAY("%s: register %d is %016llx, expected %016llx", nm[v], i, (long long)l.g[i], (long long)half(o, i, 0)); }
                    if (is(F.need, 32 + i) && half(o, i, 1) != l.h_[i]) { S.bad++; SAY("%s: high half of %d", nm[v], i); }
                    for (int q = 0; q < 4; q++) if (is(F.need, 96 + 4 * i + q) && lane(o, i, q) != gm_f2b(l.v_[i][q])) { S.bad++; SAY("%s: vf%d.%d is %08x, expected %08x", nm[v], i, q, gm_f2b(l.v_[i][q]), lane(o, i, q)); }
                }
                for (int i = 0; i < 32; i++) if (is(F.need, 64 + i) && gm_f2b(o.f[i]) != gm_f2b(l.f_[i])) { S.bad++; SAY("%s: f%d is %08x, expected %08x", nm[v], i, gm_f2b(l.f_[i]), gm_f2b(o.f[i])); }
                if (is(F.need, 229) && (o.fcr31 >> 23 & 1) != l.cc) { S.bad++; SAY("%s: float condition", nm[v]); }
            }
        }
        if (plant && hit) { fprintf(ran, "%x hit\n", F.a); fflush(ran); }
        if (done) { S.ran++; if (ran) { fprintf(ran, "%x %d\n", F.a, done); fflush(ran); } } else S.never++;
        /* random pointers hit the stack now and then; a function that needs such a place does it in every run */
        if (wraps > 2 && wraps * 10 > done) { S.bad++; const int s = 0; SAY("comes up from below address 0 in %d runs of %d", wraps, done); }
        if (looks > 2 && looks * 10 > done) { S.live++; const int s = 0; SAY("looks at saved registers of a running function in %d runs of %d", looks, looks + done); }
        if (S.bad + S.facts != b0) S.badroots++;
    }
    for (auto& p : peeks) { printf("PEEK %s%s\n", p.first.c_str(), p.second.c_str()); S.peeks++; }
}
/* SENS (file: function, register) checks the test itself: does the original's result depend on this register at all? The same comparison as in worker(), but the original against itself
 * with that register changed. A planted fault that worker() did not notice while this one sees a difference would be a hole in the test */
static void sensitive(int id, int n, int seeds)
{
    FILE* f = fopen(getenv("SENS"), "r"); u32 a; int reg, k = 0; Pages P, Q; static R5900Context o1; static Given g1[GIVEN];
    while (fscanf(f, "%x %d", &a, &reg) == 2) {
        if (k++ % n != id) continue; const Fun& F = *find(a); const int x = &F - funs; int runs = 0, diff = 0, wild = 0;
        for (int s = 0; s < seeds; s++) {
            const int so = (x + s) % SOUPS; rs = x * 7919 + s * 104729 + 1; for (int i = 0; i < 5; i++) rnd(); registers(F); salt = rs;
            ngiven[0] = 0; old.on = false; unmark(); map(so); o = o0; if (guarded(30, [&] { F.orig(ram, &o, 0); }) || o.pc != 0x100008 || unset) continue;
            changed(P); o1 = o; const int n1 = ngiven[0]; memcpy(g1, given[0], n1 * sizeof(Given)); runs++;
            ngiven[0] = 0; old.on = false; unmark(); map(so); o = o0; const u32 junk = (77777 + a) & ~15u; if (reg < 32) { u64 q = junk; memcpy(&o.r[reg], &q, 8); } else o.f[reg - 64] = (float)junk;
            if (guarded(30, [&] { F.orig(ram, &o, 0); }) || o.pc != 0x100008) { wild++; continue; } bool d = ngiven[0] != n1; changed(Q); map(so);      /* wild: an address that no PS2 accepts */
            for (int c = 0; c < n1 && !d; c++) {
                const Given &p = g1[c], &q = given[0][c]; const u64* R = p.lib ? opq_r : ind_r; d = p.target != q.target;
                for (int i = 1; i < 32; i++) { const bool arg = i > 3 && i < 12; if (i != 29 && is(R, i) && p.g[i] != q.g[i] && !(arg && (p.dg[i] || p.g[i] == half(o0, i, 0) && !is(F.rd, i)))) d = true; }
                for (int i = 0; i < 32; i++) { const u32 u = gm_f2b(p.f[i]), v = gm_f2b(q.f[i]); if (is(R, 64 + i) && u != v && !(i > 11 && i < 20 && (p.df[i] || u == gm_f2b(o0.f[i]) && !is(F.rd, 64 + i)))) d = true; }
            }
            for (int i = 1; i < 32 && !d; i++) { if (i != reg && is(F.need, i) && half(o1, i, 0) != half(o, i, 0)) d = true; if (is(F.need, 32 + i) && half(o1, i, 1) != half(o, i, 1)) d = true; for (int q = 0; q < 4; q++) if (is(F.need, 96 + 4 * i + q) && lane(o1, i, q) != lane(o, i, q)) d = true; }
            for (int i = 0; i < 32 && !d; i++) if (i + 64 != reg && is(F.need, 64 + i) && gm_f2b(o1.f[i]) != gm_f2b(o.f[i])) d = true;
            for (int k = 0; k < 2 && !d; k++) for (auto& pg : k ? Q : P) { auto& other = k ? P : Q; auto it = other.find(pg.first); if (memcmp(pg.second.data(), it != other.end() ? (const void*)it->second.data() : ram + pg.first * 4096, 4096)) d = true; }
            diff += d;
        }
        printf("SENS %x %d: %d of %d runs differ, %d went astray\n", a, reg, diff, runs, wild);
    }
}
int main(int argc, char** argv)
{
    const int seeds = argc > 1 ? atoi(argv[1]) : 20, W = getenv("ONE") ? 1 : 15; setvbuf(stdout, 0, _IOLBF, 0); BIG = getenv("BIG"); _mm_setcsr(_mm_getcsr() | 0xE040); csr = _mm_getcsr(); for (int s = 0; s < SOUPS; s++) soup(s);
    if (mmap(&l, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) return 3; new (&l) LCtx();
    Sum* T = (Sum*)mmap(0, W * sizeof(Sum), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); int crashed = 0;
    for (int i = 0; i < W; i++) if (!fork()) {
        static uint8_t st[1 << 16]; stack_t ss = {st, 0, sizeof(st)}; sigaltstack(&ss, 0); struct sigaction a = {}; a.sa_sigaction = onsig; a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER; for (int s : {SIGSEGV, SIGBUS, SIGABRT, SIGVTALRM, SIGFPE, SIGILL}) sigaction(s, &a, 0);
        if (getenv("SENS")) sensitive(i, W, seeds); else worker(i, W, seeds, T[i]); fflush(stdout); _exit(0);
    }
    for (int i = 0; i < W; i++) { int st; wait(&st); if (!WIFEXITED(st) || WEXITSTATUS(st)) crashed++; }
    Sum S = {}; for (int i = 0; i < W; i++) for (size_t k = 0; k < sizeof(Sum) / sizeof(long); k++) ((long*)&S)[k] += ((long*)&T[i])[k];
    printf("%ld functions tested, %ld of them ran through at least once, %ld never; %ld runs that count (%ld went astray, %ld too long, %ld used a stack variable that was never set, %ld came up from below address 0)\n", S.roots, S.ran, S.never, S.runs, S.astray, S.late, S.unset, S.wraps);
    printf("%ld functions look at saved registers of a running function; by chance, through random pointers, in %ld runs\n", S.live, S.looks);
    printf("%ld calls of a stand-in with equal arguments\n", S.given);
    printf("%ld words of garbage on the finished stack not counted\n", S.excused); printf("%ld runs of our code, %ld stops at safe points: %ld differences; %ld wrong facts; in %ld functions%s\n", S.calls, S.stops, S.bad, S.facts, S.badroots, crashed ? "; A WORKER DIED" : ""); return S.bad || S.facts || S.live || crashed;
}
