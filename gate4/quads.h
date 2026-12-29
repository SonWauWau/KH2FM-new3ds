/* The square particles of the game's effects (function 0x217D80, the loops 0x21A21C with and 0x219914 without a texture): the same work as the translated code, bit for bit, in a function of its own.
   Reads the list of squares (four corners each, by number), leaves out what is not visible, writes the corners for the vector unit. A square with a strange number in it is left to the translated code (returns false).
   gate4/build.py puts this text into the game's code; QUADTEST=1 there compares both on every square. */
#ifndef KH2_QUADS
#define KH2_QUADS
struct Quads
{
    const uint8_t* p; uint8_t* out; int32_t left, n;                                          /* moves on: next square, place for the result, squares left, squares written */
    const uint8_t* corner; const float *mul, *add, *hi, *lo; const int32_t* uv; const float* mid; float far_, guard; uint32_t cull, uvmask, one, mask[4]; uint32_t base, one_hi;
    /* what the translated loop leaves in registers that others may still look at (one function stores such a rest along with its own number): so that the whole memory stays the same */
    const uint8_t *drawn, *last; bool last_drawn, last_culled; uint64_t h2, h3; uint32_t g3; float v1[2], v2[2], v2w;
};
static inline __attribute__((always_inline)) int32_t q_key(int32_t b) { return b ^ (int32_t)((uint32_t)(b >> 31) >> 1); }      /* order of floats as whole numbers; its own inverse */
struct QuadBox { int32_t k[6]; struct { int32_t lo, hi; } far_[2], guard[2], z, in[2]; bool ok; };
static __attribute__((noinline)) int32_t q_edge(float k, float l, bool up)      /* up: the largest x with x - k <= l. else the smallest with x - k >= -l */
{
    const int32_t L = vu_key(l), a = L < 0 ? -L : L; auto good = [&](int64_t t) { const int32_t d = vu_key(gm_sub(gm_b2f((uint32_t)q_key((int32_t)t)), k)); return up ? d <= a : d >= -a; };
    const int64_t end = up ? INT32_MAX : INT32_MIN, s = up ? 1 : -1; int64_t g = q_key((int32_t)gm_f2b(up ? gm_add(k, gm_b2f(gm_f2b(l) & 0x7FFFFFFFu)) : gm_sub(k, gm_b2f(gm_f2b(l) & 0x7FFFFFFFu)))), b, step = 1;
    if (good(g)) { for (;;) { b = g + s * step; if (s * (b - end) > 0) { if (good(end)) return (int32_t)end; b = end; break; } if (!good(b)) break; g = b; step *= 2; } }
    else { b = g; for (;;) { g = b - s * step; if (g > INT32_MAX) g = INT32_MAX; if (g < INT32_MIN) g = INT32_MIN; if (good(g)) break; if (g == (up ? INT32_MIN : INT32_MAX)) return (int32_t)g; b = g; step *= 2; } }
    while (s * (b - g) > 1) { const int64_t m = g + (b - g) / 2; if (good(m)) g = m; else b = m; } return (int32_t)g;
}
static __attribute__((noinline)) void q_box(QuadBox& b, const Quads& q)
{
    for (int i = 0; i < 2; i++) { b.far_[i].lo = q_edge(q.mid[i], q.far_, false); b.far_[i].hi = q_edge(q.mid[i], q.far_, true); b.guard[i].lo = q_edge(q.mid[i], q.guard, false); b.guard[i].hi = q_edge(q.mid[i], q.guard, true); b.in[i].lo = b.far_[i].lo > b.guard[i].lo ? b.far_[i].lo : b.guard[i].lo; b.in[i].hi = b.far_[i].hi < b.guard[i].hi ? b.far_[i].hi : b.guard[i].hi; }
    b.z.lo = q_edge(q.mid[2], q.mid[3], false); b.z.hi = q_edge(q.mid[2], q.mid[3], true); b.ok = true;
    for (int i = 0; i < 2; i++) b.ok = b.ok && b.in[i].lo <= b.in[i].hi && b.guard[i].hi < 0x7F800000 && b.guard[i].lo > q_key((int32_t)0xFF800000u); b.ok = b.ok && b.z.lo <= b.z.hi;
}
struct QuadShade { uint32_t gen; int32_t v; float f; uint32_t no; }; static QuadShade q_shade[4][256]; static uint32_t q_gen = 1; static float q_had[16];
static __attribute__((noinline)) int32_t q_new_shade(const Quads& q, int c, uint32_t x)
{
    float r = gm_add(gm_mul((float)(int32_t)x, q.mul[c]), q.add[c]); r = gm_min(r, q.hi[c]); r = gm_max(r, q.lo[c]); q_shade[c][x] = {q_gen, gm_cvtw(r), (float)(int32_t)x, 0}; return q_shade[c][x].v;
}
static inline __attribute__((always_inline)) int32_t q_cvt(float a)
{
#ifdef __arm__
    return (int32_t)a;
#else
    return gm_cvtw(a);
#endif
}
/* the loop 0x21AAE4: corners (three whole numbers of 16 bits) times a matrix (four columns), divided by their depth; behind the eye: 0 0 0 1. Gives back how many it did (it stops at a strange one) */
static __attribute__((noinline)) uint32_t gm_places(const uint8_t* p, float* o, uint32_t n, const float* m)
{
    for (int i = 0; i < 16; i++) if (gm_f2b(m[i]) << 1 > 0xA7000000u) return 0; const float m0 = m[0], m1 = m[1], m2 = m[2], m3 = m[3], m4 = m[4], m5 = m[5], m6 = m[6], m7 = m[7], m8 = m[8], m9 = m[9], m10 = m[10], m11 = m[11], m12 = m[12], m13 = m[13], m14 = m[14], m15 = m[15];
    for (uint32_t i = 0; i < n; i++, p += 6, o += 4)
    {
        const int16_t* s = (const int16_t*)p; const float x = s[0], y = s[1], z = s[2], w = m3 * x + m7 * y + m11 * z + m15; const int32_t b = (int32_t)gm_f2b(w);
        if (GM_UNLIKELY(b <= 0x35800000)) { if (b >= 0x00800000) return i; o[0] = o[1] = o[2] = 0; o[3] = 1; continue; }
        const float q = 1.0f / w; o[0] = (m0 * x + m4 * y + m8 * z + m12) * q; o[1] = (m1 * x + m5 * y + m9 * z + m13) * q; o[2] = (m2 * x + m6 * y + m10 * z + m14) * q; o[3] = q;
    }
    return n;
}
template <bool TEX> static __attribute__((noinline)) void q_rest(Quads& q)
{
    if (!q.last) return; auto at = [&](const uint8_t* p, int i) { return (const float*)(q.corner + ((const gm_u16*)(p + 16))[i] * 16); }; q.g3 = q.last_culled ? q.base + ((const gm_u16*)(q.last + 16))[1] * 16 + 1 : 2065;
    if (const uint8_t* p = q.drawn) { const float *a = at(p, 0), *b = at(p, 1); q.h2 = ((uint32_t)gm_cvtw(a[2] * 16.0f) & q.mask[2]) | (uint64_t)(gm_f2b(a[3]) & q.mask[3]) << 32; q.h3 = ((uint32_t)gm_cvtw(b[2] * 16.0f) & q.mask[2]) | (uint64_t)(gm_f2b(b[3]) & q.mask[3]) << 32; q.v2w = gm_b2f(TEX ? q.one_hi + (uint32_t)q.uv[3] : (uint32_t)q_new_shade(q, 3, ((const gm_u32*)p)[1] >> 24)); }
    const uint8_t* p = q.last; const gm_u32* c = (const gm_u32*)p; if (q.last_drawn) for (int k = 0; k < 2; k++) { float* v = k ? q.v2 : q.v1; if (TEX) { const uint32_t t = c[6 + k] & q.uvmask; v[0] = (float)(int32_t)((t & 0xFFFF) + q.uv[0]) * 0.000244140625f; v[1] = (float)(int32_t)((t >> 16) + q.uv[1]) * 0.000244140625f; } else { v[0] = gm_b2f((uint32_t)q_new_shade(q, 0, c[k] & 255)); v[1] = gm_b2f((uint32_t)q_new_shade(q, 1, c[k] >> 8 & 255)); } }
    else if (!q.last_culled) for (int i = 0; i < 2; i++) { q.v1[i] = gm_sub(at(p, 0)[i], q.mid[i]); q.v2[i] = gm_sub(at(p, 1)[i], q.mid[i]); }
}
template <bool TEX> static __attribute__((noinline)) bool gm_quads(Quads& s)
{
    s.drawn = s.last = nullptr; s.last_drawn = s.last_culled = false;
    static QuadBox box; const Quads q = s; { int32_t k[6]; memcpy(k, q.mid, 16); memcpy(k + 4, &q.far_, 4); memcpy(k + 5, &q.guard, 4); if (memcmp(k, box.k, 24) || !box.ok) { q_box(box, q); memcpy(box.k, k, 24); } } if (!box.ok) return false; const uint8_t *drawn = nullptr, *culled = nullptr;
    { float h[16]; memcpy(h, q.mul, 16); memcpy(h + 4, q.add, 16); memcpy(h + 8, q.hi, 16); memcpy(h + 12, q.lo, 16); if (memcmp(h, q_had, 64)) { memcpy(q_had, h, 64); if (!++q_gen) { memset(q_shade, 0, sizeof(q_shade)); q_gen = 1; } } }
    const QuadBox& B = box; const uint32_t gen = q_gen, wx = (uint32_t)B.in[0].hi - (uint32_t)B.in[0].lo, wy = (uint32_t)B.in[1].hi - (uint32_t)B.in[1].lo, wz = (uint32_t)B.z.hi - (uint32_t)B.z.lo; const int32_t lx = B.in[0].lo, ly = B.in[1].lo, lz = B.z.lo; const bool plus = lx >= 0 && ly >= 0 && lz >= 0;      /* nothing below zero can be inside: then the bits of the floats can be compared as they are (a sign bit makes them far too large) */
    const int32_t o0 = TEX ? q.uv[0] : 0, o1 = TEX ? q.uv[1] : 0; const float uz = TEX ? (float)(int32_t)(q.one + (uint32_t)q.uv[2]) * 0.000244140625f : 0;
    const uint8_t* p = q.p; uint8_t* out = q.out; int32_t left = q.left, n = q.n; bool fine = true; enum { REC = TEX ? 40 : 24, ONE = TEX ? 48 : 32 };
    do
    {
        const gm_u16* ix = (const gm_u16*)(p + 16); const float* c[4]; __builtin_prefetch(p + 96); uint32_t in = 0;
        for (int i = 0; i < 4; i++) { c[i] = (const float*)(q.corner + ix[i] * 16); }
        if (q.cull)      /* seen from behind? */
        {
            const float ax = c[0][0] - c[1][0], ay = c[0][1] - c[1][1], bx = c[2][0] - c[1][0], by = c[2][1] - c[1][1], z = ax * by - bx * ay; const uint32_t b = gm_f2b(z);
            if (GM_UNLIKELY(b << 1 >= 0xFF000000u)) { fine = false; break; } if (b < 0xBD800000u) { culled = p; goto next; }      /* > -1/16 */
        }
        if (plus) { uint32_t far1 = 0;
#pragma GCC unroll 4
            for (int i = 0; i < 4; i++) { const gm_u32* v = (const gm_u32*)c[i]; const uint32_t x = v[0], y = v[1], z = v[2]; if (x - (uint32_t)lx > wx) far1 = 1; if (y - (uint32_t)ly > wy) far1 = 1; if (z - (uint32_t)lz > wz) far1 = 1; } in = far1; }
        else for (int i = 0; i < 4; i++) { const gm_u32* v = (const gm_u32*)c[i]; in |= (uint32_t)((uint32_t)(q_key((int32_t)v[0]) - lx) > wx) | (uint32_t)((uint32_t)(q_key((int32_t)v[1]) - ly) > wy) | (uint32_t)((uint32_t)(q_key((int32_t)v[2]) - lz) > wz); }
        if (in)
        {
            int32_t mn[3] = {INT32_MAX, INT32_MAX, INT32_MAX}, mx[3] = {INT32_MIN, INT32_MIN, INT32_MIN}; for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) { const int32_t t = q_key((int32_t)((const gm_u32*)c[i])[k]); if (t < mn[k]) mn[k] = t; if (t > mx[k]) mx[k] = t; }
            bool out_ = mx[2] < B.z.lo || mn[2] > B.z.hi; for (int k = 0; k < 2; k++) out_ = out_ || mx[k] < B.far_[k].lo || mn[k] > B.far_[k].hi || mx[k] > B.guard[k].hi || mn[k] < B.guard[k].lo;
            if (out_) goto next; if (mx[2] >= 0x7F800000 || mn[2] <= q_key((int32_t)0xFF800000u)) { fine = false; break; }
        }
        {
            const gm_u32* col = (const gm_u32*)p; const gm_u32* tx = (const gm_u32*)(p + 24); gm_u32* o = (gm_u32*)out; uint32_t had = 0; int32_t v0 = 0, v1 = 0, v2 = 0, v3 = 0; float al = 0;
            if (TEX) { bool big = false; for (int i = 0; i < 4; i++) if (((const gm_u32*)c[i])[3] << 1 > 0xD0000000u) big = true; if (GM_UNLIKELY(big)) { fine = false; break; } }      /* 1 / depth beyond 2^40: only then a product could get too large */
#pragma GCC unroll 4
            for (int i = 0; i < 4; i++)
            {
                const uint32_t a = col[i]; const float x = c[i][0], y = c[i][1], z = c[i][2], w = c[i][3];
                if (!i || a != had)
                {
                    had = a; const QuadShade *s0 = &q_shade[0][a & 255], *s1 = &q_shade[1][a >> 8 & 255], *s2 = &q_shade[2][a >> 16 & 255], *s3 = &q_shade[3][a >> 24];
                    v0 = GM_UNLIKELY(s0->gen != gen) ? q_new_shade(q, 0, a & 255) : s0->v; v1 = GM_UNLIKELY(s1->gen != gen) ? q_new_shade(q, 1, a >> 8 & 255) : s1->v; v2 = GM_UNLIKELY(s2->gen != gen) ? q_new_shade(q, 2, a >> 16 & 255) : s2->v; v3 = GM_UNLIKELY(s3->gen != gen) ? q_new_shade(q, 3, a >> 24) : s3->v; al = s3->f;
                }
                if (TEX)
                {
                    const uint32_t t = tx[i] & q.uvmask; float* f = (float*)o; f[0] = (float)(int32_t)((t & 0xFFFF) + o0) * 0.000244140625f * w; f[1] = (float)(int32_t)((t >> 16) + o1) * 0.000244140625f * w; f[2] = uz * w; f[3] = al; o += 4;
                }
                o[0] = v0; o[1] = v1; o[2] = v2; o[3] = v3;
                o[4] = (uint32_t)q_cvt(x * 16.0f) & q.mask[0]; o[5] = (uint32_t)q_cvt(y * 16.0f) & q.mask[1]; o[6] = (uint32_t)q_cvt(z * 16.0f) & q.mask[2]; o[7] = i < 2 ? 0x8000u : gm_f2b(w) & q.mask[3]; o += 8;
            }
        }
        out += ONE * 4; n++; drawn = p;
    next:
        left--; p += REC;
    } while (n < 8 && left > 0);
    s.p = p; s.out = out; s.left = left; s.n = n; s.drawn = drawn; if (p != q.p) { s.last = p - REC; s.last_drawn = s.last == drawn; s.last_culled = s.last == culled; } q_rest<TEX>(s); return fine;
}
#endif
