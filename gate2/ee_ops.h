/* Instructions that PS2Recomp writes wrongly, written as the PS2 does them. tools/fix_ops.py puts calls of these into PS2Recomp's text; tools/ops_test.py
 * compares every instruction with tools/ops_ref.h. Used by both versions: PS2Recomp's text (orig.cpp, mass_orig.h) and the lean one (lean_rt.h). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#define EE_IN static inline __attribute__((always_inline))
EE_IN uint32_t ee_f2b(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }
EE_IN float ee_b2f(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }
/* the vector unit: x / 0 is the largest number, with the sign of x / y (0x7FFFFFFF on the PS2; that is no number for the host, so its own largest one, as PCSX2 does) */
EE_IN float vu_max(float x, float y) { return ee_b2f(((ee_f2b(x) ^ ee_f2b(y)) & 0x80000000u) | 0x7F7FFFFFu); }
/* order of the PS2's numbers as integers: exponent 0 is 0, exponent 255 is one more ordinary exponent */
EE_IN int32_t vu_key(float f) { const uint32_t b = ee_f2b(f); return !(b & 0x7F800000u) ? 0 : (int32_t)b < 0 ? -(int32_t)(b & 0x7FFFFFFFu) : (int32_t)b; }
/* clip flags: bit 0 x > |w|, bit 1 x < -|w|, then y, then z; the older ones move up */
EE_IN uint32_t vu_clip(uint32_t old, float x, float y, float z, float w)
{
    const int32_t a = vu_key(x), b = vu_key(y), c = vu_key(z), k = vu_key(w), l = k < 0 ? -k : k;
    return (old << 6 | (uint32_t)(a > l) | (uint32_t)(a < -l) << 1 | (uint32_t)(b > l) << 2 | (uint32_t)(b < -l) << 3 | (uint32_t)(c > l) << 4 | (uint32_t)(c < -l) << 5) & 0xFFFFFFu;
}
/* MAC flags of one lane (0 x .. 3 w) of a result: zero in bit 3 - lane, sign in bit 7 - lane. fix_ops.py only asks for the lanes that the game reads */
EE_IN uint32_t vu_mac(int lane, float r) { const uint32_t b = ee_f2b(r); return ((uint32_t)!(b & 0x7F800000u) | (b >> 31) << 4) << (3 - lane); }
/* sticky zero and sign flags of the status register, one more lane */
EE_IN uint32_t vu_sticky(uint32_t s, float r) { const uint32_t b = ee_f2b(r); return s | (uint32_t)!(b & 0x7F800000u) << 6 | (b >> 31) << 7; }
/* 128 bit integers: only the movie decoder uses these (pmflo and pdivw also the model drawing) */
#define EE_VEC(lo, hi) _mm_set_epi64x((int64_t)(hi), (int64_t)(lo))
EE_IN uint64_t ee_hi64(__m128i v) { uint64_t p[2]; memcpy(p, &v, 16); return p[1]; }
EE_IN uint64_t ee_sx(uint32_t v) { return (uint64_t)(int64_t)(int32_t)v; }
EE_IN uint64_t ee_quot(int32_t a, int32_t b) { return ee_sx(b == 0 ? (a < 0 ? 1u : ~0u) : b == -1 ? 0u - (uint32_t)a : (uint32_t)(a / b)); }
EE_IN uint64_t ee_rem(int32_t a, int32_t b) { return ee_sx(b == 0 ? (uint32_t)a : b == -1 ? 0u : (uint32_t)(a % b)); }
EE_IN __m128i ee_psllvw(__m128i t, __m128i s) { uint32_t v[4], n[4]; memcpy(v, &t, 16); memcpy(n, &s, 16); return EE_VEC(ee_sx(v[0] << (n[0] & 31)), ee_sx(v[2] << (n[2] & 31))); }
/* a: LO, HI and their upper halves, 64 bits each */
static inline __m128i ee_pmaddh(uint64_t* a, __m128i s, __m128i t)
{
    int16_t x[8], y[8]; uint32_t w[8]; memcpy(x, &s, 16); memcpy(y, &t, 16); memcpy(w, a, 32); static const uint8_t to[8] = {0, 1, 2, 3, 4, 5, 6, 7};      /* LO has products 0 1, HI 2 3, upper LO 4 5, upper HI 6 7 */
    for (int i = 0; i < 8; i++) w[to[i]] += (uint32_t)((int32_t)x[i] * y[i]);
    memcpy(a, w, 32); return _mm_set_epi32((int)w[6], (int)w[4], (int)w[2], (int)w[0]);
}
static inline __m128i ee_pmultw(uint64_t* a, __m128i s, __m128i t)
{
    int32_t x[4], y[4]; memcpy(x, &s, 16); memcpy(y, &t, 16); const int64_t p = (int64_t)x[0] * y[0], q = (int64_t)x[2] * y[2];
    a[0] = ee_sx((uint32_t)p); a[1] = ee_sx((uint32_t)(p >> 32)); a[2] = ee_sx((uint32_t)q); a[3] = ee_sx((uint32_t)(q >> 32)); return EE_VEC(p, q);
}
