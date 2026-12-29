/* What each instruction of the PS2's main processor does, written from the rules of the processor and not from PS2Recomp.
 * For tools/ops_test.py, which compares PS2Recomp's text with it. */
#include <math.h>
#include <stdint.h>
#include <string.h>
typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32; typedef int64_t s64; typedef uint16_t u16; typedef int16_t s16; typedef uint8_t u8;
struct Q { union { u64 d[2]; u32 w[4]; u16 h[8]; u8 b[16]; s32 s[4]; s16 sh[8]; }; };
struct Ref { Q r[32], hi, lo; u32 sa, f[32], acc, cc; u32 vf[32][4], va[4], vi[16], q, i, rr, clip, mac, stat; bool trap; };
struct Wr { u32 a, n; u64 v[2]; bool operator==(const Wr& o) const { return a == o.a && n == o.n && v[0] == o.v[0] && v[1] == o.v[1]; } };
extern u8 mem[1 << 16]; extern Wr wa[8], wb[8]; extern int na, nb;      /* reads come from mem, writes are only written down */
static inline Q mget(u32 a, int n) { Q q{}; for (int i = 0; i < n; i++) q.b[i] = mem[(a + i) & 0xFFFF]; return q; }
static inline void mput(u32 a, int n, u64 lo, u64 hi = 0) { if (n < 8) lo &= (1ull << 8 * n) - 1; wa[na++ & 7] = {a, (u32)n, {lo, hi}}; }
/* floats of the PS2: exponent 0 is zero, exponent 255 is one more ordinary exponent, results are cut off and not rounded */
static inline long double val(u32 b) { const int e = b >> 23 & 255; if (!e) return b >> 31 ? -0.0L : 0.0L; const long double v = ldexpl((long double)(0x800000 | (b & 0x7FFFFF)), e - 150); return b >> 31 ? -v : v; }
static u32 fl;      /* 1 zero, 2 sign, 4 underflow, 8 overflow */
static inline u32 enc(long double x)
{
    const u32 s = signbit(x) ? 0x80000000u : 0; fl = s ? 2 : 0; x = fabsl(x); if (x == 0) { fl |= 1; return s; }
    int e; const long double m = frexpl(x, &e); e += 126; if (e <= 0) { fl |= 5; return s; } if (e > 255) { fl |= 8; return s | 0x7FFFFFFF; }
    return s | (u32)e << 23 | ((u32)ldexpl(m, 24) & 0x7FFFFF);
}
static inline u32 fmul(u32 a, u32 b) { return enc(val(a) * val(b)); }
static inline u32 fadd(u32 a, u32 b) { const long double x = val(a), y = val(b), z = x + y; return enc(z == 0 ? (signbit(x) && signbit(y) ? -0.0L : 0.0L) : z); }
static inline u32 fsub(u32 a, u32 b) { return fadd(a, b ^ 0x80000000u); }
static inline u32 fdiv(u32 a, u32 b) { return val(b) == 0 ? ((a ^ b) & 0x80000000u) | 0x7FFFFFFF : enc(val(a) / val(b)); }
static inline u32 fsqrt_(u32 a) { return val(a) == 0 ? a & 0x80000000u : enc(sqrtl(fabsl(val(a)))); }
static inline s32 toint(u32 a, int k) { const long double v = truncl(ldexpl(val(a), k)); return v >= 2147483648.0L ? 0x7FFFFFFF : v < -2147483648.0L ? (s32)0x80000000 : (s32)v; }
static inline u32 fromint(s32 a, int k) { return enc(ldexpl((long double)a, -k)); }
static inline s64 key(u32 a) { return (a >> 23 & 255) == 0 ? 0 : a >> 31 ? -(s64)(a & 0x7FFFFFFF) : (s64)a; }
static inline s32 sat32(s64 v) { return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : (s32)v; }
static inline s16 sat16(s32 v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

static bool ref(Ref& c, const u32 w)
{
    const int op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, sa = w >> 6 & 31, fn = w & 63; const s32 im = (s16)w; const u32 ui = w & 0xFFFF;
    const Q S = c.r[rs], T = c.r[rt]; Q D = c.r[rd]; const u32 A = S.w[0] + im;
    auto R = [&](int n, u64 v) { if (n) c.r[n].d[0] = v; }; auto R32 = [&](int n, u32 v) { if (n) c.r[n].d[0] = (s64)(s32)v; }; auto RQ = [&](int n, const Q& v) { if (n) c.r[n] = v; };
    auto sx = [](u32 v) { return (u64)(s64)(s32)v; };
    auto muldiv = [&](int kind, int p) {                                  /* 0 mult 1 multu 2 div 3 divu 4 madd 5 maddu, p: the second unit */
        const u32 a = S.w[0], b = T.w[0]; u32 l, h;
        if (kind == 2) { if (!b) { l = (s32)a < 0 ? 1 : -1; h = a; } else if (a == 0x80000000u && b == 0xFFFFFFFFu) { l = a; h = 0; } else { l = (s32)a / (s32)b; h = (s32)a % (s32)b; } }
        else if (kind == 3) { if (!b) { l = -1; h = a; } else { l = a / b; h = a % b; } }
        else { u64 v = kind & 1 ? (u64)a * b : (u64)((s64)(s32)a * (s32)b); if (kind > 3) v += (u64)c.hi.w[2 * p] << 32 | c.lo.w[2 * p]; l = v; h = v >> 32; }
        c.lo.d[p] = sx(l); c.hi.d[p] = sx(h); if (kind != 2 && kind != 3) R(rd, sx(l));
    };
    switch (op) {
    case 0: switch (fn) {
        case 0: R32(rd, T.w[0] << sa); return true; case 2: R32(rd, T.w[0] >> sa); return true; case 3: R32(rd, T.s[0] >> sa); return true;
        case 4: R32(rd, T.w[0] << (S.w[0] & 31)); return true; case 6: R32(rd, T.w[0] >> (S.w[0] & 31)); return true; case 7: R32(rd, T.s[0] >> (S.w[0] & 31)); return true;
        case 10: if (!T.d[0]) R(rd, S.d[0]); return true; case 11: if (T.d[0]) R(rd, S.d[0]); return true;
        case 15: return true;      /* sync */
        case 16: R(rd, c.hi.d[0]); return true; case 17: c.hi.d[0] = S.d[0]; return true; case 18: R(rd, c.lo.d[0]); return true; case 19: c.lo.d[0] = S.d[0]; return true;
        case 20: R(rd, T.d[0] << (S.w[0] & 63)); return true; case 22: R(rd, T.d[0] >> (S.w[0] & 63)); return true; case 23: R(rd, (s64)T.d[0] >> (S.w[0] & 63)); return true;
        case 24: case 25: case 26: case 27: muldiv(fn - 24, 0); return true;
        case 32: case 34: { const s64 v = fn == 32 ? (s64)S.s[0] + T.s[0] : (s64)S.s[0] - T.s[0]; if (v != (s32)v) c.trap = true; else R32(rd, v); return true; }
        case 33: R32(rd, S.w[0] + T.w[0]); return true; case 35: R32(rd, S.w[0] - T.w[0]); return true;
        case 36: R(rd, S.d[0] & T.d[0]); return true; case 37: R(rd, S.d[0] | T.d[0]); return true; case 38: R(rd, S.d[0] ^ T.d[0]); return true; case 39: R(rd, ~(S.d[0] | T.d[0])); return true;
        case 40: R(rd, c.sa); return true; case 41: c.sa = S.w[0]; return true;
        case 42: R(rd, (s64)S.d[0] < (s64)T.d[0]); return true; case 43: R(rd, S.d[0] < T.d[0]); return true;
        case 44: { s64 v; if (__builtin_add_overflow((s64)S.d[0], (s64)T.d[0], &v)) c.trap = true; else R(rd, v); return true; }
        case 45: R(rd, S.d[0] + T.d[0]); return true; case 47: R(rd, S.d[0] - T.d[0]); return true; case 46: { s64 v; if (__builtin_sub_overflow((s64)S.d[0], (s64)T.d[0], &v)) c.trap = true; else R(rd, v); return true; }
        case 56: R(rd, T.d[0] << sa); return true; case 58: R(rd, T.d[0] >> sa); return true; case 59: R(rd, (s64)T.d[0] >> sa); return true;
        case 60: R(rd, T.d[0] << (sa + 32)); return true; case 62: R(rd, T.d[0] >> (sa + 32)); return true; case 63: R(rd, (s64)T.d[0] >> (sa + 32)); return true; }
        return false;
    case 1: if (rt == 24) { c.sa = ((S.w[0] ^ w) & 15) * 8; return true; } if (rt == 25) { c.sa = ((S.w[0] ^ w) & 7) * 16; return true; } return false;
    case 8: { const s64 v = (s64)S.s[0] + im; if (v != (s32)v) c.trap = true; else R32(rt, v); return true; }
    case 9: R32(rt, A); return true; case 10: R(rt, (s64)S.d[0] < (s64)im); return true; case 11: R(rt, S.d[0] < (u64)(s64)im); return true;
    case 12: R(rt, S.d[0] & ui); return true; case 13: R(rt, S.d[0] | ui); return true; case 14: R(rt, S.d[0] ^ ui); return true; case 15: R32(rt, ui << 16); return true;
    case 25: R(rt, S.d[0] + (s64)im); return true;
    case 26: { const int k = A & 7; const u64 m = mget(A & ~7u, 8).d[0]; R(rt, k == 7 ? m : m << 8 * (7 - k) | (T.d[0] & ((1ull << 8 * (7 - k)) - 1))); return true; }      /* ldl */
    case 27: { const int k = A & 7; const u64 m = mget(A & ~7u, 8).d[0]; R(rt, k == 0 ? m : m >> 8 * k | (T.d[0] & ~(~0ull >> 8 * k))); return true; }                       /* ldr */
    case 30: RQ(rt, mget(A & ~15u, 16)); return true;
    case 31: mput(A & ~15u, 16, T.d[0], T.d[1]); return true;
    case 32: R(rt, (s64)(int8_t)mget(A, 1).b[0]); return true; case 33: R(rt, (s64)mget(A, 2).sh[0]); return true; case 35: R(rt, (s64)mget(A, 4).s[0]); return true;
    case 36: case 37: case 39: R(rt, mget(A, op == 36 ? 1 : op == 37 ? 2 : 4).d[0]); return true;
    case 34: { const int k = A & 3; const u32 m = mget(A & ~3u, 4).w[0]; R32(rt, k == 3 ? m : m << 8 * (3 - k) | (T.w[0] & ((1u << 8 * (3 - k)) - 1))); return true; }     /* lwl */
    case 38: { const int k = A & 3; const u32 m = mget(A & ~3u, 4).w[0]; if (!k) R32(rt, m); else if (rt) c.r[rt].w[0] = m >> 8 * k | (T.w[0] & ~(~0u >> 8 * k)); return true; }      /* lwr: sign extended only if it reads all four */
    case 40: mput(A, 1, T.d[0]); return true; case 41: mput(A, 2, T.d[0]); return true; case 43: mput(A, 4, T.d[0]); return true; case 63: mput(A, 8, T.d[0]); return true;
    case 42: { const int k = A & 3; const u32 m = mget(A & ~3u, 4).w[0]; mput(A & ~3u, 4, k == 3 ? T.w[0] : T.w[0] >> 8 * (3 - k) | (m & ~(~0u >> 8 * (3 - k)))); return true; }      /* swl */
    case 46: { const int k = A & 3; const u32 m = mget(A & ~3u, 4).w[0]; mput(A & ~3u, 4, T.w[0] << 8 * k | (m & ((1u << 8 * k) - 1))); return true; }                                /* swr */
    case 44: { const int k = A & 7; const u64 m = mget(A & ~7u, 8).d[0]; mput(A & ~7u, 8, k == 7 ? T.d[0] : T.d[0] >> 8 * (7 - k) | (m & ~(~0ull >> 8 * (7 - k)))); return true; }     /* sdl */
    case 45: { const int k = A & 7; const u64 m = mget(A & ~7u, 8).d[0]; mput(A & ~7u, 8, T.d[0] << 8 * k | (m & ((1ull << 8 * k) - 1))); return true; }                               /* sdr */
    case 55: R(rt, mget(A, 8).d[0]); return true;
    case 49: c.f[rt] = mget(A, 4).w[0]; return true; case 57: mput(A, 4, c.f[rt]); return true;
    case 54: if (rt) memcpy(c.vf[rt], mget(A & ~15u, 16).w, 16); return true; case 62: { Q q; memcpy(q.w, c.vf[rt], 16); mput(A & ~15u, 16, q.d[0], q.d[1]); return true; }
    case 28: {
        switch (fn) {
        case 0: case 1: muldiv(4 + fn, 0); return true; case 32: case 33: muldiv(fn - 28, 1); return true; case 24: case 25: case 26: case 27: muldiv(fn - 24, 1); return true;
        case 16: R(rd, c.hi.d[1]); return true; case 17: c.hi.d[1] = S.d[0]; return true; case 18: R(rd, c.lo.d[1]); return true; case 19: c.lo.d[1] = S.d[0]; return true;
        case 48: { const u32 v[8] = {c.lo.w[0], c.lo.w[1], c.hi.w[0], c.hi.w[1], c.lo.w[2], c.lo.w[3], c.hi.w[2], c.hi.w[3]};
            if (sa == 0) for (int i = 0; i < 4; i++) D.w[i] = v[2 * i]; else if (sa == 1) for (int i = 0; i < 4; i++) D.w[i] = v[2 * i + 1]; else if (sa == 4) for (int i = 0; i < 8; i++) D.sh[i] = sat16(v[i]); else return false;
            RQ(rd, D); return true; }
        case 52: for (int i = 0; i < 8; i++) D.h[i] = T.h[i] << (sa & 15); RQ(rd, D); return true; case 54: for (int i = 0; i < 8; i++) D.h[i] = T.h[i] >> (sa & 15); RQ(rd, D); return true; case 55: for (int i = 0; i < 8; i++) D.h[i] = T.sh[i] >> (sa & 15); RQ(rd, D); return true;
        case 60: for (int i = 0; i < 4; i++) D.w[i] = T.w[i] << sa; RQ(rd, D); return true; case 62: for (int i = 0; i < 4; i++) D.w[i] = T.w[i] >> sa; RQ(rd, D); return true; case 63: for (int i = 0; i < 4; i++) D.w[i] = T.s[i] >> sa; RQ(rd, D); return true; }
        #define W4(x) for (int i = 0; i < 4; i++) D.w[i] = (x); break
        #define H8(x) for (int i = 0; i < 8; i++) D.h[i] = (x); break
        #define B16(x) for (int i = 0; i < 16; i++) D.b[i] = (x); break
        switch ((fn == 8 ? 0 : fn == 40 ? 100 : fn == 9 ? 200 : fn == 41 ? 300 : 900) + sa) {
        case 0: W4(S.w[i] + T.w[i]); case 1: W4(S.w[i] - T.w[i]); case 2: W4(S.s[i] > T.s[i] ? -1 : 0); case 3: W4(S.s[i] > T.s[i] ? S.w[i] : T.w[i]);
        case 4: H8(S.h[i] + T.h[i]); case 5: H8(S.h[i] - T.h[i]); case 6: H8(S.sh[i] > T.sh[i] ? -1 : 0); case 7: H8(S.sh[i] > T.sh[i] ? S.h[i] : T.h[i]);
        case 8: B16(S.b[i] + T.b[i]); case 9: B16(S.b[i] - T.b[i]); case 16: W4(sat32((s64)S.s[i] + T.s[i])); case 17: W4(sat32((s64)S.s[i] - T.s[i]));
        case 18: W4(i & 1 ? S.w[i / 2] : T.w[i / 2]); case 22: H8(i & 1 ? S.h[i / 2] : T.h[i / 2]); case 26: B16(i & 1 ? S.b[i / 2] : T.b[i / 2]);
        case 19: W4(i < 2 ? T.w[2 * i] : S.w[2 * i - 4]); case 23: H8(i < 4 ? T.h[2 * i] : S.h[2 * i - 8]); case 27: B16(i < 8 ? T.b[2 * i] : S.b[2 * i - 16]);
        case 107: H8(S.sh[i] < T.sh[i] ? S.h[i] : T.h[i]); case 103: W4(S.s[i] < T.s[i] ? S.w[i] : T.w[i]);
        case 116: W4((u64)S.w[i] + T.w[i] > 0xFFFFFFFFu ? 0xFFFFFFFFu : S.w[i] + T.w[i]);
        case 118: W4(i & 1 ? S.w[2 + i / 2] : T.w[2 + i / 2]); case 122: H8(i & 1 ? S.h[4 + i / 2] : T.h[4 + i / 2]); case 126: B16(i & 1 ? S.b[8 + i / 2] : T.b[8 + i / 2]);
        case 127: { u8 t[32]; memcpy(t, T.b, 16); memcpy(t + 16, S.b, 16); const int k = c.sa / 8; if (k > 16) return false; memcpy(D.b, t + k, 16); break; }
        case 202: D.d[0] = sx(T.w[0] << (S.w[0] & 31)); D.d[1] = sx(T.w[2] << (S.w[2] & 31)); break;
        case 208: D = c.hi; break; case 209: D = c.lo; break;
        case 212: for (int p = 0; p < 2; p++) { const s64 v = (s64)S.s[2 * p] * T.s[2 * p]; c.lo.d[p] = sx(v); c.hi.d[p] = sx(v >> 32); D.d[p] = v; } break;
        case 213: for (int p = 0; p < 2; p++) { const s32 a = S.s[2 * p], b = T.s[2 * p]; s32 l, h; if (!b) { l = a < 0 ? 1 : -1; h = a; } else if (a == INT32_MIN && b == -1) { l = a; h = 0; } else { l = a / b; h = a % b; } c.lo.d[p] = sx(l); c.hi.d[p] = sx(h); } return true;
        case 214: D.d[0] = T.d[0]; D.d[1] = S.d[0]; break;
        case 216: { s32 p[8]; for (int i = 0; i < 8; i++) p[i] = (s32)S.sh[i] * T.sh[i]; c.lo.w[0] += p[0]; c.lo.w[1] += p[1]; c.hi.w[0] += p[2]; c.hi.w[1] += p[3]; c.lo.w[2] += p[4]; c.lo.w[3] += p[5]; c.hi.w[2] += p[6]; c.hi.w[3] += p[7];
            D.w[0] = c.lo.w[0]; D.w[1] = c.hi.w[0]; D.w[2] = c.lo.w[2]; D.w[3] = c.hi.w[2]; break; }
        case 218: W4(S.w[i] & T.w[i]); case 219: W4(S.w[i] ^ T.w[i]); case 230: D = T; D.w[0] = T.w[2]; D.w[2] = T.w[0]; break;      /* pexew: words 0 and 2. I had it wrong here at first, just like PS2Recomp; found with the emulator Play! */
       
        case 231: D = T; D.w[0] = T.w[1]; D.w[1] = T.w[2]; D.w[2] = T.w[0]; break;
        case 308: c.hi = S; return true; case 309: c.lo = S; return true;
        case 314: D.d[0] = S.d[1]; D.d[1] = T.d[1]; break; case 318: W4(S.w[i] | T.w[i]); case 319: W4(~(S.w[i] | T.w[i]));
        case 327: H8(T.h[i & 4]); case 330: D = T; D.w[1] = T.w[2]; D.w[2] = T.w[1]; break;
        default: return false; }
        RQ(rd, D); return true; }
    case 17: {
        const int ft = rt, fs = rd, fd = sa; const u32 x = c.f[fs], y = c.f[ft];
        if (rs == 0) { R32(rt, x); return true; } if (rs == 4) { c.f[fs] = T.w[0]; return true; }
        if (rs == 20 && fn == 32) { c.f[fd] = fromint(x, 0); return true; } if (rs != 16) return false;
        switch (fn) {
        case 0: c.f[fd] = fadd(x, y); return true; case 1: c.f[fd] = fsub(x, y); return true; case 2: c.f[fd] = fmul(x, y); return true; case 3: c.f[fd] = fdiv(x, y); return true;
        case 4: c.f[fd] = fsqrt_(y); return true; case 5: c.f[fd] = x & 0x7FFFFFFF; return true; case 6: c.f[fd] = x; return true; case 7: c.f[fd] = x ^ 0x80000000u; return true;
        case 22: c.f[fd] = fdiv(x, fsqrt_(y)); return true;
        case 24: c.acc = fadd(x, y); return true; case 25: c.acc = fsub(x, y); return true; case 26: c.acc = fmul(x, y); return true;
        case 28: c.f[fd] = fadd(c.acc, fmul(x, y)); return true; case 29: c.f[fd] = fsub(c.acc, fmul(x, y)); return true; case 30: c.acc = fadd(c.acc, fmul(x, y)); return true; case 31: c.acc = fsub(c.acc, fmul(x, y)); return true;
        case 36: c.f[fd] = toint(x, 0); return true; case 40: c.f[fd] = key(x) >= key(y) ? x : y; return true; case 41: c.f[fd] = key(x) <= key(y) ? x : y; return true;
        case 48: c.cc = 0; return true; case 50: c.cc = key(x) == key(y); return true; case 52: c.cc = key(x) < key(y); return true; case 54: c.cc = key(x) <= key(y); return true; }
        return false; }
    case 18: {
        const int ft = rt, fs = rd, fd = sa, m = rs & 15; u32 (&V)[32][4] = c.vf;      /* bit 3 of m is x, bit 0 is w */
        if (rs == 1) { Q q; memcpy(q.w, V[rd], 16); RQ(rt, q); return true; } if (rs == 5) { if (rd) memcpy(V[rd], T.w, 16); return true; }
        if (rs == 2) { if (rd < 16) R(rt, c.vi[rd]); else if (rd == 16) R(rt, c.stat); else if (rd == 17) R(rt, c.mac); else if (rd == 18) R(rt, c.clip); else if (rd == 20) R(rt, c.rr & 0x7FFFFF); else if (rd == 21) R32(rt, c.i); else if (rd == 22) R32(rt, c.q); else return false; return true; }
        if (rs == 6) { if (rd < 16) { if (rd) c.vi[rd] = T.w[0] & 0xFFFF; } else if (rd == 16) c.stat = (c.stat & 0x3F) | (T.w[0] & 0xFC0); else if (rd == 21) c.i = T.w[0]; else if (rd == 22) c.q = T.w[0]; else return false; return true; }
        if (rs < 16) return false;
        const u32 x[4] = {V[fs][0], V[fs][1], V[fs][2], V[fs][3]}, y[4] = {V[ft][0], V[ft][1], V[ft][2], V[ft][3]}, a[4] = {c.va[0], c.va[1], c.va[2], c.va[3]};
        auto put = [&](u32* to, bool ok, auto f) { u32 r[4]; for (int i = 0; i < 4; i++) if (m >> (3 - i) & 1) r[i] = f(i); if (ok) for (int i = 0; i < 4; i++) if (m >> (3 - i) & 1) to[i] = r[i]; };
        auto arith = [&](u32* to, bool ok, auto f) { c.mac = 0; u32 s = 0; put(to, ok, [&](int i) { const u32 r = f(i); c.mac |= (fl & 1 | (fl >> 1 & 1) << 4 | (fl >> 2 & 1) << 8 | (fl >> 3 & 1) << 12) << (3 - i); s |= fl; return r; }); c.stat = (c.stat & ~15u) | s | s << 6; };
        const int idx = fn < 60 ? fn : 64 + ((w >> 4 & 0x7C) | (w & 3)), bc = w & 3; const bool sp = idx >= 64; u32* to = sp ? c.va : V[fd]; const bool ok = sp || fd;
        auto kind = [&](int k, auto yy) { switch (k) {
            case 0: arith(to, ok, [&](int i) { return fadd(x[i], yy(i)); }); break; case 1: arith(to, ok, [&](int i) { return fsub(x[i], yy(i)); }); break;
            case 2: arith(to, ok, [&](int i) { return fadd(a[i], fmul(x[i], yy(i))); }); break; case 3: arith(to, ok, [&](int i) { return fsub(a[i], fmul(x[i], yy(i))); }); break; case 6: arith(to, ok, [&](int i) { return fmul(x[i], yy(i)); }); break;
            case 4: put(to, ok, [&](int i) { return key(x[i]) >= key(yy(i)) ? x[i] : yy(i); }); break; case 5: put(to, ok, [&](int i) { return key(x[i]) <= key(yy(i)) ? x[i] : yy(i); }); break; } };
        auto YB = [&](int) { return y[bc]; }; auto YV = [&](int i) { return y[i]; }; auto YQ = [&](int) { return c.q; }; auto YI = [&](int) { return c.i; };
        auto rot = [](int i) { return i == 0 ? 1 : i == 1 ? 2 : 0; }; auto rot2 = [](int i) { return i == 0 ? 2 : i == 1 ? 0 : 1; };
        if (!sp) {
            if (fn < 28) { static const int k[] = {0, 1, 2, 3, 4, 5, 6}; kind(k[fn >> 2], YB); return true; }
            switch (fn) { case 28: kind(6, YQ); return true; case 29: kind(4, YI); return true; case 30: kind(6, YI); return true; case 31: kind(5, YI); return true; case 32: kind(0, YQ); return true; case 33: kind(2, YQ); return true; case 34: kind(0, YI); return true; case 35: kind(2, YI); return true;
                case 36: kind(1, YQ); return true; case 37: kind(3, YQ); return true; case 38: kind(1, YI); return true; case 39: kind(3, YI); return true; case 40: kind(0, YV); return true; case 41: kind(2, YV); return true; case 42: kind(6, YV); return true; case 43: kind(4, YV); return true;
                case 44: kind(1, YV); return true; case 45: kind(3, YV); return true; case 47: kind(5, YV); return true; case 46: arith(to, ok, [&](int i) { return i == 3 ? 0 : fsub(a[i], fmul(x[rot(i)], y[rot2(i)])); }); return true; }
            return false;
        }
        const int k = idx - 64, fsf = w >> 21 & 3, ftf = w >> 23 & 3;
        if (k < 16) { kind(k >> 2, YB); return true; } if (k >= 24 && k < 28) { kind(6, YB); return true; }
        if (k >= 16 && k < 24) { static const int sh[] = {0, 4, 12, 15}; const int n = sh[k & 3]; put(V[ft], ft, [&](int i) { return k < 20 ? fromint(x[i], n) : (u32)toint(x[i], n); }); return true; }
        switch (k) {
        case 28: kind(6, YQ); return true; case 29: put(V[ft], ft, [&](int i) { return x[i] & 0x7FFFFFFF; }); return true; case 30: kind(6, YI); return true;
        case 31: { u32 r = 0; const s64 l = key(y[3] & 0x7FFFFFFF); for (int i = 0; i < 3; i++) r |= (key(x[i]) > l) << 2 * i | (key(x[i]) < -l) << (2 * i + 1); c.clip = (c.clip << 6 | r) & 0xFFFFFF; return true; }
        case 32: kind(0, YQ); return true; case 33: kind(2, YQ); return true; case 40: kind(0, YV); return true; case 41: kind(2, YV); return true; case 42: kind(6, YV); return true; case 44: kind(1, YV); return true; case 45: kind(3, YV); return true;
        case 46: arith(to, ok, [&](int i) { return i == 3 ? 0 : fmul(x[rot(i)], y[rot2(i)]); }); return true; case 47: return true;
        case 48: put(V[ft], ft, [&](int i) { return x[i]; }); return true; case 49: put(V[ft], ft, [&](int i) { return x[(i + 1) & 3]; }); return true;
        case 56: c.q = fdiv(x[fsf], y[ftf]); return true; case 57: c.q = enc(sqrtl(fabsl(val(y[ftf])))); return true; case 58: c.q = val(y[ftf]) == 0 ? ((x[fsf] ^ y[ftf]) & 0x80000000u) | 0x7FFFFFFF : enc(val(x[fsf]) / sqrtl(fabsl(val(y[ftf])))); return true; case 59: return true;
        case 61: put(V[ft], ft, [&](int) { return (u32)(s32)(s16)c.vi[fs & 15]; }); return true;
        case 65: put(V[ft], ft, [&](int) { return c.rr; }); return true; case 64: c.rr = 0x3F800000u | ((c.rr << 1 | ((c.rr >> 4 ^ c.rr >> 22) & 1)) & 0x7FFFFF); put(V[ft], ft, [&](int) { return c.rr; }); return true;
        case 66: c.rr = 0x3F800000u | (x[fsf] & 0x7FFFFF); return true; case 67: c.rr = 0x3F800000u | ((c.rr ^ x[fsf]) & 0x7FFFFF); return true; }
        return false; }
    }
    return false;
}
