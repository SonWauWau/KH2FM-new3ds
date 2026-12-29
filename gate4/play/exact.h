/* Put behind mass_orig.h when PS2Recomp's text is compiled for func.cpp: comparisons as the PS2 does them (exponent 255 is an ordinary exponent, exponent 0 is zero), and a mark at every conversion to an
 * integer that is too large: the PS2 gives the largest integer, the emulator the smallest. So neither of the two known differences hides a third one */
extern int mass_far, mass_cmp;
static inline bool odd_(float a) { return (ee_f2b(a) & 0x7F800000u) == 0x7F800000u; }
#define CMP_(a, b, op) ({ const float a_ = (float)(a), b_ = (float)(b); if (odd_(a_) || odd_(b_)) mass_cmp++; vu_key(a_) op vu_key(b_); })
#undef FPU_C_EQ_S
#undef FPU_C_OLT_S
#undef FPU_C_OLE_S
#undef FPU_C_LT_S
#undef FPU_C_LE_S
#define FPU_C_EQ_S(a, b) CMP_(a, b, ==)
#define FPU_C_OLT_S(a, b) CMP_(a, b, <)
#define FPU_C_LT_S(a, b) CMP_(a, b, <)
#define FPU_C_OLE_S(a, b) CMP_(a, b, <=)
#define FPU_C_LE_S(a, b) CMP_(a, b, <=)
static inline int32_t far_w(float f) { if ((ee_f2b(f) & 0x7FFFFFFFu) >= 0x4F000000u) mass_far++; return cvtw_sat(f); }
#undef FPU_CVT_W_S
#define FPU_CVT_W_S(a) far_w(a)
static inline __m128i far_i(__m128 v) { float f[4]; memcpy(f, &v, 16); for (float x : f) if ((ee_f2b(x) & 0x7FFFFFFFu) >= 0x4F000000u) mass_far++; return ftoi_sat(v); }
#undef _mm_cvttps_epi32
#define _mm_cvttps_epi32(v) far_i(v)
static inline __m128 mmx(__m128 a, __m128 b, int max) { float x[4], y[4]; memcpy(x, &a, 16); memcpy(y, &b, 16); for (int i = 0; i < 4; i++) { if (odd_(x[i]) || odd_(y[i])) mass_cmp++; const int32_t k = vu_key(x[i]), l = vu_key(y[i]); if (!(max ? k > l : k < l)) memcpy(&x[i], &y[i], 4); } __m128 r; memcpy(&r, x, 16); return r; }
#undef _mm_max_ps
#undef _mm_min_ps
#define _mm_max_ps(a, b) mmx(a, b, 1)
#define _mm_min_ps(a, b) mmx(a, b, 0)
#ifdef LIKE_PLAY      /* PLAYBUG=1 func.sh: with the emulator's own mistake in pmfhl.sh (MA_EE.cpp, PMFHL_SH: the lower half is joined with "or" without cutting its sign off), to show that nothing else differs */
#undef PS2_PMFHL_SH
template <class C> static inline __m128i like_play_sh(const C* c) { const uint64_t l[4] = {c->lo, c->hi, c->lo1, c->hi1}; uint32_t w[4]; auto s = [](uint32_t v) { const int32_t i = (int32_t)v; return (uint32_t)(i > 0x7FFF ? 0x7FFF : i < -0x8000 ? 0x8000 : i); }; for (int i = 0; i < 4; i++) w[i] = s((uint32_t)l[i]) | s((uint32_t)(l[i] >> 32)) << 16; return _mm_set_epi32(w[3], w[2], w[1], w[0]); }
#define PS2_PMFHL_SH(ctx) like_play_sh(ctx)
#endif
