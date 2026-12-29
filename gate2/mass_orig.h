/* PS2Recomp's text of many functions, for tools/mass_test.py. The runtime parts are in mass_test.cpp */
#include "ps2_runtime_macros.h"
#include "ee_ops.h"
#include <stdlib.h>
void mass_library(R5900Context* ctx, const char* name); void mass_syscall(R5900Context* ctx);
void mass_vrnext(R5900Context* ctx, int r, int lanes); void mass_vrget(R5900Context* ctx, int r, int lanes); void mass_vrinit(R5900Context* ctx, int r, int lane); void mass_vrxor(R5900Context* ctx, int r, int lane); void mass_slot(R5900Context* ctx, int at, int size, const char* f); void mass_frame(R5900Context* ctx, const char* f);
static __m128i ftoi_sat(__m128 v)                  /* PS2Recomp's float to integer fault corrected, as in orig.cpp */
{
    float f[4]; int32_t r[4]; memcpy(f, &v, 16);
    for (int i = 0; i < 4; i++) { uint32_t b; memcpy(&b, &f[i], 4); r[i] = (b & 0x7FFFFFFFu) >= 0x4F000000u ? (b >> 31 ? INT32_MIN : INT32_MAX) : (int32_t)f[i]; }
    __m128i o; memcpy(&o, r, 16); return o;
}
#define _mm_cvttps_epi32(v) ftoi_sat(v)
static inline __m128 mm(__m128 a, __m128 b, int max) { float x[4], y[4]; memcpy(x, &a, 16); memcpy(y, &b, 16); for (int i = 0; i < 4; i++) if (!(max ? x[i] > y[i] : x[i] < y[i])) memcpy(&x[i], &y[i], 4); __m128 r; memcpy(&r, x, 16); return r; }      /* the PC's own make numbers below 1e-38 zero */
#define _mm_max_ps(a, b) mm(a, b, 1)
#define _mm_min_ps(a, b) mm(a, b, 0)
static inline int32_t cvtw_sat(float f) { uint32_t b; memcpy(&b, &f, 4); return (b & 0x7FFFFFFFu) >= 0x4F000000u ? (b >> 31 ? INT32_MIN : INT32_MAX) : (int32_t)f; }      /* the same fault in the scalar one */
#undef FPU_CVT_W_S
#define FPU_CVT_W_S(a) cvtw_sat(a)
/* A run counts only if every address is one the PS2 itself accepts: inside the 32 MB and aligned (LQ and SQ drop the low bits themselves).
 * Everything else ends the run: random registers make many addresses that the game never makes. */
/* The scratchpad (0x70000000) is one more valid place. Ours puts it into the first 16 KB, which belong to the PS2's kernel (lean_rt.h); so does this. */
/* 0x1E80000..0x1EDFFFF is off limits: with random numbers a search through a table can go on through all of memory, and must not get to the stack, where registers are saved. */
#define GOOD_AT(a) if (a - 0x70000000u < 0x4000u) a &= 0x3FFFu; else if (a >= 0x2000000u || a - 0x1E80000u < 0x60000u) abort()
template<int N> static inline uint32_t good(uint32_t a) { GOOD_AT(a); if (N < 16 && (a & (N - 1))) abort(); return a; }
/* our code turns the base register into a pointer: it, too, must be an address (written down as an assumption in lean_rt.h) */
/* Registers saved on the stack: our code keeps them in host variables, and so does this one (shadow), so that the memory must be the same everywhere.
 * That is right as long as nobody else reads those places; mass_peek writes down who does */
extern uint32_t mass_w; extern const char* mass_who; extern const char *saved[], *pend[]; extern uint32_t shadow[]; enum { STACK = 0x1E00000, STACKN = 0x110000 }; void mass_peek(uint32_t w, const char* f); void mass_live(uint32_t w); void mass_over(uint32_t w, const char* f);
template<class T, int N, bool SP = false> static inline T rd(uint8_t* m, uint32_t a, const char* f)
{
    a = good<N>(a); if (N == 16) a &= ~15u; T v;
    memcpy(&v, m + a, N);
    if (a - STACK < STACKN) for (int i = 0; i < N; i += 4)
    {
        const uint32_t w = (a - STACK + i) >> 2; const int n = N < 4 ? N : 4;
        if (SP && pend[w] == f) { if (saved[w] == f) memcpy((uint8_t*)&v + i, (uint8_t*)shadow + (a - STACK) + i, n); else memset((uint8_t*)&v + i, 0, n); }      /* its own place; 0 if never set, as in ours (on the PS2: whatever was left there) */
        else if (saved[w]) mass_peek(w, f);
    }
    return v;
}
template<class T, int N, bool SP = false> static inline void wr(uint8_t* m, uint32_t a, T v, const char* f)
{
    a = good<N>(a); if (N == 16) a &= ~15u;
    if (a - STACK < STACKN) {
        const uint32_t w = (a - STACK) >> 2; const bool s = SP && pend[w] == f; if (s && N < 4 && saved[w] != f) shadow[w] = 0; for (int i = 0; i < N; i += 4) { if (!s && saved[w + i / 4]) mass_over(w + i / 4, f); saved[w + i / 4] = s ? f : 0; if (s) mass_live(w + i / 4); }
        if (s) { memcpy((uint8_t*)shadow + (a - STACK), &v, N); return; }
    }
    if (__builtin_expect(mass_w - a < (uint32_t)N, 0)) mass_who = f;      /* really written, not only kept aside */
    memcpy(m + a, &v, N);
}
static inline uint32_t BASE(uint32_t a) { const uint32_t b = a; GOOD_AT(a); return b; }
#undef READ8
#undef WRITE8
#define READ8(a) rd<uint8_t, 1>(rdram, (uint32_t)(a), __func__)
#define WRITE8(a, v) wr<uint8_t, 1>(rdram, (uint32_t)(a), (uint8_t)(v), __func__)
#undef READ16
#undef WRITE16
#define READ16(a) rd<uint16_t, 2>(rdram, (uint32_t)(a), __func__)
#define WRITE16(a, v) wr<uint16_t, 2>(rdram, (uint32_t)(a), (uint16_t)(v), __func__)
#undef READ32
#undef WRITE32
#define READ32(a) rd<uint32_t, 4>(rdram, (uint32_t)(a), __func__)
#define WRITE32(a, v) wr<uint32_t, 4>(rdram, (uint32_t)(a), (uint32_t)(v), __func__)
#undef READ64
#undef WRITE64
#define READ64(a) rd<uint64_t, 8>(rdram, (uint32_t)(a), __func__)
#define WRITE64(a, v) wr<uint64_t, 8>(rdram, (uint32_t)(a), (uint64_t)(v), __func__)
#undef READ128
#undef WRITE128
#define READ128(a) rd<__m128i, 16>(rdram, (uint32_t)(a), __func__)
#define WRITE128(a, v) wr<__m128i, 16>(rdram, (uint32_t)(a), (__m128i)(v), __func__)
/* right at the stack pointer (or the frame pointer): the only ones that can be the saving and loading of registers */
#define SPREAD8(a) rd<uint8_t, 1, true>(rdram, (uint32_t)(a), __func__)
#define SPWRITE8(a, v) wr<uint8_t, 1, true>(rdram, (uint32_t)(a), (uint8_t)(v), __func__)
#define SPREAD16(a) rd<uint16_t, 2, true>(rdram, (uint32_t)(a), __func__)
#define SPWRITE16(a, v) wr<uint16_t, 2, true>(rdram, (uint32_t)(a), (uint16_t)(v), __func__)
#define SPREAD32(a) rd<uint32_t, 4, true>(rdram, (uint32_t)(a), __func__)
#define SPWRITE32(a, v) wr<uint32_t, 4, true>(rdram, (uint32_t)(a), (uint32_t)(v), __func__)
#define SPREAD64(a) rd<uint64_t, 8, true>(rdram, (uint32_t)(a), __func__)
#define SPWRITE64(a, v) wr<uint64_t, 8, true>(rdram, (uint32_t)(a), (uint64_t)(v), __func__)
#define SPREAD128(a) rd<__m128i, 16, true>(rdram, (uint32_t)(a), __func__)
#define SPWRITE128(a, v) wr<__m128i, 16, true>(rdram, (uint32_t)(a), (__m128i)(v), __func__)
/* a register of the caller is saved there: it may hold garbage (see garbage in mass_test.cpp) */
#define SVWRITE_(W, a, v) do { const char* k_ = mass_who; mass_who = 0; W(a, v); mass_who = mass_who ? "a saved register" : k_; } while (0)
#define SVWRITE64 SVWRITE_
#define SVWRITE128 SVWRITE_
#include "orig.h"
