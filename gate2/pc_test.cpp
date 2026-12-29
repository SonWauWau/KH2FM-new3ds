/* PC check: do all versions of the 20 test functions give the same results? pc_test [seeds] */
#include "lean_rt.h"
#include "common.h"
#include <sys/mman.h>
#include <xmmintrin.h>
extern const Variant v_orig, v_small, v_fast, v_nochk, v_abi;
R5900Context* orig_ctx(void); LCtx* ctx_v_small(void); LCtx* ctx_v_fast(void); LCtx* ctx_v_nochk(void); LCtx* ctx_v_abi(void);
int res_v_small(uint32_t, const Args*, int); int res_v_fast(uint32_t, const Args*, int);
static uint8_t A[REGION_BYTES], B[REGION_BYTES]; static uint32_t rs = 1; static uint32_t rnd(void) { return (rs = rs * 1664525u + 1013904223u) >> 8; }
static uint32_t where(size_t o) { for (int r = 0; r < REGIONS; r++) { if (o < region[r].n) return region[r].a + (uint32_t)o; o -= region[r].n; } return 0; }
static long bad; static const char* tag;
static void fail(const Kern& K, const char* v, const char* what, uint32_t at, uint32_t a, uint32_t b) { if (bad++ < 40) printf("  %s %s %s: %s 0x%x: %08x, expected %08x\n", tag, K.name, v, what, at, b, a); }
/* registers of tools/lean_sum.py: which a function may read, which its callers need afterwards. Bit numbers as in its REGS. */
static const struct { uint32_t a; uint64_t rd[4], need[4]; } masks[] = {
#include "masks33.inc"
};
static const uint64_t* mk; static bool is(const uint64_t* m, int b) { return !m || m[b >> 6] >> (b & 63) & 1; }
static uint32_t fbits(float f) { return gm_f2b(f); }
/* registers: PS2Recomp's context against the lean one, all of them */
static void ctxcmp(const Kern& K, const char* v, const R5900Context* o, const LCtx* l)
{
    for (int i = 1; i < 32; i++) { uint64_t p[2]; memcpy(p, &o->r[i], 16); if (is(mk, i) && p[0] != l->g[i]) fail(K, v, "register", i, (uint32_t)p[0], (uint32_t)l->g[i]); if (is(mk, 32 + i) && p[1] != l->h_[i]) fail(K, v, "register high", i, (uint32_t)p[1], (uint32_t)l->h_[i]); }
    for (int i = 0; i < 32; i++) if (is(mk, 64 + i) && fbits(o->f[i]) != fbits(l->f_[i])) fail(K, v, "f", i, fbits(o->f[i]), fbits(l->f_[i]));
    for (int i = 1; i < 32; i++) for (int q = 0; q < 4; q++) if (is(mk, 96 + 4 * i + q) && memcmp((const float*)&o->vu0_vf[i] + q, &l->v_[i][q], 4)) fail(K, v, "vf", i * 16 + q, *((const uint32_t*)&o->vu0_vf[i] + q), gm_f2b(l->v_[i][q]));
    if (mk) { if (is(mk, 228) && (o->fcr31 & ~0x800000u) != l->fc) fail(K, v, "fcr31", 0, o->fcr31, l->fc); if (is(mk, 229) && (o->fcr31 >> 23 & 1) != l->cc) fail(K, v, "condition", 0, 0, 0); return; }
    if (memcmp(&o->vu0_acc, l->a_, 16)) fail(K, v, "acc", 0, 0, 0);
    if (o->fcr31 != (l->fc | l->cc << 23)) fail(K, v, "fcr31", 0, o->fcr31, l->fc | l->cc << 23); if (fbits(o->f_acc) != fbits(l->fa)) fail(K, v, "f_acc", 0, 0, 0);
    if (fbits(o->vu0_q) != fbits(l->q_)) fail(K, v, "q", 0, fbits(o->vu0_q), fbits(l->q_)); if (o->lo != l->lo_ || o->hi != l->hi_) fail(K, v, "lo/hi", 0, 0, 0);
}
static void ctxclear(LCtx* c) { memset((LHot*)c, 0, sizeof(LHot)); c->q_ = 1.0f; }
/* junk in every register the function should not read and nobody needs from it */
static void ctxjunk(LCtx* c, const uint64_t* rd, const uint64_t* need)
{
    for (int i = 1; i < 32; i++) {
        if (i != 29 && i != 31 && !is(rd, i) && !is(need, i)) c->g[i] = 0xDEADDEAD00000000ull + i * 77777; if (!is(rd, 32 + i) && !is(need, 32 + i)) c->h_[i] = 0xDEADDEAD11111111ull * i;
        for (int q = 0; q < 4; q++) if (!is(rd, 96 + 4 * i + q) && !is(need, 96 + 4 * i + q)) c->v_[i][q] = 1e9f * i;
    }
    for (int i = 0; i < 32; i++) if (!is(rd, 64 + i) && !is(need, 64 + i)) c->f_[i] = -7e8f * i;
    if (!is(rd, 229)) c->cc = 1;
}
static uint32_t odd[] = {0x7FFFFFFF, 0xFFFFFFFF, 0x7F800000, 0xFF800000, 0x7F800001, 0x7F7FFFFF, 0, 0x80000000, 0x00000001, 0x80400000, 0x00800000, 0x7F000000, 0x3F800000, 0xFF7FFFFF};
/* which: 0 PS2Recomp, 1 small, 2 fast, 3 without checks, 4 native, 5 small and 6 fast with stops at random safe points */
static uint32_t pass(const Kern& K, int which, uint32_t seed, int special, uint32_t* ret, uint8_t* copy, long* stops)
{
    ram_reset(); bench_seed(seed); rs = seed * 7 + 1; const uint32_t p = which == 4 ? (uint32_t)(uintptr_t)ram : 0; Args a[16]; memset(a, 0, sizeof(a));
    for (int k = 0; k < K.count; k++) K.setup(p, k, &a[k]);
    if (special) {                                 /* strange numbers in the float data */
        const char* n = K.name; uint32_t lo = 0, len = 0; int fa = 0;
        if (!strcmp(n, "det3")) { lo = 0x800000; len = 0x400; } else if (!strcmp(n, "hermite") || !strcmp(n, "wrap")) fa = 1;
        else if (!strcmp(n, "camera")) { lo = 0x900040; len = 0x40; } else if (!strcmp(n, "cull")) { lo = 0x800000; len = 0xe00; } else if (!strcmp(n, "depthsort")) { lo = 0x900100; len = 0x40; }
        else if (!strcmp(n, "effect")) { lo = 0x900010; len = 0x40; } else if (!strcmp(n, "onscreen")) { lo = 0x3a7b70; len = 0x40; }
        if (len) for (int i = 0; i < 1 + (int)(len >> 6); i++) { const uint32_t v = odd[rnd() % 14]; memcpy(ram + lo + (rnd() % (len / 4)) * 4, &v, 4); }
        if (len && rnd() % 2) { const uint32_t v = odd[rnd() % 14], at = !strcmp(n, "camera") ? 0x900000 + 2928 : lo; memcpy(ram + at + (rnd() % 8) * 4, &v, 4); }
        if (fa) for (int k = 0; k < K.count; k++) if (rnd() % 2) a[k].f[strcmp(n, "wrap") ? rnd() % 7 : 0] = gm_b2f(strcmp(n, "wrap") ? odd[rnd() % 14] : odd[6 + rnd() % 5]);
    }
    const Variant* V[] = {&v_orig, &v_small, &v_fast, &v_nochk, 0, 0, 0, &v_abi};
    for (int k = 0; k < K.count; k++) {
        ret[k] = 0;
        if (which == 4) { ret[k] = K.native(&a[k]); if (K.ret == RET_PTR && ret[k]) ret[k] = unptr(ret[k]); continue; }
        if (which == 5 || which == 6) { *stops += (which == 5 ? res_v_small : res_v_fast)(K.addr, &a[k], rnd() % (rnd() & 1 ? 60 : 4000)) - 1; } else V[which]->run(K.addr, &a[k]);
        const Variant* v = which == 5 || which == 6 ? V[which - 4] : V[which];
        ret[k] = K.ret == RET_NONE ? 0 : K.ret == RET_FLOAT ? fbits(v->retf()) : v->reti();
    }
    ptr_skip = !strcmp(K.name, "anim"); return ram_sum(which == 4 ? K.ptrs : 0, copy);
}
int main(int argc, char** argv)
{
    const int seeds = argc > 1 ? atoi(argv[1]) : 300;
    _mm_setcsr(_mm_getcsr() | 0xE040);             /* round toward zero, flush denormals: results and operands */
    ram = nb = (uint8_t*)mmap((void*)0x68000000, 0x2000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (ram == MAP_FAILED || mmap((void*)(uintptr_t)GM_CTX, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) { puts("no memory"); return 1; }
    new ((void*)(uintptr_t)GM_CTX) LCtx();
    static const char* nm[] = {"PS2Recomp", "lean small", "lean fast", "lean without float checks", "native", "lean small with stops", "lean fast with stops", "lean fast with junk in unneeded registers"};
    long stops = 0, runs = 0;
    for (int sp = 0; sp < 2; sp++) for (int i = 0; i < nkerns; i++) {
        const Kern& K = kerns[i]; const long b0 = bad; tag = sp ? "special floats" : "normal";
        const int n = !strcmp(K.name, "crctable") ? 1 + seeds / 100 : seeds;
        for (int s = 0; s < n; s++) {
            uint32_t r0[16], r[16]; R5900Context* o = orig_ctx(); new (o) R5900Context(); orig_ctx();
            const uint32_t h = pass(K, 0, s * 977 + 5, sp, r0, A, 0); runs += K.count;
            for (int w = 1; w < 8; w++) {
                if (sp && (w == 3 || w == 4)) continue;             /* those two do not claim special floats */
                LCtx* c = w == 1 || w == 5 ? ctx_v_small() : w == 3 ? ctx_v_nochk() : w == 7 ? ctx_v_abi() : ctx_v_fast(); ctxclear(c); mk = 0; if (w == 2 || w == 3 || w == 6 || w == 7) for (auto& q : masks) if (q.a == K.addr) { mk = q.need; ctxjunk(c, q.rd, q.need); }
                if (pass(K, w, s * 977 + 5, sp, r, B, &stops) != h) for (size_t q = 0; q < REGION_BYTES; q += 4) if (memcmp(A + q, B + q, 4)) { fail(K, nm[w], "memory", where(q), *(uint32_t*)(A + q), *(uint32_t*)(B + q)); break; }
                for (int k = 0; k < K.count; k++) if (r[k] != r0[k]) { fail(K, nm[w], "result of call", k, r0[k], r[k]); break; }
                if (w != 4) ctxcmp(K, nm[w], o, c);
            }
        }
        if (bad != b0) printf("%s %s: %ld differences\n", tag, K.name, bad - b0);
    }
    for (int i = 0; i < nkerns; i++) { uint32_t r[16]; uint32_t h = pass(kerns[i], 0, 5, 0, r, 0, 0); for (int k = 0; k < kerns[i].count; k++) h = (h ^ r[k]) * 16777619u; printf("%s=%08x%s", kerns[i].name, h, i % 5 == 4 ? "\n" : " "); }
    printf("%ld calls per version, %ld stops at safe points, %ld differences\n", runs, stops, bad); return bad != 0;
}
