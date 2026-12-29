/* Runtime header for the C++ that tools/lean.py writes. Needs the host to run floats with rounding toward zero and with denormals
 * flushed to zero (gm_float_mode), as the PS2 does; the 3DS starts threads that way.
 * GM_LOCALS 1: registers in local variables. 0: registers in the context, big helpers out of line (small code).
 * GM_NOCHECK 1: no test for PS2 floats above the IEEE range (exponent 255). Not exact, only to measure what the test costs. */
#pragma once
#include "ps2_runtime_macros.h"                    /* PS2Recomp's context, slow float paths and rare vector operations */
#include "ee_ops.h"                               /* instructions PS2Recomp has wrong (tools/fix_ops.py) */
#ifndef GM_LOCALS
#define GM_LOCALS 1
#endif
#ifndef GM_NOCHECK
#define GM_NOCHECK 0
#endif
#define GM_IN static inline __attribute__((always_inline))
#define GM_UNLIKELY(x) __builtin_expect(!!(x), 0)
#if GM_LOCALS
#define GM_BIG GM_IN
#else
#define GM_BIG static __attribute__((noinline))
#endif

/* Registers the translated code uses most come first: small offsets are cheap on the ARM11. */
struct LHot {
    uint64_t g[32];                                /* low 64 bits */
    float f_[32];
    uint32_t npc; int32_t budget;                  /* cycles left until the scheduler must look (safe point) */
    uint32_t fc, cc; float fa, q_;                 /* cc: the float condition, bit 23 of fcr31; fc: the other bits */
    uint64_t lo_, hi_, lo1_, hi1_; uint32_t sa_;
    float a_[4], v_[32][4];
    uint64_t h_[32];                               /* high 64 bits, only vector and multimedia code */
    uint32_t vu0_rr;                               /* VU0's random number register */
};
struct LCtx : LHot, R5900Context {};
typedef struct V4 { float x, y, z, w; } V4;
/* The fast form (GM_FIXED): the 32 MB and the registers sit at fixed addresses, both an immediate operand on the ARM. They need no host register and
 * are not handed from function to function. The app must get exactly these addresses (32 KB free on both sides of the 32 MB) or refuse to start. */
#ifdef __3DS__
#define GM_RAM 0x0A000000u
#define GM_CTX 0x09F00000u
#else
#define GM_RAM 0x68000000u
#define GM_CTX 0x67F00000u
#endif
#define GM_FIXED_AT uint8_t* const rdram = (uint8_t*)GM_RAM; LCtx* const ctx = (LCtx*)GM_CTX;
typedef uint32_t __attribute__((may_alias)) gm_u32; typedef uint64_t __attribute__((may_alias)) gm_u64;
typedef uint16_t __attribute__((may_alias)) gm_u16; typedef float __attribute__((may_alias)) gm_f32;

#if GM_LOCALS
#define DG(n) uint64_t g##n;
#define DH(n) uint64_t h##n;
#define DF(n) float f##n;
#define DV(n, l) float v##n##_##l;
#define DA(l) float a_##l;
#define DSG(n) uint64_t sg##n;                    /* what a saved register held at the start of the function */
#define DSH(n) uint64_t sh##n;
#define DSF(n) float sf##n;
#define SG(n) sg##n
#define SH(n) sh##n
#define SF(n) sf##n
#define WSG(n) sg##n
#define WSH(n) sh##n
#define WSF(n) sf##n
#define DFC uint32_t gm_fc
#define DCC uint32_t gm_cc
#define DFA float gm_fa
#define DQ float gm_q
#define DLO uint64_t gm_lo
#define DHI uint64_t gm_hi
#define DLO1 uint64_t gm_lo1
#define DHI1 uint64_t gm_hi1
#define DSA uint32_t gm_sa
#define G(n) g##n
#define H(n) h##n
#define F(n) f##n
#define V(n, l) v##n##_##l
#define A(l) a_##l
#define FC gm_fc
#define CC gm_cc
#define FA gm_fa
#define Q gm_q
#define LO gm_lo
#define HI gm_hi
#define LO1 gm_lo1
#define HI1 gm_hi1
#define SA gm_sa
#define GM_MV(x) x
#else
#define DG(n)
#define DH(n)
#define DF(n)
#define DV(n, l)
#define DA(l)
#define DFC
#define DCC
#define DFA
#define DQ
#define DLO
#define DHI
#define DLO1
#define DHI1
#define DSA
#define G(n) ctx->g[n]
#define H(n) ctx->h_[n]
#define F(n) ctx->f_[n]
#define V(n, l) ctx->v_[n][l]
#define A(l) ctx->a_[l]
#define FC ctx->fc
#define CC ctx->cc
#define FA ctx->fa
#define Q ctx->q_
#define LO ctx->lo_
#define HI ctx->hi_
#define LO1 ctx->lo1_
#define HI1 ctx->hi1_
#define SA ctx->sa_
#define GM_MV(x)
#endif
#define LDG(n) GM_MV(g##n = ctx->g[n];)
#define LDH(n) GM_MV(h##n = ctx->h_[n];)
#define LDF(n) GM_MV(f##n = ctx->f_[n];)
#define LDV(n, l) GM_MV(v##n##_##l = ctx->v_[n][l];)
#define LDA(l) GM_MV(a_##l = ctx->a_[l];)
#define LDFC GM_MV(gm_fc = ctx->fc)
#define LDCC GM_MV(gm_cc = ctx->cc)
#define LDFA GM_MV(gm_fa = ctx->fa)
#define LDQ GM_MV(gm_q = ctx->q_)
#define LDLO GM_MV(gm_lo = ctx->lo_)
#define LDHI GM_MV(gm_hi = ctx->hi_)
#define LDLO1 GM_MV(gm_lo1 = ctx->lo1_)
#define LDHI1 GM_MV(gm_hi1 = ctx->hi1_)
#define LDSA GM_MV(gm_sa = ctx->sa_)
#define STG(n) GM_MV(ctx->g[n] = g##n;)
#define STH(n) GM_MV(ctx->h_[n] = h##n;)
#define STF(n) GM_MV(ctx->f_[n] = f##n;)
#define STV(n, l) GM_MV(ctx->v_[n][l] = v##n##_##l;)
#define STA(l) GM_MV(ctx->a_[l] = a_##l;)
#define STFC GM_MV(ctx->fc = gm_fc)
#define STCC GM_MV(ctx->cc = gm_cc)
#define STFA GM_MV(ctx->fa = gm_fa)
#define STQ GM_MV(ctx->q_ = gm_q)
#define STLO GM_MV(ctx->lo_ = gm_lo)
#define STHI GM_MV(ctx->hi_ = gm_hi)
#define STLO1 GM_MV(ctx->lo1_ = gm_lo1)
#define STHI1 GM_MV(ctx->hi1_ = gm_hi1)
#define STSA GM_MV(ctx->sa_ = gm_sa)
#define WG(n) G(n)
#define WH(n) H(n)
#define WF(n) F(n)
#define WV(n, l) V(n, l)
#define WA(l) A(l)
#define WFC FC
#define WCC CC
#define WFA FA
#define WQ Q
#define WLO LO
#define WHI HI
#define WLO1 LO1
#define WHI1 HI1
#define WSA SA
#define PC ctx->npc

GM_IN uint32_t gm_f2b(float f) { return std::bit_cast<uint32_t>(f); }
GM_IN float gm_b2f(uint32_t b) { return std::bit_cast<float>(b); }
#define GM_U32(r) ((uint32_t)(r))
#define GM_S32(r) ((int32_t)(uint32_t)(r))
#define GM_U64(r) (r)
#define GM_S64(r) ((int64_t)(r))
#define GM_SETS32(d, v) ((d) = (uint64_t)(int64_t)(int32_t)(v))
#define GM_SETZ32(d, v) ((d) = (uint32_t)(v))
#define GM_SETU64(d, v) ((d) = (uint64_t)(v))
#define GM_NONE(v) ((void)(v))
#define GM_VEC(lo, hi) _mm_set_epi64x((int64_t)(hi), (int64_t)(lo))
#define GM_SETVEC(l, h, v) do { const __m128i t_ = (v); uint64_t p_[2]; memcpy(p_, &t_, 16); (l) = p_[0]; (h) = p_[1]; } while (0)
#define GM_PMFHL(l, h, l1, h1, kind) (ctx->lo = (l), ctx->hi = (h), ctx->lo1 = (l1), ctx->hi1 = (h1), PS2_PMFHL_##kind(ctx))      /* PS2Recomp's own, on its own registers */
#define GM_GETV(x, y, z, w) _mm_setr_ps(x, y, z, w)
#define GM_PUTV(x, y, z, w, v) do { const __m128 t_ = (v); float p_[4]; memcpy(p_, &t_, 16); (x) = p_[0]; (y) = p_[1]; (z) = p_[2]; (w) = p_[3]; } while (0)

/* Memory. Main RAM is 0-0x01FFFFFF, seen again at 0x20000000 (uncached). Any other address bit: scratchpad, hardware registers, BIOS. */
#define GM_SPECIAL(a) GM_UNLIKELY((a) & 0xDE000000u)
#define GM_OFF(a) ((a) & ~0x20000000u)
uint64_t gm_slow_read(LCtx* ctx, uint32_t a, unsigned n); void gm_slow_write(LCtx* ctx, uint32_t a, uint64_t v, unsigned n);
#define gm_slow_Load8(m, c, a) ((uint8_t)gm_slow_read(c, a, 1))      /* addresses known to be hardware registers */
#define gm_slow_Load16(m, c, a) ((uint16_t)gm_slow_read(c, a, 2))
#define gm_slow_Load128(m, c, a) ({ const uint32_t s_a = a; const uint64_t s_l = gm_slow_read(c, s_a, 8), s_h = gm_slow_read(c, s_a + 8, 8); GM_VEC(s_l, s_h); })
#define gm_slow_Store8(m, c, a, v) gm_slow_write(c, a, (uint8_t)(v), 1)
#define gm_slow_Store16(m, c, a, v) gm_slow_write(c, a, (uint16_t)(v), 2)
#define gm_slow_Load32(m, c, a) ((uint32_t)gm_slow_read(c, a, 4))
#define gm_slow_Load64(m, c, a) gm_slow_read(c, a, 8)
#define gm_slow_Store32(m, c, a, v) gm_slow_write(c, a, v, 4)
#define gm_slow_Store64(m, c, a, v) gm_slow_write(c, a, v, 8)
#define gm_slow_Store128(m, c, a, v) do { const uint32_t s_a = a; uint64_t s_l, s_h; GM_SETVEC(s_l, s_h, v); gm_slow_write(c, s_a, s_l, 8); gm_slow_write(c, s_a + 8, s_h, 8); } while (0)
/* GM_WATCHHW (measuring only, gate4): writes down which place in the game reached a hardware register through an ordinary access: the fast form for the 3DS would go wrong there (tools/hw_scan.py) */
#if defined(GM_WATCHHW) && defined(GM_CHECKED)
void gm_hw_from(uint32_t a, void* from);
#define GM_SPECIAL_(a) (GM_SPECIAL(a) && (((a) >> 28 == 1 || (a) >> 28 == 0xB) ? gm_hw_from(a, __builtin_return_address(0)) : (void)0, true))
#else
#define GM_SPECIAL_(a) GM_SPECIAL(a)
#endif
GM_BIG uint32_t gm_r8(uint8_t* m, LCtx* c, uint32_t a) { return GM_SPECIAL_(a) ? (uint8_t)gm_slow_read(c, a, 1) : m[GM_OFF(a)]; }
GM_BIG uint32_t gm_r16(uint8_t* m, LCtx* c, uint32_t a) { return GM_SPECIAL_(a) ? (uint16_t)gm_slow_read(c, a, 2) : *(gm_u16*)(m + GM_OFF(a)); }
GM_BIG uint32_t gm_r32(uint8_t* m, LCtx* c, uint32_t a) { return GM_SPECIAL_(a) ? (uint32_t)gm_slow_read(c, a, 4) : *(gm_u32*)(m + GM_OFF(a)); }
GM_BIG uint64_t gm_r64(uint8_t* m, LCtx* c, uint32_t a) { return GM_SPECIAL_(a) ? gm_slow_read(c, a, 8) : *(gm_u64*)(m + GM_OFF(a)); }
GM_BIG float gm_rf(uint8_t* m, LCtx* c, uint32_t a) { return GM_SPECIAL_(a) ? gm_b2f((uint32_t)gm_slow_read(c, a, 4)) : *(gm_f32*)(m + GM_OFF(a)); }
GM_BIG void gm_w8(uint8_t* m, LCtx* c, uint32_t a, uint32_t v) { if (GM_SPECIAL_(a)) gm_slow_write(c, a, v, 1); else m[GM_OFF(a)] = (uint8_t)v; }
GM_BIG void gm_w16(uint8_t* m, LCtx* c, uint32_t a, uint32_t v) { if (GM_SPECIAL_(a)) gm_slow_write(c, a, v, 2); else *(gm_u16*)(m + GM_OFF(a)) = (uint16_t)v; }
GM_BIG void gm_w32(uint8_t* m, LCtx* c, uint32_t a, uint32_t v) { if (GM_SPECIAL_(a)) gm_slow_write(c, a, v, 4); else *(gm_u32*)(m + GM_OFF(a)) = v; }
GM_BIG void gm_w64(uint8_t* m, LCtx* c, uint32_t a, uint64_t v) { if (GM_SPECIAL_(a)) gm_slow_write(c, a, v, 8); else *(gm_u64*)(m + GM_OFF(a)) = v; }
GM_BIG void gm_wf(uint8_t* m, LCtx* c, uint32_t a, float v) { if (GM_SPECIAL_(a)) gm_slow_write(c, a, gm_f2b(v), 4); else *(gm_f32*)(m + GM_OFF(a)) = v; }
GM_BIG V4 gm_rv(uint8_t* m, LCtx* c, uint32_t a)
{
    a &= ~15u;
    if (GM_SPECIAL_(a)) { const uint64_t l = gm_slow_read(c, a, 8), h = gm_slow_read(c, a + 8, 8); return {gm_b2f((uint32_t)l), gm_b2f((uint32_t)(l >> 32)), gm_b2f((uint32_t)h), gm_b2f((uint32_t)(h >> 32))}; }
    const gm_f32* p = (const gm_f32*)(m + GM_OFF(a)); return {p[0], p[1], p[2], p[3]};
}
GM_BIG void gm_wv(uint8_t* m, LCtx* c, uint32_t a, float x, float y, float z, float w)
{
    a &= ~15u;
    if (GM_SPECIAL_(a)) { gm_slow_write(c, a, gm_f2b(x) | (uint64_t)gm_f2b(y) << 32, 8); gm_slow_write(c, a + 8, gm_f2b(z) | (uint64_t)gm_f2b(w) << 32, 8); return; }
    gm_f32* p = (gm_f32*)(m + GM_OFF(a)); p[0] = x; p[1] = y; p[2] = z; p[3] = w;
}
#undef READ8
#undef READ16
#undef READ32
#undef READ64
#undef READ128
#undef WRITE8
#undef WRITE16
#undef WRITE32
#undef WRITE64
#undef WRITE128
#define READ8(a) gm_r8(rdram, ctx, a)
#define READ16(a) gm_r16(rdram, ctx, a)
#define READ32(a) gm_r32(rdram, ctx, a)
#define READ64(a) gm_r64(rdram, ctx, a)
#define READ128(a) ({ const uint32_t q_a = (a) & ~15u; const uint64_t q_l = gm_r64(rdram, ctx, q_a), q_h = gm_r64(rdram, ctx, q_a + 8); GM_VEC(q_l, q_h); })
#define WRITE8(a, v) gm_w8(rdram, ctx, a, v)
#define WRITE16(a, v) gm_w16(rdram, ctx, a, v)
#define WRITE32(a, v) gm_w32(rdram, ctx, a, v)
#define WRITE64(a, v) gm_w64(rdram, ctx, a, v)
#define WRITE128(a, v) do { const uint32_t q_a = (a) & ~15u; uint64_t q_l, q_h; GM_SETVEC(q_l, q_h, v); gm_w64(rdram, ctx, q_a, q_l); gm_w64(rdram, ctx, q_a + 8, q_h); } while (0)
#define GM_LF(a) gm_rf(rdram, ctx, a)
#define GM_SF(a, v) gm_wf(rdram, ctx, a, v)
#define GM_LQV(d0, d1, d2, d3, a) do { const V4 r_ = gm_rv(rdram, ctx, a); (d0) = r_.x; (d1) = r_.y; (d2) = r_.z; (d3) = r_.w; } while (0)
#define GM_SQV(a, x, y, z, w) gm_wv(rdram, ctx, a, x, y, z, w)
#define GM_LQ(l, h, a) do { const uint32_t q_a = (a) & ~15u; (l) = gm_r64(rdram, ctx, q_a); (h) = gm_r64(rdram, ctx, q_a + 8); } while (0)
#define GM_SQ(a, l, h) do { const uint32_t q_a = (a) & ~15u; gm_w64(rdram, ctx, q_a, l); gm_w64(rdram, ctx, q_a + 8, h); } while (0)
#define GM_QMF(l, h, x, y, z, w) do { (l) = gm_f2b(x) | (uint64_t)gm_f2b(y) << 32; (h) = gm_f2b(z) | (uint64_t)gm_f2b(w) << 32; } while (0)
#define GM_QML(l, x, y) ((l) = gm_f2b(x) | (uint64_t)gm_f2b(y) << 32)
#define GM_QMT(x, y, z, w, l, h) do { (x) = gm_b2f((uint32_t)(l)); (y) = gm_b2f((uint32_t)((l) >> 32)); (z) = gm_b2f((uint32_t)(h)); (w) = gm_b2f((uint32_t)((h) >> 32)); } while (0)

__attribute__((const, cold)) uint8_t* gm_host(uint32_t a);
#ifdef __3DS__
/* gate2/keep.s: these change only their result, so the normal way through a function has nothing to save for them */
GM_IN uint8_t* gm_host_far(uint32_t a) { register uint32_t r asm("r0") = a; asm("push {lr}\n\tbl gm_host_k\n\tpop {lr}" : "+r"(r) : : "cc"); return (uint8_t*)r; }
#define GM_FAR "push {lr}\n\tbl gm_float_k\n\tpop {lr}"
GM_IN float gm_far2(unsigned op, float a, float b)
{
    register uint32_t o asm("r0") = op; register float x asm("s0") = a, y asm("s1") = b;
    asm(GM_FAR : "+t"(x) : "r"(o), "t"(y) : "cc", "vfpcc"); return x;
}
#else
#define gm_host_far(a) gm_host(a)
GM_IN float gm_far2(unsigned op, float a, float b) { return op == 0 ? ps2_fadd_slow(a, b) : op == 1 ? ps2_fsub_slow(a, b) : op == 2 ? ps2_fmul_slow(a, b) : ps2_fdiv_slow(a, b); }
#endif
/* Floats. The result of a sum or product is exact unless its exponent is 255 (that also finds operands with exponent 255). */
GM_IN bool gm_big(float r) { return !GM_NOCHECK && (gm_f2b(r) << 1) >= 0xFF000000u; }
GM_IN float gm_add(float a, float b) { const float r = a + b; return GM_UNLIKELY(gm_big(r)) ? gm_far2(0, a, b) : r; }
GM_IN float gm_sub(float a, float b) { const float r = a - b; return GM_UNLIKELY(gm_big(r)) ? gm_far2(1, a, b) : r; }
GM_IN float gm_mul(float a, float b) { const float r = a * b; return GM_UNLIKELY(gm_big(r)) ? gm_far2(2, a, b) : r; }
GM_IN float gm_div(float a, float b)
{
    const float r = a / b;                          /* the divisor must be an ordinary number: exponent 0 or 255 goes the slow way */
    return GM_UNLIKELY((gm_f2b(b) << 1) - 0x01000000u >= 0xFE000000u || (gm_f2b(r) << 1) >= 0xFF000000u) ? gm_far2(3, a, b) : r;
}
GM_IN int32_t gm_cvtw(float a)                      /* toward zero, saturating, as the PS2 (PS2Recomp: 0x80000000 for anything too big) */
{
    if (GM_UNLIKELY(gm_big(a))) return gm_f2b(a) >> 31 ? INT32_MIN : INT32_MAX;
#ifdef __arm__
    return (int32_t)a;                             /* VCVT saturates */
#else
    return a >= 2147483648.0f ? INT32_MAX : a < -2147483648.0f ? INT32_MIN : (int32_t)a;
#endif
}
#undef FPU_ADD_S
#undef FPU_SUB_S
#undef FPU_MUL_S
#undef FPU_DIV_S
#undef FPU_CVT_S_W
#undef FPU_CVT_W_S
#define FPU_ADD_S(a, b) gm_add(a, b)
#define FPU_SUB_S(a, b) gm_sub(a, b)
#define FPU_MUL_S(a, b) gm_mul(a, b)
#define FPU_DIV_S(a, b) gm_div(a, b)
#define FPU_CVT_S_W(a) ((float)(int32_t)(a))        /* the host rounds toward zero */
#define FPU_CVT_W_S(a) gm_cvtw(a)
#define GM_SADD(a, b) gm_add(a, b)
#define GM_SSUB(a, b) gm_sub(a, b)
#define GM_SMUL(a, b) gm_mul(a, b)
#define GM_SMADD(c, a, b) gm_add(c, gm_mul(a, b))
#define GM_SMSUB(c, a, b) gm_sub(c, gm_mul(a, b))
GM_IN float gm_max(float a, float b) { return a > b ? a : b; }
GM_IN float gm_min(float a, float b) { return a < b ? a : b; }
#define GM_SMAX(a, b) gm_max(a, b)
#define GM_SMIN(a, b) gm_min(a, b)
#define GM_ITOF(a, s) ((float)(int32_t)gm_f2b(a) * (s))
#define GM_FTOI(a, s) gm_b2f((uint32_t)gm_cvtw((a) * (s)))
GM_IN bool gm_big4(V4 r) { return gm_big(r.x) || gm_big(r.y) || gm_big(r.z) || gm_big(r.w); }
static __attribute__((noinline)) V4 gm_vslow(V4 c, V4 a, V4 b, int op)       /* 0 add, 1 sub, 2 mul, 3 c + a * b, 4 c - a * b */
{
    const float* pc = &c.x; const float* pa = &a.x; const float* pb = &b.x; float r[4];
    for (int i = 0; i < 4; i++) {
        const float m = op >= 2 ? ps2_fmul_slow(pa[i], pb[i]) : 0.0f;
        r[i] = op == 0 ? ps2_fadd_slow(pa[i], pb[i]) : op == 1 ? ps2_fsub_slow(pa[i], pb[i]) : op == 2 ? m : op == 3 ? ps2_fadd_slow(pc[i], m) : ps2_fsub_slow(pc[i], m);
    }
    return {r[0], r[1], r[2], r[3]};
}
#define GM_V2(name, e, op) GM_BIG V4 name(float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) \
    { const V4 r = {ax e bx, ay e by, az e bz, aw e bw}; return GM_UNLIKELY(gm_big4(r)) ? gm_vslow({0, 0, 0, 0}, {ax, ay, az, aw}, {bx, by, bz, bw}, op) : r; }
GM_V2(GM_VADD, +, 0) GM_V2(GM_VSUB, -, 1) GM_V2(GM_VMUL, *, 2)
GM_BIG V4 GM_VMAX(float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { return {gm_max(ax, bx), gm_max(ay, by), gm_max(az, bz), gm_max(aw, bw)}; }
GM_BIG V4 GM_VMIN(float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { return {gm_min(ax, bx), gm_min(ay, by), gm_min(az, bz), gm_min(aw, bw)}; }
#define GM_V3(name, e, op) GM_BIG V4 name(float cx, float cy, float cz, float cw, float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) \
    { const V4 r = {cx e ax * bx, cy e ay * by, cz e az * bz, cw e aw * bw}; return GM_UNLIKELY(gm_big4(r)) ? gm_vslow({cx, cy, cz, cw}, {ax, ay, az, aw}, {bx, by, bz, bw}, op) : r; }
GM_V3(GM_VMADD, +, 3) GM_V3(GM_VMSUB, -, 4)
static __attribute__((noinline)) V4 gm_mat4_slow(V4 c0, V4 c1, V4 c2, V4 c3, V4 v, V4* acc)
{
    V4 r = gm_vslow(c0, c0, {v.x, v.x, v.x, v.x}, 2); r = gm_vslow(r, c1, {v.y, v.y, v.y, v.y}, 3); r = gm_vslow(r, c2, {v.z, v.z, v.z, v.z}, 3); *acc = r;
    return gm_vslow(r, c3, {v.w, v.w, v.w, v.w}, 3);
}
/* c0 * v.x + c1 * v.y + c2 * v.z + c3 * v.w; the accumulator keeps the sum without the last term */
GM_BIG V4 gm_mat4(V4 c0, V4 c1, V4 c2, V4 c3, V4 v, V4* acc)
{
    const V4 s = {c0.x * v.x + c1.x * v.y + c2.x * v.z, c0.y * v.x + c1.y * v.y + c2.y * v.z, c0.z * v.x + c1.z * v.y + c2.z * v.z, c0.w * v.x + c1.w * v.y + c2.w * v.z};
    const V4 r = {s.x + c3.x * v.w, s.y + c3.y * v.w, s.z + c3.z * v.w, s.w + c3.w * v.w};
    if (GM_UNLIKELY(gm_big4(r))) { V4 t; const V4 u = gm_mat4_slow(c0, c1, c2, c3, v, &t); *acc = t; return u; }
    *acc = s; return r;
}
#define GM_MAT4(d0, d1, d2, d3, a0, a1, a2, a3, b0, b1, b2, b3, c0, c1, c2, c3, e0, e1, e2, e3, v0, v1, v2, v3) do { V4 t_; \
    const V4 r_ = gm_mat4({a0, a1, a2, a3}, {b0, b1, b2, b3}, {c0, c1, c2, c3}, {e0, e1, e2, e3}, {v0, v1, v2, v3}, &t_); \
    (d0) = r_.x; (d1) = r_.y; (d2) = r_.z; (d3) = r_.w; A(0) = t_.x; A(1) = t_.y; A(2) = t_.z; A(3) = t_.w; } while (0)

GM_IN uint32_t gm_rnext(uint32_t r) { return 0x3F800000u | ((r << 1 | ((r >> 4 ^ r >> 22) & 1)) & 0x7FFFFFu); }      /* 23 bit shift register; a float from 1 to 2 */
/* What tools/lean_fast.py uses. A register that serves as an address becomes a host pointer once (GM_HOST); an offset is at most 32 KB, so the
 * 32 MB must have 32 KB of free space on both sides. gm_host: scratchpad and uncached RAM; any other address becomes a pointer to nothing, so
 * that using it stops the program: such a function must be translated by tools/lean.py. */
__attribute__((const, cold)) uint8_t* gm_host(uint32_t a);
#define GM_HOSTM(r) (rdram + (uint32_t)(r))        /* known to be in the 32 MB: the stack pointer. The task switch must check that */
#ifndef GM_CHECKED
/* The top four address bits are dropped: 0x2, 0x3 (uncached), 0x8, 0xA (the kernel's view) are the same 32 MB, and the scratchpad at 0x70000000 becomes the
 * first 16 KB, which belong to the PS2's kernel: no game code touches them. Hardware registers (0x10000000) must not come here: they would land there, too.
 * GM_CHECKED finds that: use it for every first run of new code. */
#ifdef GM_EXP_NOMASK      /* measuring only */
#define GM_HOST(r) (rdram + (uint32_t)(r))
#else
#define GM_HOST(r) (rdram + ((uint32_t)(r) & 0x0FFFFFFFu))
#endif
#else
#define GM_HOST(r) ({ const uint32_t b_ = (uint32_t)(r); GM_UNLIKELY(b_ & 0xFE000000u) ? gm_host_far(b_) : rdram + b_; })
#endif
#define GM_XU(r) ((uint64_t)(int64_t)(int32_t)(uint32_t)(r))     /* a register known to hold a sign extended 32 bit value */
#define GM_XS(r) ((int64_t)(int32_t)(uint32_t)(r))
#define STW(n) *(gm_u32*)&ctx->g[n] = (uint32_t)g##n;       /* sp, gp, ra: the high half is always 0 */
#define LDW(n) g##n = *(gm_u32*)&ctx->g[n];
#define STX(n) ctx->g[n] = GM_XU(g##n);
typedef uint64_t __attribute__((may_alias, aligned(1))) gm_u64u; typedef uint32_t __attribute__((may_alias, aligned(1))) gm_u32u;
#ifdef GM_EXP_NOAL      /* measuring only */
#define GM_AL(p) (p)
#else
#define GM_AL(p) ((uint8_t*)((uintptr_t)(p) & ~(uintptr_t)15))
#endif
#define PREAD8(p) ((uint32_t)*(p))
#define PREAD16(p) ((uint32_t)*(gm_u16*)(p))
#define PREAD32(p) (*(gm_u32*)(p))
#define PREAD64(p) (*(gm_u64*)(p))
#define PREAD64U(p) ({ const gm_u32u* u_ = (const gm_u32u*)(p); u_[0] | (uint64_t)u_[1] << 32; })
#define PREAD32U(p) ((uint32_t)*(const gm_u32u*)(p))
#define PWRITE32U(p, v) (*(gm_u32u*)(p) = (uint32_t)(v))
#define PWRITE8(p, v) (*(p) = (uint8_t)(v))
#define PWRITE16(p, v) (*(gm_u16*)(p) = (uint16_t)(v))
#define PWRITE32(p, v) (*(gm_u32*)(p) = (uint32_t)(v))
#define PWRITE64(p, v) (*(gm_u64*)(p) = (v))
#define PWRITE64U(p, v) do { gm_u32u* u_ = (gm_u32u*)(p); const uint64_t v_ = (v); u_[0] = (uint32_t)v_; u_[1] = (uint32_t)(v_ >> 32); } while (0)
#define PREAD128(p) ({ const gm_u64* q_ = (const gm_u64*)GM_AL(p); GM_VEC(q_[0], q_[1]); })
#define PWRITE128(p, v) do { gm_u64* q_ = (gm_u64*)GM_AL(p); uint64_t l_, h_; GM_SETVEC(l_, h_, v); q_[0] = l_; q_[1] = h_; } while (0)
#define PGM_LF(p) (*(gm_f32*)(p))
#define PGM_SF(p, v) (*(gm_f32*)(p) = (v))
#define PGM_LQV(d0, d1, d2, d3, p) do { const gm_f32* q_ = (const gm_f32*)GM_AL(p); (d0) = q_[0]; (d1) = q_[1]; (d2) = q_[2]; (d3) = q_[3]; } while (0)
#define PGM_SQV(p, x, y, z, w) do { gm_f32* q_ = (gm_f32*)GM_AL(p); q_[0] = (x); q_[1] = (y); q_[2] = (z); q_[3] = (w); } while (0)
#define PGM_LQ(l, h, p) do { const gm_u64* q_ = (const gm_u64*)GM_AL(p); (l) = q_[0]; (h) = q_[1]; } while (0)
#define PGM_SQ(p, l, h) do { gm_u64* q_ = (gm_u64*)GM_AL(p); q_[0] = (l); q_[1] = (h); } while (0)
/* the same at an address without low bits */
#define QREAD128(p) ({ const gm_u64* q_ = (const gm_u64*)(p); GM_VEC(q_[0], q_[1]); })
#define QWRITE128(p, v) do { gm_u64* q_ = (gm_u64*)(p); uint64_t l_, h_; GM_SETVEC(l_, h_, v); q_[0] = l_; q_[1] = h_; } while (0)
#define QGM_LQV(d0, d1, d2, d3, p) do { const gm_f32* q_ = (const gm_f32*)(p); (d0) = q_[0]; (d1) = q_[1]; (d2) = q_[2]; (d3) = q_[3]; } while (0)
#define QGM_SQV(p, x, y, z, w) do { gm_f32* q_ = (gm_f32*)(p); q_[0] = (x); q_[1] = (y); q_[2] = (z); q_[3] = (w); } while (0)
#define QGM_LQ(l, h, p) do { const gm_u64* q_ = (const gm_u64*)(p); (l) = q_[0]; (h) = q_[1]; } while (0)
#define QGM_SQ(p, l, h) do { gm_u64* q_ = (gm_u64*)(p); q_[0] = (l); q_[1] = (h); } while (0)
/* variables on the PS2's stack that only their function can reach (lean_sum.private): one host variable for each word, a float when a float is ever kept there */
GM_IN uint32_t gm_wu(uint32_t x) { return x; } GM_IN uint32_t gm_wu(float x) { return gm_f2b(x); } GM_IN float gm_wf(uint32_t x) { return gm_b2f(x); } GM_IN float gm_wf(float x) { return x; }
GM_IN void gm_ws(uint32_t& m, uint32_t x) { m = x; } GM_IN void gm_ws(float& m, uint32_t x) { m = gm_b2f(x); } GM_IN void gm_wsf(uint32_t& m, float x) { m = gm_f2b(x); } GM_IN void gm_wsf(float& m, float x) { m = x; }
#define FREAD8(m, s) ((uint32_t)(uint8_t)(gm_wu(m) >> (s)))
#define FREAD16(m, s) ((uint32_t)(uint16_t)(gm_wu(m) >> (s)))
#define FREAD32(m) gm_wu(m)
#define FREAD64(m, n) (gm_wu(m) | (uint64_t)gm_wu(n) << 32)
#define FWRITE8(m, s, v) gm_ws(m, (gm_wu(m) & ~(0xFFu << (s))) | (uint32_t)(uint8_t)(v) << (s))
#define FWRITE16(m, s, v) gm_ws(m, (gm_wu(m) & ~(0xFFFFu << (s))) | (uint32_t)(uint16_t)(v) << (s))
#define FWRITE32(m, v) gm_ws(m, (uint32_t)(v))
#define FWRITE64(m, n, v) do { const uint64_t v_ = (v); gm_ws(m, (uint32_t)v_); gm_ws(n, (uint32_t)(v_ >> 32)); } while (0)
#define FREAD128(a, b, c, d) GM_VEC(FREAD64(a, b), FREAD64(c, d))
#define FWRITE128(a, b, c, d, v) do { uint64_t l_, h_; GM_SETVEC(l_, h_, v); FWRITE64(a, b, l_); FWRITE64(c, d, h_); } while (0)
#define FGM_LF(m) gm_wf(m)
#define FGM_SF(m, v) gm_wsf(m, v)
#define FGM_LQV(d0, d1, d2, d3, a, b, c, d) do { (d0) = gm_wf(a); (d1) = gm_wf(b); (d2) = gm_wf(c); (d3) = gm_wf(d); } while (0)
#define FGM_SQV(a, b, c, d, x, y, z, w) do { gm_wsf(a, x); gm_wsf(b, y); gm_wsf(c, z); gm_wsf(d, w); } while (0)
#define FGM_LQ(l, h, a, b, c, d) do { (l) = FREAD64(a, b); (h) = FREAD64(c, d); } while (0)
#define FGM_SQ(a, b, c, d, l, h) do { FWRITE64(a, b, l); FWRITE64(c, d, h); } while (0)
/* R: the host's operation, checked later. X: exact for every PS2 number. */
#define RFPU_ADD_S(a, b) ((a) + (b))
#define RFPU_SUB_S(a, b) ((a) - (b))
#define RFPU_MUL_S(a, b) ((a) * (b))
#define RGM_SADD(a, b) ((a) + (b))
#define RGM_SSUB(a, b) ((a) - (b))
#define RGM_SMUL(a, b) ((a) * (b))
#define RGM_SMADD(c, a, b) ((c) + (a) * (b))
#define RGM_SMSUB(c, a, b) ((c) - (a) * (b))
#define XFPU_ADD_S(a, b) gm_far2(0, a, b)
#define XFPU_SUB_S(a, b) gm_far2(1, a, b)
#define XFPU_MUL_S(a, b) gm_far2(2, a, b)
#define XGM_SADD XFPU_ADD_S
#define XGM_SSUB XFPU_SUB_S
#define XGM_SMUL XFPU_MUL_S
#define XGM_SMADD(c, a, b) XFPU_ADD_S(c, XFPU_MUL_S(a, b))
#define XGM_SMSUB(c, a, b) XFPU_SUB_S(c, XFPU_MUL_S(a, b))
#ifdef __3DS__
GM_IN V4 gm_farv(V4 c, V4 a, V4 b, unsigned op)
{
    register uint32_t o asm("r0") = op + 8;
    register float x asm("s0") = a.x, y asm("s1") = a.y, z asm("s2") = a.z, w asm("s3") = a.w, p asm("s4") = b.x, q asm("s5") = b.y, r asm("s6") = b.z, s asm("s7") = b.w;
    if (op < 3) asm(GM_FAR : "+t"(x), "+t"(y), "+t"(z), "+t"(w) : "r"(o), "t"(p), "t"(q), "t"(r), "t"(s) : "cc", "vfpcc");
    else
    {
        register float i asm("s8") = c.x, j asm("s9") = c.y, k asm("s10") = c.z, l asm("s11") = c.w;
        asm(GM_FAR : "+t"(x), "+t"(y), "+t"(z), "+t"(w) : "r"(o), "t"(p), "t"(q), "t"(r), "t"(s), "t"(i), "t"(j), "t"(k), "t"(l) : "cc", "vfpcc");
    }
    return {x, y, z, w};
}
GM_IN V4 gm_farm(V4 c0, V4 c1, V4 c2, V4 c3, V4 v, V4* acc)
{
    V4 s = gm_farv({}, c0, {v.x, v.x, v.x, v.x}, 2); s = gm_farv(s, c1, {v.y, v.y, v.y, v.y}, 3); s = gm_farv(s, c2, {v.z, v.z, v.z, v.z}, 3); *acc = s;
    return gm_farv(s, c3, {v.w, v.w, v.w, v.w}, 3);
}
#else
#define gm_farv gm_vslow
#define gm_farm gm_mat4_slow
#endif
#define GM_RX2(name, e, op) GM_IN V4 RGM_##name(float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { return {ax e bx, ay e by, az e bz, aw e bw}; } \
    GM_IN V4 XGM_##name(float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { return gm_farv({0, 0, 0, 0}, {ax, ay, az, aw}, {bx, by, bz, bw}, op); }
GM_RX2(VADD, +, 0) GM_RX2(VSUB, -, 1) GM_RX2(VMUL, *, 2)
#define GM_RX3(name, e, op) GM_IN V4 RGM_##name(float cx, float cy, float cz, float cw, float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { return {cx e ax * bx, cy e ay * by, cz e az * bz, cw e aw * bw}; } \
    GM_IN V4 XGM_##name(float cx, float cy, float cz, float cw, float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { return gm_farv({cx, cy, cz, cw}, {ax, ay, az, aw}, {bx, by, bz, bw}, op); }
GM_RX3(VMADD, +, 3) GM_RX3(VMSUB, -, 4)
GM_IN V4 gm_mat4_raw(V4 c0, V4 c1, V4 c2, V4 c3, V4 v, V4* acc)
{
    const V4 s = {c0.x * v.x + c1.x * v.y + c2.x * v.z, c0.y * v.x + c1.y * v.y + c2.y * v.z, c0.z * v.x + c1.z * v.y + c2.z * v.z, c0.w * v.x + c1.w * v.y + c2.w * v.z};
    *acc = s; return {s.x + c3.x * v.w, s.y + c3.y * v.w, s.z + c3.z * v.w, s.w + c3.w * v.w};
}
#define GM_MATX(f, d0, d1, d2, d3, a0, a1, a2, a3, b0, b1, b2, b3, c0, c1, c2, c3, e0, e1, e2, e3, v0, v1, v2, v3) do { V4 t_; \
    const V4 r_ = f({a0, a1, a2, a3}, {b0, b1, b2, b3}, {c0, c1, c2, c3}, {e0, e1, e2, e3}, {v0, v1, v2, v3}, &t_); \
    (d0) = r_.x; (d1) = r_.y; (d2) = r_.z; (d3) = r_.w; A(0) = t_.x; A(1) = t_.y; A(2) = t_.z; A(3) = t_.w; } while (0)
#define RGM_MAT4(...) GM_MATX(gm_mat4_raw, __VA_ARGS__)
#define XGM_MAT4(...) GM_MATX(gm_farm, __VA_ARGS__)
#ifdef GM_EXP_NODUE                                /* measuring only */
#define GM_DUEL(n) 0
#else
#define GM_DUEL(n) GM_UNLIKELY((bud -= (n)) < 0)                  /* the budget in a local variable */
#endif
/* A safe point whose time is up. The scheduler may run other threads (each has its own host stack) before it comes back with a new budget; memory may have changed */
#if defined(__3DS__)
GM_IN int32_t gm_yield(int32_t b) { register int32_t r asm("r0") = b; asm volatile("push {lr}\n\tbl gm_yield_k\n\tpop {lr}" : "+r"(r) : : "cc", "memory"); return r; }
#else
int32_t gm_yield(int32_t b);
#endif
#define gm_yield0() (ctx->budget = gm_yield(ctx->budget))
/* a function that is not proven to come back to its caller: it must, all the same */
#define GM_CALLX(call, ret) if (GM_UNLIKELY(call != (ret))) gm_lost(ret)
[[noreturn, gnu::cold]] void gm_lost(uint32_t pc);
/* through a register, or (ind 0) to an address where there is no code. gm_lookup_call must stop the program unless lean_sum.py lists the function */
#define GM_ICALLX(target, ind) gm_lookup_call(target)()
/* tests only: junk in the context for registers that nobody should need */
#define PXG(n) ctx->g[n] = n == 28 || n == 29 || n == 31 ? 0x3AD2BAD3u : 0xBAD0BAD1BAD2BAD3ull ^ n;
#define PXH(n) ctx->h_[n] = 0xBAD4BAD5BAD6BAD7ull ^ n;
#define PXF(n) ctx->f_[n] = gm_b2f(0x4BAD0000u + n);
#define PXV(n, l) ctx->v_[n][l] = gm_b2f(0x4BAE0000u + n);
#define PXA(l) ctx->a_[l] = gm_b2f(0x4BAF0000u);
#define PXFC ctx->fc = 0x3000000
#define PXCC ctx->cc = !gm_cc
#define PXFA ctx->fa = 12345.0f
#define PXQ ctx->q_ = 54321.0f
#define PXLO ctx->lo_ = 0xBAD8BAD9BADAull
#define PXHI ctx->hi_ = 0xBADBBADCBADDull
#define PXLO1 ctx->lo1_ = 0xBADEBADFull
#define PXHI1 ctx->hi1_ = 0xBADEBADCull
#define PXSA ctx->sa_ = 3

/* Control. A safe point charges the same cycles as PS2Recomp's; a call charges nothing (PS2Recomp: 8), since every loop has a safe point of its own. */
#define GM_DUE(n) GM_UNLIKELY((ctx->budget -= (n)) < 0)
#ifdef GM_FIXED
typedef void (*GmFn)(void);                       /* t_NAME: arguments and results in the context */
GmFn gm_lookup_call(uint32_t pc);
#else
typedef uint32_t (*GmFn)(uint8_t*, LCtx*, uint32_t);
#endif
#ifndef GM_FIXED
GmFn gm_lookup(uint32_t pc, uint32_t* resume); GmFn gm_lookup_call(uint32_t pc, uint32_t* resume);
#endif
[[noreturn, gnu::cold]] void gm_noreturn(LCtx* ctx);      /* a function came back that never does (abort) */
[[noreturn, gnu::cold]] void gm_break(uint32_t pc);         /* break: division by 0 and the like. The PS2 stops here */
[[noreturn]] void gm_overflow(LCtx* ctx, uint32_t pc);   /* add or sub with overflow: the PS2 raises an exception, no game goes on after it */
#define GM_CALL(fn, ret) const uint32_t r_ = fn(rdram, ctx, 0); if (GM_UNLIKELY(r_ != (ret))) return r_
#define GM_ICALL(target, ret) do { uint32_t s_; const GmFn fn_ = gm_lookup(target, &s_); const uint32_t r_ = fn_(rdram, ctx, s_); if (GM_UNLIKELY(r_ != (ret))) return r_; } while (0)
#define GM_TAIL(target) do { uint32_t s_; const GmFn fn_ = gm_lookup(target, &s_); return fn_(rdram, ctx, s_); } while (0)

/* Measuring only (gate4/build.py -DGM_WATCH255): does the game ever compare, or pick the larger or smaller of, numbers that the PS2 has and the host has not (exponent 255)?
 * Those are the places where our result could still differ. gm_255 writes down the function */
#ifdef GM_WATCH255
void gm_255(const char* f, float a, float b);
GM_IN bool gm_odd2(float a, float b) { return gm_f2b(a) << 1 >= 0xFF000000u || gm_f2b(b) << 1 >= 0xFF000000u; }
#define GM_W255(a, b, e) ({ const float a_ = (a), b_ = (b); if (GM_UNLIKELY(gm_odd2(a_, b_))) gm_255(__func__, a_, b_); e; })
#undef FPU_C_OLT_S
#undef FPU_C_OLE_S
#undef FPU_C_EQ_S
#undef FPU_C_LT_S
#undef FPU_C_LE_S
#define FPU_C_OLT_S(a, b) GM_W255(a, b, a_ < b_)
#define FPU_C_LT_S(a, b) GM_W255(a, b, a_ < b_)
#define FPU_C_OLE_S(a, b) GM_W255(a, b, a_ <= b_)
#define FPU_C_LE_S(a, b) GM_W255(a, b, a_ <= b_)
#define FPU_C_EQ_S(a, b) GM_W255(a, b, a_ == b_)
#undef GM_SMAX
#undef GM_SMIN
#define GM_SMAX(a, b) GM_W255(a, b, gm_max(a_, b_))
#define GM_SMIN(a, b) GM_W255(a, b, gm_min(a_, b_))
GM_BIG V4 gm_vmax255(const char* f, float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { if (gm_odd2(ax, bx) || gm_odd2(ay, by) || gm_odd2(az, bz) || gm_odd2(aw, bw)) gm_255(f, ax, bx); return GM_VMAX(ax, ay, az, aw, bx, by, bz, bw); }
GM_BIG V4 gm_vmin255(const char* f, float ax, float ay, float az, float aw, float bx, float by, float bz, float bw) { if (gm_odd2(ax, bx) || gm_odd2(ay, by) || gm_odd2(az, bz) || gm_odd2(aw, bw)) gm_255(f, ax, bx); return GM_VMIN(ax, ay, az, aw, bx, by, bz, bw); }
#define GM_VMAX(...) gm_vmax255(__func__, __VA_ARGS__)
#define GM_VMIN(...) gm_vmin255(__func__, __VA_ARGS__)
#endif
