/* The 20 test functions as native C++: the decompilation's source (kh2fm-decomp, branch fm-source) with the PS2 vector assembly written
 * as plain C++ and global variables read from the PS2 memory image. Plain floats, no PS2 special cases. */
#include "bench.h"
#include <math.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32; typedef int16_t s16; typedef int8_t s8; typedef float f32;
#define NI __attribute__((noinline))
#define PT(T, x) ((T*)(uintptr_t)(u32)(x))
#define GL(T, a) (*(T*)(nb + (a)))
template<class T> struct P32 { u32 a; T* get() const { return PT(T, a); } T* operator->() const { return get(); } operator T*() const { return get(); }
    P32& operator=(T* p) { a = (u32)(uintptr_t)p; return *this; } };
struct Vec { f32 x, y, z, w; };
struct Mat { Vec c[4]; };
static inline Vec mulv(const Mat* m, const Vec& v)
{
    return {m->c[0].x * v.x + m->c[1].x * v.y + m->c[2].x * v.z + m->c[3].x * v.w, m->c[0].y * v.x + m->c[1].y * v.y + m->c[2].y * v.z + m->c[3].y * v.w,
            m->c[0].z * v.x + m->c[1].z * v.y + m->c[2].z * v.z + m->c[3].z * v.w, m->c[0].w * v.x + m->c[1].w * v.y + m->c[2].w * v.z + m->c[3].w * v.w};
}
static NI f32 det3(const f32* o)
{
    f32 a = o[4] * o[8] - o[5] * o[7], b = o[3] * o[8] - o[5] * o[6], c = o[3] * o[7] - o[4] * o[6];
    return o[2] * c + (o[0] * a - o[1] * b);
}
static NI f32 hermite(f32 x, f32 p1, f32 a, f32 b, f32 p2, f32 c, f32 d)
{
    f32 t = x - p1, one = GL(f32, 0x36aa14), inv = one / (p2 - p1), sq = t * t, scale = GL(f32, 0x36aa18);
    f32 cube = sq * t, k = sq * scale, s = sq * inv, inv2 = inv * inv;
    cube = cube * inv2; k = k * inv2;
    f32 twice = (cube + cube) * inv;
    return a * ((twice - k) + one) + c * (k - twice) + b * ((cube - (s + s)) + t) + d * (cube - s);
}
static NI f32 wrap(f32 v)
{
    if (0.0f < v) { while (3.1415927f < v) v = v - 6.2831855f; } else { while (v < -3.1415927f) v = v + 6.2831855f; }
    return v;
}
static NI void decode(const s16* s, s32 index, f32* r)
{
    if (index == 0) { for (int i = 0; i < 6; i++) r[i] = (f32)s[i]; }
    else { f32 k = GL(f32, 0x348d30 + index * 4); for (int i = 0; i < 6; i++) r[i] = (f32)s[i] * k; }
}
static NI void matcopy(u32* o, s32 index, const Mat* src)
{
    Mat* d = PT(Mat, o[11]) + index;
    if (d != src) *d = *src;
    for (int c = 0; c < 4; c++) { d->c[c].y = -d->c[c].y; }
    for (int c = 0; c < 4; c++) { d->c[c].z = -d->c[c].z; }
}
static inline void norm(Vec* v)
{
    f32 l = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z), q = l != 0.0f ? 1.0f / l : 0.0f;
    v->x *= q; v->y *= q; v->z *= q;
}
static NI void normdot(u32* o)
{
    Vec a = *PT(Vec, o[0]); norm(&a);
    Vec b = *PT(Vec, o[1]); norm(&b);
    *(f32*)&o[0] = a.x * b.x + a.y * b.y + a.z * b.z;
}
static NI void camera(u8* o)
{
    u8* g = PT(u8, GL(u32, 0x4f35a0)); const Mat* m = (const Mat*)(g + 64);
    *(Vec*)(o + 96) = mulv(m, *(Vec*)(g + 2928));
    *(Vec*)(o + 128) = mulv(m, *(Vec*)(g + 2944));
    *(Vec*)(o + 16) = *(Vec*)(o + 96); *(Vec*)o = *(Vec*)(o + 128);
}
static NI s32 cull(const Vec* planes, const Vec* pts)
{
    for (int i = 0; i < 5; i++) for (int k = 0; k < 8; k++)
        if (0.0f <= pts[k].x * planes[i].x + pts[k].y * planes[i].y + pts[k].z * planes[i].z + planes[i].w) return 0;
    return 1;
}
struct DNode { f32 key; P32<Vec> vector; P32<DNode> next; };
struct DList { P32<DNode> head, tail; };
static NI void depthsort(Vec* v, DList* list, DNode* node, const Mat* m)
{
    v->w = GL(f32, 0x36dd5c);
    Vec r = mulv(m, *v);
    node->vector = v; node->key = r.z / r.w;
    DNode *cur = 0, *prev = 0;
    while ((cur = cur == 0 ? list->head : cur->next) != 0) { if (cur->key >= node->key) break; prev = cur; }
    if (prev == 0) {
        if (list->head.get() == 0) { list->tail = node; list->head = node; node->next = (DNode*)0; }
        else { node->next = list->head.get(); list->head = node; }
    } else if (prev == list->tail.get()) { prev->next = node; node->next = (DNode*)0; list->tail = node; }
    else { node->next = prev->next.get(); prev->next = node; }
}
struct PNode { u8 pad0[0x28]; s32 priority; u8 pad1[0x10]; P32<PNode> next; };
static NI void priority(PNode* o)
{
    P32<PNode>* L = &GL(P32<PNode>, 0x34dca0); PNode *prev = 0, *n;
    while ((n = prev ? prev->next.get() : L[0].get()) != 0) {
        s32 v = o->priority;
        if (v >= 0) { if (v < n->priority) break; }
        else { if (n->priority >= 0) { prev = n; continue; } if (v < n->priority) break; }
        prev = n;
    }
    if (prev == 0) {
        PNode* h = L[0];
        if (h == 0) { L[1] = o; L[0] = o; o->next = (PNode*)0; return; }
        o->next = h; L[0] = o; return;
    }
    if (prev == L[1].get()) { prev->next = o; o->next = (PNode*)0; L[1] = o; return; }
    o->next = prev->next.get(); prev->next = o;
}
struct Entry { u8 head[5], key, tail[2]; };
static NI Entry* lookup(s32 kind, s32 key)
{
    Entry *found = 0, *table = 0; s32 count = 0;
    switch (kind) {
    case 2: count = 2; table = &GL(Entry, 0x373af8); break;
    case 3: count = 6; table = &GL(Entry, 0x373ab0); break;
    case 4: count = 3; table = &GL(Entry, 0x373ae0); break;
    }
    if (key < 0) return table;
    for (s32 i = 0; i < count; i++) if (table[i].key == key) { found = &table[i]; break; }
    return found;
}
static NI void texrect(u8* o, s32* left, s32* right, s32* top, s32* bottom)
{
    s32 off = 0, w = 4096, h = 4096;
    switch (o[22]) { case 1: w = 2048; break; case 2: w = 1024; break; }
    switch (o[23]) { case 1: h = 2048; break; case 2: h = 1024; break; }
    switch (o[24]) { case 1: off = 1024; w += 1024; break; case 2: off = 2048; w += 2048; break; case 3: off = 3072; w += 3072; break; }
    *left = off + 16; *right = w - 16; *top = 16; *bottom = h - 16;
}
static NI void gauge(u8* o, s32 delta)
{
    s32 v = o[0x1b0] + delta;
    if (delta >= 0) {
        if (v >= 100) do {
            if (o[0x1b1] < o[0x1b2]) o[0x1b1]++;
            if (o[0x1b1] >= o[0x1b2]) { v = 100; break; }
            v -= 100;
        } while (v >= 100);
    } else if (v < 0) { if (o[0x1b1] != 0) { o[0x1b1]--; v += 100; } else v = 0; }
    o[0x1b0] = (u8)v;
}
struct Pair { s32 offset, amount; }; struct Table { Pair e[10]; };
static NI void addtable(u8* o)
{
    Table t = GL(Table, 0x36e860); s32 i = 0;
    if (t.e[0].offset != 0) { u8* b = o + 0xd80; do { b[t.e[i].offset] += (u8)t.e[i].amount; i++; } while (t.e[i].offset != 0); }
}
static NI void clear(u32* p)
{
    for (int i = 0; i < 20; i++) p[i] = 0;
    for (int i = 0; i < 3; i++) p[20 + i] = 0;
    for (int i = 0; i < 18; i++) p[23 + i] = 0;
    for (int i = 0; i < 9; i++) p[41 + i] = 0;
    p[51] = 0; p[50] = 0;
}
static NI void crctable(void)
{
    for (u32 i = 0; i < 256; i++) {
        u32 v = i << 24;
        for (int k = 0; k < 255; k++) v = v & 0x80000000u ? v << 1 ^ 0x04C11DB7u : v << 1;
        PT(u32, GL(u32, 0x35ecc0))[i] = v;
    }
}
/* animation step: 155e30 calls 155d80 twice, that calls 156058, 156080 and 1560a8 */
static NI u32 istype2(u8* o) { u32 p = *(u32*)(o + 52); return p ? PT(u8, *PT(u32, p + 1164))[431] == 2 : 0; }
static NI u32 istype3(u8* o) { u32 p = *(u32*)(o + 52); return p ? PT(u8, *PT(u32, p + 1164))[431] == 3 : 0; }
static NI u8 frame(u8* o, s32* rest, s32* step)
{
    u8* e = PT(u8, *PT(u32, *(u32*)(o + 0x34) + 0x48c)); u8 count = e[0x1b3]; f32 total = *(f32*)(e + 0x1b4);
    s32 size = (s32)(*(f32*)(e + 0x1b8) / (f32)count); *step = size;
    if (size == 0) { *rest = 0; return 0; }
    s32 v = (s32)total; u32 i = (u32)(v / size);
    if (i == count) { *rest = size; i--; } else *rest = v % size;
    return (u8)i;
}
static NI u32 stepframe(u8* o)
{
    if (istype2(o) || istype3(o)) {
        s32 a = 0, b = 0; u32 v = frame(o, &a, &b), old = o[15605];
        if (old != v) { if (old < v) o[15608] = 1; o[15605] = (u8)v; o[15607] = 1; }
        return v;
    }
    u32 p = *(u32*)(o + 52); if (!p) return 0;
    u32 v = PT(u8, *PT(u32, p + 1164))[433], cur = o[15604];
    if (cur != v) { if (cur < v) o[15608] = 1; o[15604] = (u8)v; o[15606] = 1; }
    return v;
}
static NI s32 anim(u8* o)
{
    u32 owner = *(u32*)(o + 52), table = 0x34a8c8;
    if (owner) switch (PT(u8, *PT(u32, owner + 1164))[431]) { case 2: table = 0x34a8f0; break; case 3: table = 0x34a8a0; break; }
    stepframe(o); return GL(s32, table + stepframe(o) * 4);
}
/* matrix chain: 209df0 calls 2f3d08 (matrix times matrix) three times and 2f3f98 (copy) */
static NI void matmul(Mat* r, const Mat* l, const Mat* rt) { Mat m = *l; for (int i = 0; i < 4; i++) r->c[i] = mulv(&m, rt->c[i]); }
static NI void matset(Mat* d, const Mat* s) { *d = *s; }
static NI void effect(u8* o, s32, u8* other)
{
    o += *PT(s32, *(u32*)(other + 12) + 4);
    matmul((Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 80), (Mat*)(o + 224), (Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 16));
    matmul((Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 80), &GL(Mat, 0x1d9e730), (Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 80));
    matset((Mat*)(o + 160), (Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 80));
    matmul((Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 80), &GL(Mat, 0x1d9e8c0), (Mat*)(PT(u8, GL(u32, 0x1d9e6e8)) + 80));
}
/* chunk search: 132180 calls 132208, 1320b0, 132130 and that calls 1320f0 */
static NI u32 rd0(const u8* p) { return (uintptr_t)p & 3 ? p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24 : *(const u32*)p; }
static NI u32 rd4(const u8* p) { return (uintptr_t)p & 3 ? p[4] | p[5] << 8 | p[6] << 16 | (u32)p[7] << 24 : *(const u32*)(p + 4); }
static NI u32 known(const u8* p) { if (!p) return 0; u32 v = rd0(p); return v == 0x41584554u || v == 0x43535655u || v == 0x594D445Fu || v == 0x354E4B5Fu; }
static NI const u8* nextchunk(const u8* p) { p += rd4(p) + 8; return known(p) ? p : 0; }
static NI const u8* chunk(const u8* p, s32 id)
{
    while (known(p) && rd0(p) != 0x354E4B5Fu) { if ((s32)rd0(p) == id) return p; p = nextchunk(p); }
    return 0;
}
/* point on screen: 159dc0 calls 106a18, 106a60 and 13a178 */
static NI u8* view(u8 in) { return &GL(u8, (in || GL(u8, 0x33cc44) ? 0x3a7b70 : 0x3a7d70) + GL(s32, 0x33cc40) * 256); }
static NI u8* proj(u8 in) { return &GL(u8, (in || GL(u8, 0x33cc44) ? 0x3a7f70 : 0x3a8090) + GL(s32, 0x33cc40) * 144); }
static NI s32* project(const Vec* v, const Mat* m)
{
    s32* r = &GL(s32, 0x3b8b40); Vec p = mulv(m, *v); f32 q = p.w != 0.0f ? 1.0f / p.w : 0.0f;
    r[0] = (s32)(p.x * q); r[1] = (s32)(p.y * q); r[2] = (s32)(p.z * q); r[3] = (s32)(p.w * q); r[0] -= 1792; r[1] -= 1840; return r;
}
static NI s32 onscreen(const Vec* v, const s32* b)
{
    Mat* l = (Mat*)view(1); u8* base = proj(1); Mat* r = base ? (Mat*)(base + 16) : 0; Mat m;
    for (int i = 0; i < 4; i++) m.c[i] = mulv(l, r->c[i]);
    s32* p = project(v, &m); s32 f = (p[0] < b[0]) << 2;
    if (b[1] < p[0]) f |= 8;
    f |= p[1] < b[2];
    if (b[3] < p[1]) f |= 2;
    if (p[2] < 1) f |= 0x10;
    if (4000000 < p[2]) f |= 0x20;
    return f;
}
NI uint32_t nat_empty(const Args* a) { asm volatile("" :: "r"(a) : "memory"); return 0; }

static u32 bits(f32 f) { u32 b; memcpy(&b, &f, 4); return b; }
#define N(name, ...) static u32 n_##name(const Args* a) { __VA_ARGS__; return 0; }
#define P(T, n) PT(T, a->i[n])
N(det3, return bits(det3(P(f32, 0)))) N(hermite, return bits(hermite(a->f[0], a->f[1], a->f[2], a->f[3], a->f[4], a->f[5], a->f[6])))
N(wrap, return bits(wrap(a->f[0]))) N(decode, decode(P(s16, 0), a->i[1], P(f32, 2))) N(matcopy, matcopy(P(u32, 0), a->i[1], P(Mat, 2)))
N(normdot, normdot(P(u32, 0))) N(camera, camera(P(u8, 0))) N(cull, return cull(P(Vec, 0), P(Vec, 1)))
N(depthsort, depthsort(P(Vec, 0), P(DList, 1), P(DNode, 2), P(Mat, 3))) N(priority, priority(P(PNode, 0)))
N(lookup, return (u32)(uintptr_t)lookup(a->i[0], a->i[1])) N(texrect, texrect(P(u8, 0), P(s32, 1), P(s32, 2), P(s32, 3), P(s32, 4)))
N(gauge, gauge(P(u8, 0), a->i[1])) N(addtable, addtable(P(u8, 0))) N(clear, clear(P(u32, 0))) N(crctable, crctable())
N(anim, return anim(P(u8, 0))) N(effect, effect(P(u8, 0), 0, P(u8, 2))) N(chunk, return (u32)(uintptr_t)chunk(P(u8, 0), a->i[1])) N(onscreen, return onscreen(P(Vec, 0), P(s32, 1)))
#undef P

/* Test data: the same numbers for every version. */
static u32 seed;
static u32 rnd(void) { return (seed = seed * 1664525u + 1013904223u) >> 8; }
static f32 rf(f32 lo, f32 hi) { return lo + (hi - lo) * (f32)(rnd() & 0xFFFF) * (1.0f / 65536.0f); }
#define AT(g) (ram + (g))
#define W32(g, v) (*(u32*)AT(g) = (u32)(v))
#define WF(g, v) (*(f32*)AT(g) = (v))
static void vecs(u32 g, int n, f32 lo, f32 hi) { for (int i = 0; i < n * 4; i++) WF(g + i * 4, rf(lo, hi)); }
static void rigid(u32 g, f32 t) { for (int i = 0; i < 16; i++) WF(g + i * 4, (i & 3) == 3 ? (i == 15 ? 1.0f : 0.0f) : i >= 12 ? rf(-t, t) : rf(-1, 1)); }
static const u32 AR = 0x800000, GLB = 0x900000;
#define S(name) static void s_##name(u32 p, int k, Args* a)
S(det3) { u32 b = AR + k * 0x40; for (int i = 0; i < 9; i++) WF(b + i * 4, rf(-2, 2)); a->i[0] = p + b; }
S(hermite) { f32 s = rf(0, 100), l = rf(1, 20); a->f[0] = s + l * rf(0.01f, 0.99f); a->f[1] = s; a->f[2] = rf(-3, 3); a->f[3] = rf(-1, 1); a->f[4] = s + l; a->f[5] = rf(-3, 3); a->f[6] = rf(-1, 1); }
S(wrap) { a->f[0] = rf(-10, 10); }
S(decode) { u32 b = AR + k * 0x40; for (int i = 0; i < 6; i++) *(s16*)AT(b + i * 2) = (s16)rnd(); a->i[0] = p + b; a->i[1] = k & 7; a->i[2] = p + b + 0x20; }
S(matcopy) { u32 b = AR + k * 0x140; W32(b + 44, p + b + 0x40); rigid(b + 0x100, 50); a->i[0] = p + b; a->i[1] = k % 3; a->i[2] = p + b + (k == 5 ? 0x40 + 0x80 : 0x100); if (k == 5) rigid(b + 0xc0, 50); }
S(normdot) { u32 b = AR + k * 0x40; W32(b, p + b + 16); W32(b + 4, p + b + 32); vecs(b + 16, 2, -5, 5); a->i[0] = p + b; }
S(camera) { u32 b = AR + k * 0xa0; if (!k) { W32(0x4f35a0, p + GLB); rigid(GLB + 64, 100); vecs(GLB + 2928, 2, -50, 50); } a->i[0] = p + b; }
S(cull) { u32 b = AR + k * 0xe0; for (int i = 0; i < 5; i++) { for (int l = 0; l < 3; l++) WF(b + i * 16 + l * 4, rf(-1, 1)); WF(b + i * 16 + 12, -40.0f); }
    vecs(b + 0x60, 8, -10, 10); if (k & 1) for (int l = 0; l < 3; l++) WF(b + 0x60 + (rnd() & 7) * 16 + l * 4, 70.0f); a->i[0] = p + b; a->i[1] = p + b + 0x60; }
S(depthsort) { u32 b = AR + k * 0x20; if (!k) { W32(GLB, 0); W32(GLB + 4, 0); rigid(GLB + 0x100, 10); WF(GLB + 0x100 + 3 * 16 + 12, 60.0f); WF(GLB + 0x100 + 12, 1.0f); }
    vecs(b, 1, -20, 20); W32(b + 16, 0); W32(b + 20, 0); W32(b + 24, 0); a->i[0] = p + b; a->i[1] = p + GLB; a->i[2] = p + b + 16; a->i[3] = p + GLB + 0x100; }
S(priority) { u32 b = AR + k * 0x40; if (!k) { W32(0x34dca0, 0); W32(0x34dca4, 0); } W32(b + 0x28, (s32)(rnd() % 24) - 8); W32(b + 0x3c, 0); a->i[0] = p + b; }
S(lookup) { static const s8 key[8] = {0, 1, 2, 5, 3, -1, 4, 2}; a->i[0] = 2 + k % 4; a->i[1] = (u32)(s32)key[k & 7]; (void)p; }
S(texrect) { u32 b = AR + k * 0x40; *AT(b + 22) = rnd() % 4; *AT(b + 23) = rnd() % 4; *AT(b + 24) = rnd() % 5; a->i[0] = p + b; for (int i = 0; i < 4; i++) a->i[1 + i] = p + b + 0x20 + i * 4; }
S(gauge) { u32 b = AR + k * 0x20; *AT(b) = rnd() % 100; *AT(b + 1) = rnd() % 5; *AT(b + 2) = 3 + rnd() % 6; a->i[0] = p + b - 0x1b0; a->i[1] = (s32)(rnd() % 500) - 120; }
S(addtable) { u32 b = AR + k * 0x100; for (int i = 0; i < 0xd8; i += 4) W32(b + i, rnd() * 257u); a->i[0] = p + b - 0xd80; }
S(clear) { u32 b = AR + k * 0x100; for (int i = 0; i < 208; i += 4) W32(b + i, rnd()); a->i[0] = p + b; }
S(crctable) { W32(0x35ecc0, p + GLB); (void)k; (void)a; }
S(anim) { u32 b = AR + k * 0x4060, o = b + 0x100, e = b + 0x800; W32(b + 52, k == 7 ? 0 : p + o); W32(o + 1164, p + e); *AT(e + 431) = k % 5; *AT(e + 433) = rnd() % 9; u8 n = 1 + rnd() % 9; *AT(e + 435) = n;
    f32 t = rf(20, 200); WF(e + 440, t); WF(e + 436, k == 3 ? t : rf(0, t * 0.9f)); for (int i = 15604; i < 15609; i++) *AT(b + i) = rnd() % 9 * (i < 15606); a->i[0] = p + b; }
S(effect) { u32 b = AR + k * 0x180; if (!k) { W32(0x1d9e6e8, p + GLB); rigid(GLB + 16, 20); rigid(0x1d9e730, 5); rigid(0x1d9e8c0, 5); } rigid(b + 0x10 + 224, 30); W32(b + 12, p + b); W32(b + 4, 0x10); a->i[0] = p + b; a->i[1] = 0; a->i[2] = p + b; }
S(chunk) { static const u32 id[3] = {0x41584554u, 0x43535655u, 0x594D445Fu}; u32 b = AR + k * 0x100, c = b; for (int i = 0; i < 4; i++) { u32 z = 16 + (rnd() & 7) * 4 + (k & 1); u32 m = id[rnd() % 3]; memcpy(AT(c), &m, 4); memcpy(AT(c + 4), &z, 4); c += z + 8; }
    u32 m = 0x354E4B5Fu, z = 0; memcpy(AT(c), &m, 4); memcpy(AT(c + 4), &z, 4); a->i[0] = p + b; a->i[1] = id[rnd() % 3]; }
S(onscreen) { u32 b = AR + k * 0x20; if (!k) { W32(0x33cc40, 0); W32(0x33cc44, 0); rigid(0x3a7b70, 20); rigid(0x3a7f80, 20); WF(0x3a7b70 + 12, 0.1f); WF(0x3a7b70 + 60, 0.5f); }
    vecs(b, 1, -900, 900); WF(b + 12, 1.0f); W32(b + 16, -1800); W32(b + 20, -1000); W32(b + 24, -1900); W32(b + 28, -900); a->i[0] = p + b; a->i[1] = p + b + 16; }

#define K(n, addr, ret, count, passes, ptrs) {#n, addr, ret, count, passes, ptrs, s_##n, n_##n}
const Kern kerns[] = {
    K(det3, 0x11bd70, RET_FLOAT, 16, 100, 0), K(hermite, 0x1286d0, RET_FLOAT, 16, 100, 0), K(wrap, 0x1cbf50, RET_FLOAT, 16, 100, 0), K(decode, 0x1450e8, RET_NONE, 16, 100, 0),
    K(matcopy, 0x11d500, RET_NONE, 16, 100, 1), K(normdot, 0x16da20, RET_NONE, 16, 100, 1), K(camera, 0x1589d0, RET_NONE, 16, 100, 2), K(cull, 0x146cb0, RET_INT, 16, 100, 0),
    K(depthsort, 0x1c1938, RET_NONE, 16, 100, 1), K(priority, 0x170188, RET_NONE, 16, 100, 1), K(lookup, 0x273180, RET_PTR, 16, 100, 0), K(texrect, 0x201ca0, RET_NONE, 16, 100, 0),
    K(gauge, 0x1a1aa0, RET_NONE, 16, 100, 0), K(addtable, 0x1e08c8, RET_NONE, 16, 100, 0), K(clear, 0x319930, RET_NONE, 16, 100, 0), K(crctable, 0x2423a0, RET_NONE, 1, 3, 2),
    K(anim, 0x155e30, RET_INT, 16, 100, 1), K(effect, 0x209df0, RET_NONE, 16, 100, 1), K(chunk, 0x132180, RET_PTR, 16, 100, 1), K(onscreen, 0x159dc0, RET_INT, 16, 100, 2)};
const int nkerns = sizeof(kerns) / sizeof(kerns[0]);
void bench_seed(u32 s) { seed = s; }
