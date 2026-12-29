/* Everything the game draws that is not a converted model: windows, letters, faces, status display, menus, effects, glow. From the PS2's drawing commands to finished draws with decoded textures.
 * Two sides, as in lists.h: Intake runs in the game's thread and copies what will be gone later (packets) - textures only the first time; Flat turns it into draws. No PS2 or 3DS functions in here. */
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include <map>
#include <unordered_map>
#include <algorithm>
#include "gif.h"
#include "vu1.h"
#include "raw.h"
namespace flat {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16; typedef int32_t s32;
#include "gs_tables.h"
enum { CT32 = 0, CT24 = 1, CT16 = 2, CT16S = 10, T8 = 0x13, T4 = 0x14, T8H = 0x1B, T4HL = 0x24, T4HH = 0x2C };
inline u32 bits_of(u32 psm) { switch (psm) { case CT32: return 32; case CT24: return 24; case CT16: case CT16S: return 16; case T8: case T8H: return 8; case T4: case T4HL: case T4HH: return 4; } return 0; }
/* ---- pictures that the game copies into the chip's memory */
struct Image { u32 id, src, size, hash; u8 psm; u16 w, h; u8* data; u32 used; };
struct Pool      /* known pictures; both sides use it, under the owner's lock */
{
    void* (*take)(size_t) = malloc; void (*give)(void*) = free;      /* where the copies lie. The app puts them beside the textures: 900 pieces that come and go broke its small heap into bits (100 rooms: 8.4 MB free, but no 512 KB in one piece) */
    std::map<std::pair<u64, u64>, Image*> by; std::vector<Image*> all{nullptr}; Image* quick[1024] = {}; size_t bytes = 0, limit = 6u << 20; u32 now = 0, fresh = 0;
    /* every 5th piece of 32 bytes is looked at (rows of a picture are 2^n apart, 5 has no common factor with that), and all of a small one */
    static u32 number(const u8* p, u32 n) { const u32* w = (const u32*)p; const u32 k = n / 4, step = n <= 4096 ? 8 : 40; u32 h = 2166136261u ^ n; for (u32 i = 0; i < k; i += step) for (u32 j = i; j < i + 8 && j < k; j += 2) { h = (h ^ w[j]) * 16777619u; h = (h ^ h >> 15 ^ w[j + 1]) * 2654435761u; } return h ^ h >> 13; }
    /* pictures that are neither in the chip's memory nor were sent lately give their copy back; when the game sends them again they are copied again. Under the lock, by the drawing side */
    template <class F> u32 tidy(const F& f) { std::vector<u8> m; f.in_use(m); std::vector<Image*> o; for (u32 i = 1; i < all.size(); i++) if (all[i]->data && !m[i] && all[i]->used + 8 < now) o.push_back(all[i]); std::sort(o.begin(), o.end(), [](Image* a, Image* b) { return a->used < b->used; }); u32 n = 0; for (Image* i : o) { if (bytes < limit * 3 / 4) break; give(i->data); i->data = nullptr; bytes -= i->size; n++; } return n; }
    Image* get(u32 src, const u8* p, u32 size, u32 psm, u32 w, u32 h)
    {
        const u32 n = number(p, size); Image*& q = quick[(src >> 4 ^ src >> 14 ^ n) & 1023]; if (q && q->src == src && q->hash == n && q->size == size && q->psm == psm && q->w == w && q->h == h && q->data) { q->used = now; return q; }
        const std::pair<u64, u64> k((u64)src << 32 | n, (u64)size << 32 | psm << 24 | w << 12 | h); auto& i = by[k]; if (!i) { i = new Image{(u32)all.size(), src, size, n, (u8)psm, (u16)w, (u16)h, nullptr, 0}; all.push_back(i); }
        if (!i->data) { i->data = (u8*)take(size); if (i->data) { memcpy(i->data, p, size); bytes += size; fresh++; } } i->used = now; return q = i;
    }
};
/* ---- game side: one picture's packets. Records: a head word (kind, length in 4 bytes), then the data: 1 = for the graphics chip, 2 = a picture (its number), 3 = for the vector unit, 4 = a new list for the vector unit, 5 = the game keeps the picture as it is now (address, size, format).
 * main: where in the records the list of the models came */
enum { SCENES = 6 };      /* a picture can hold several whole scenes: when one fades into the other, the game draws the first, keeps it, draws the second and lays the first over it */
struct Feed { raw_vector<u32> w; u32 lists = 0, mains = 0, at[SCENES] = {}, picture = 0; void clear() { w.clear(); lists = mains = 0; } void models() { if (mains == SCENES) { for (int i = 0; i + 1 < SCENES; i++) at[i] = at[i + 1]; mains--; } at[mains++] = w.size(); } u32* put(u32 kind, u32 n) { const size_t o = w.size(); w.resize(o + 1 + n); w[o] = kind << 28 | n; return &w[o + 1]; } };
static const u32 KEPT_ = 0x40000000u;
static inline bool scene_list(u32 from) { return (from >= 0x133000 && from < 0x135000) || from == 0x11D378; }      /* who sends a list to the vector unit: the drawing of a scene; all others are effects */
/* single figures in menus (game over, shops): drawn beside the picture (0x140), then laid over what is already there, with a fade of their own (FIGURE_PICTURE) */
static const u32 FIGURE = 0x11D378;      /* the sender of single figures in menus; frame: what the game has set. In the Gummi menus it draws straight into the picture */
static inline u32 scene_target(u32 from, u64 frame) { return from == FIGURE && (frame & 0x1FF) == 0x140 ? 0x140 : 0xD8; }
struct Intake
{
    u32 kept = 0, kept_size = 0, kept_row = 1; void keep(u32 at, u32 w, u32 h, u32 psm) { kept = at; kept_row = w * bits_of(psm) / 8; kept_size = kept_row * h; u32* r = to->put(5, 3); r[0] = at; r[1] = w | h << 16; r[2] = psm; }
    Pool& pool; Feed* to = nullptr; u32 image = 0, left = 0; bool ad = false; u64 blt = 0, trx = 0; u32 need = 0, have = 0, src = 0; std::vector<u8> part; Intake(Pool& p) : pool(p) {}
    void gif(u32 addr, const u8* p, u32 qw)
    {
        u32 from = 0, i = 0; auto send = [&](u32 to_) { if (to_ > from) memcpy(to->put(1, (to_ - from) * 4), p + from * 16, (to_ - from) * 16); };
        while (i < qw)
        {
            if (image) { send(i); const u32 k = std::min(image, qw - i); data(addr + i * 16, p + i * 16, k * 16); image -= k; i += k; from = i; continue; }
            if (left) { if (!ad) { const u32 k = std::min(left, qw - i); left -= k; i += k; continue; } u64 v; memcpy(&v, p + i * 16, 8); const u8 r = p[i * 16 + 8]; if (r == 0x50) blt = v; else if (r == 0x52) trx = v; else if (r == 0x53) { const u32 w = trx & 0xFFF, h = trx >> 32 & 0xFFF; need = v & 3 ? 0 : w * h * bits_of(blt >> 56 & 63) / 8; have = 0; part.clear(); } left--; i++; continue; }
            u64 lo, hi; memcpy(&lo, p + i * 16, 8); memcpy(&hi, p + i * 16 + 8, 8); const u32 n = lo & 0x7FFF, fl = lo >> 58 & 3, nr = (lo >> 60 & 15) ? (u32)(lo >> 60 & 15) : 16; if (fl >= 2) { send(i); image = n; from = i + 1; } else if (fl == 0) { left = n * nr; ad = (hi ^ 0xEEEEEEEEEEEEEEEEull) << (64 - 4 * nr) == 0; } else { left = (n * nr + 1) / 2; ad = false; } i++;
        }
        send(qw);
    }
    void data(u32 addr, const u8* p, u32 n) { if (!need) return; if (!have) src = addr; if (!have && n >= need) { done(p); return; } part.insert(part.end(), p, p + n); have += n; if (have >= need) done(part.data()); }
    void done(const u8* p) {
#ifndef __3DS__
        if (getenv("KEPTLOG") && kept_size && src >= kept && src + need <= kept + kept_size) { static std::map<u64, int> seen; if (!seen[(u64)src << 32 | (blt >> 56 & 63) << 24 | need]++) { printf("KEPTLOG: %u bytes from %x (kept %x + %x), format %x to %x, %u x %u\n", need, src, kept, kept_size, (u32)(blt >> 56 & 63), (u32)(blt >> 32 & 0x3FFF), (u32)(trx & 0xFFF), (u32)(trx >> 32 & 0xFFF)); char n[64]; snprintf(n, sizeof(n), "build/x_kept_%x_%x.bin", src, need); FILE* q = fopen(n, "wb"); fwrite(p, 1, need, q); fclose(q); } }
#endif
        if (kept_size && src >= kept && src + need <= kept + kept_size) { *to->put(2, 1) = KEPT_ + (src - kept) / kept_row; need = have = 0; return; } *to->put(2, 1) = pool.get(src, p, need, blt >> 56 & 63, trx & 0xFFF, trx >> 32 & 0xFFF)->id; need = have = 0; }
    void list() { to->put(4, 0); to->lists++; } void vif(const void* p, u32 n) { if (n) memcpy(to->put(3, n / 4), p, n); }
};
/* ---- drawing side */

struct Cell { u32 image; u16 block; u16 pad; bool operator==(const Cell& o) const { return image == o.image && block == o.block; } };      /* what lies in one block of 256 bytes of the chip's memory: a block of a picture. image: 0 nothing, DRAWN + n: the chip has drawn there (frame buffer n) */
static const u32 DRAWN = 0x80000000u, KEPT = KEPT_;      /* KEPT + row: a part of the picture that the game has kept (record 5), from this row on */
 enum { SCENE = 0xD8, GLOW = 0x140 };
struct Pal { Cell c; u8 row; u8 psm; bool operator==(const Pal& o) const { return c == o.c && row == o.row && psm == o.psm; } };      /* 16 colours */
struct Texture { u32 lo, hi; u64 clamp; u32 texa; u16 w, h; std::vector<Pal> pal; std::vector<Cell> cells; u32 bw, bh, blw, blh; u32 used, bytes, sum; void* own; bool whole; u32 most; std::vector<u8> have; std::vector<u32> colour; };      /* own: the drawing side's picture. Only the blocks that a draw needs are unpacked (have), or everything at once (whole). most: the largest alpha that can come */
struct Corner { float x, y, z, w, s, t; u8 c[4]; Corner() {} };      /* x, y: points of the picture (512 x 416); w = 1 / q */
enum Kind : u8 { DRAW, GLOWS, KEEPS, HALVES };      /* HALVES: a copy of the picture at half its size is made (HALF_PICTURE); the game lays it over everything far away, moved a little each time: out of focus */      /* GLOWS: the bright parts of the picture, blurred, are added to it. KEEPS: a copy of the picture is kept */
enum { NONE = -1, PICTURE = -2, KEPT_PICTURE = -3, LAST_PICTURE = -4, HALF_PICTURE = -5, FIGURE_PICTURE = -6 };      /* tex: no texture; the picture itself as it is now; the kept one; the finished picture before this one (what the television shows, buffer 0). Both 512 x 512 with the picture in the first 416 lines */
struct Batch { Kind kind; u32 first, count; int tex; bool linear, rep_u, rep_v, tcc, blend, zwrite, colour, alpha, fog; u8 tfx, a, b, c, d, fix, atst, aref, ztst; u32 fogcol; s16 sx0, sy0, sx1, sy1; };
/* the PS2's blend (A - B) * C + D as the 3DS can do it: result = source * src +- picture * dst. Factors: 0, 1, the draw's own alpha, 1 - that, a fixed value, 1 - that. false: it cannot */
enum Factor : u8 { F_0, F_1, F_A, F_1A, F_FIX, F_1FIX, F_D, F_1D };      /* F_D: the alpha that lies in the picture (only the small map: its soft edge) */
 struct Mix { u8 src, dst; bool minus, burn = false; };      /* minus: picture * dst - source * src. burn: picture * (1 + A) - source * A (the wall of fire): takes two draws, src and dst mean nothing */
inline bool mix(const Batch& b, Mix& m)
{
    if (!b.blend) { m = {F_1, F_0, false}; return true; } const u8 c = b.c == 2 ? F_FIX : b.c == 1 ? F_D : F_A, n = b.c == 2 ? F_1FIX : b.c == 1 ? F_1D : F_1A; const int k = b.a << 4 | b.b << 2 | b.d;
    switch (k) { case 0x01: m = {F_1, F_0, false}; return b.a == b.b ? (m = {F_0, F_1, false}, true) : false; case 0x05: m = {c, n, false}; return true; case 0x09: m = {c, F_1, false}; return true; case 0x21: m = {c, F_1, true}; return true; case 0x0A: m = {c, F_0, false}; return true; case 0x1A: m = {F_0, c, false}; return true; case 0x10: m = {n, c, false}; return true; case 0x25: m = {F_0, n, false}; return true; /* only darker */ case 0x11: m = {c, F_1, true, b.c == 0}; return b.c == 0; }
    if (b.a == b.b) { m = {(u8)(b.d == 0 ? F_1 : F_0), (u8)(b.d == 1 ? F_1 : F_0), false}; return true; } return false;
}
struct Out { std::vector<Corner> v; std::vector<Batch> b; void clear() { v.clear(); b.clear(); } };
/* what the game draws before its first models lies under them. Nearly always that is only the picture made black, which is done anyway: true if there is more */
inline bool under(const Out& o)
{
    for (auto& b : o.b) { if (b.kind != DRAW || b.tex != NONE || b.blend || !b.colour || !b.count) return true; for (u32 i = 0; i < b.count; i++) { const Corner& c = o.v[b.first + i]; if (c.c[0] | c.c[1] | c.c[2]) return true; } } return false;
}
class Flat
{
public:
    Pool& pool; gs::Reader<Flat> g1, g3; vu::Unit<gs::Reader<Flat>> vu; u64 r[128]; std::vector<Texture*> tex; Out* out = nullptr; void (*make)(Texture&) = nullptr; void (*fill)(Texture&, u32 x, u32 y, u32 w, u32 h, const u32* px, u32 row) = nullptr; void (*drop)(Texture&) = nullptr;
    /* what this layer cannot do, by kind: a draw into an unknown buffer, a texture without a picture, a format, a copy inside the chip, a setting */
    enum Miss { M_TARGET, M_NOTEX, M_FORMAT, M_COPY, M_BLEND, M_VU, M_KINDS }; u32 miss[M_KINDS] = {}; u32 miss_at[M_KINDS][2] = {}; u32 picture = 0, decoded = 0; bool blind = false, figure = false;      /* figure: the list of the models before this drew into GLOW */      /* blind: only the settings and the pictures are followed, nothing is drawn */
    size_t tex_bytes = 0, tex_limit = 12u << 20; u32 now = 0;
    Flat(Pool& p) : pool(p), g1(*this), g3(*this), vu(g1), cell(3 * 16384) { memset(r, 0, sizeof(r)); r[0x1A] = 1; memset(pal, 0, sizeof(pal)); px.reserve(256 * 256); }
    void missed(Miss m, u32 what)
    {
#ifndef __3DS__
        if (static const bool w = getenv("MISSED"); w) { static u64 seen[64]; static u32 n = 0; const u64 k = (u64)(m + 1) << 32 | what; bool old = false; for (u32 i = 0; i < n; i++) old |= seen[i] == k; if (!old && n < 64) seen[n++] = k, printf("MISSED %u %x in picture %u\n", m, what, picture); }
#endif
         if (!miss[m]++) miss_at[m][0] = picture, miss_at[m][1] = what; }
    void adopt(const u64* from) { static const u8 R[] = {6, 8, 0x14, 0x18, 0x3B, 0x3D, 0x40, 0x42, 0x47, 0x4C, 0x4E}; for (u8 k : R) if (from[k]) r[k] = from[k]; vu.unseen = (r[0x4C] & 0x1FF) == GLOW; dirty = true; }      /* the settings as the list of the models left them */
    void run(const Feed& f, Out& o, size_t from = 0, size_t to = ~(size_t)0)
    {
        out = &o; now++; to = std::min(to, f.w.size()); for (size_t i = from; i < to;) { const u32 k = f.w[i] >> 28, n = f.w[i] & 0xFFFFFFF; const u8* p = (const u8*)&f.w[i + 1]; i += 1 + n;
            if (blind && k == 3) continue; if (k == 1) g3.packet(p, n / 4); else if (k == 2) upload(*(const u32*)p); else if (k == 3) { vu.feed(p, n * 4); if (vu.bad) { missed(M_VU, vu.bad_op); vu.bad = 0; vu.left = 0; } } else if (k == 4) vu.left = 0; else if (k == 5) { close(); Batch b; memset(&b, 0, sizeof(b)); b.kind = KEEPS; b.first = o.v.size(); b.tex = NONE; o.b.push_back(b); } }
        close(); if (tex_bytes > tex_limit) tidy();
    }
    /* called by the readers */
    std::vector<u8> own; u32 own_need = 0; void image(const u8* p, u32 qw)      /* a picture inside a list for the vector unit (effects) */
    {
        if (!own_need) return; own.insert(own.end(), p, p + qw * 16); if (own.size() < own_need) return; if (lock) lock(true); const u32 id = pool.get(0, own.data(), own_need, r[0x50] >> 56 & 63, r[0x52] & 0xFFF, r[0x52] >> 32 & 0xFFF)->id; if (lock) lock(false); own_need = 0; own.clear(); upload(id);
    }
    void (*lock)(bool) = nullptr;      /* the owner's lock around the pool */
    /* n corners of a strip at once, as they lie in the packet (16 bytes each for the texture, if there is one, the colour, the place): the same as vertex() and put() for each, but every corner is worked out once and not for each of its three triangles */
    bool strip(const u8* p, u32 n, bool st)
    {
        if ((r[0] & 7) != 4) return false; const u32 step = st ? 48 : 32; if (blind) { last(p, n, st); return true; } if (!open) setup(); if (cur.fog || (prim >> 8 & 1)) return false;
        if (!skip)
        {
            const int ox = (int)(r[0x18 + ctx] & 0xFFFF), oy = (int)(r[0x18 + ctx] >> 32 & 0xFFFF); const bool tex_ = cur.tex != NONE, iip = prim >> 3 & 1; Corner keep[2]; const Corner *k0 = nullptr, *k1 = nullptr; u32 slot = 0;      /* k0, k1: the last two corners, wherever they lie */
            for (int i = nv > 2 ? nv - 2 : 0; i < nv; i++) { keep[slot ^= 1] = corner(pv[i], pv[i].z, pv[i].c); k0 = k1; k1 = &keep[slot]; }      /* the strip goes on from the packet before */
            const size_t at = out->v.size(); out->v.resize(at + n * 3); Corner* o = out->v.data() + at;      /* most it can become; Corner has no first value, so this costs nothing */
            const float s0 = s, t0 = t; auto one = [&](Corner& c, const u8* at_) __attribute__((always_inline))
            {
                const word* w = (const word*)at_; if (st) w += 4; const u32 col_ = (w[0] & 255) | (w[1] & 255) << 8 | (w[2] & 255) << 16 | w[3] << 24; memcpy(c.c, &col_, 4); c.x = ((int)(w[4] & 0xFFFF) - ox) * (1 / 16.f); c.y = ((int)(w[5] & 0xFFFF) - oy) * (1 / 16.f); c.z = (float)(int)(w[6] >> 4 & 0xFFFFFF);
                if (!tex_) { c.w = 1; c.s = c.t = 0; return; } if (!st) { c.w = 1; c.s = s0; c.t = t0; return; } const float* f = (const float*)at_; const float q_ = f[2], iq = q_ != 0 ? 1 / q_ : 1; c.s = f[0] * iq; c.t = f[1] * iq; c.w = std::fabs(iq);
            };
            for (u32 i = 0; i < n;)
            {
                const word* const a = (const word*)(p + step) - 1; __builtin_prefetch(p + 128);
                if (iip && i + 4 <= n && (a[0] & a[step / 4] & ~a[step / 2] & ~a[step / 4 * 3]) >> 15 & 1)      /* a square: two corners, then two that each close a triangle */
                {
                    one(o[0], p); one(o[1], p + step); one(o[2], p + step * 2); one(o[5], p + step * 3); o[3] = o[1]; o[4] = o[2]; k0 = &o[4]; k1 = &o[5]; o += 6; i += 4; p += step * 4; continue;
                }
                if (!k0 || a[0] >> 15 & 1) { Corner& c = keep[slot ^= 1]; one(c, p); k0 = k1; k1 = &c; }
                else { one(o[2], p); o[0] = *k0; o[1] = *k1; if (!iip) memcpy(o[0].c, o[2].c, 4), memcpy(o[1].c, o[2].c, 4); k0 = k1; k1 = &o[2]; o += 3; }
                i++; p += step;
            }
            out->v.resize(o - out->v.data());
            p -= n * step;
        }
        last(p, n, st); return true;
    }
    void reg(u32 a, u64 v)
    {
        a &= 0x7F; switch (a)
        {
            case 1: { col = (u32)v; const u32 k = v >> 32; memcpy(&q, &k, 4); return; } case 2: { const u32 s_ = (u32)v, t_ = v >> 32; memcpy(&s, &s_, 4); memcpy(&t, &t_, 4); return; } case 3: uu = v & 0x3FFF; vv = v >> 16 & 0x3FFF; return; case 10: fog = v >> 56; return;
            case 4: case 12: fog = v >> 56; vertex(v & 0xFFFF, v >> 16 & 0xFFFF, v >> 32 & 0xFFFFFF, a == 4); return; case 5: case 13: vertex(v & 0xFFFF, v >> 16 & 0xFFFF, (u32)std::min<u64>(v >> 32, 0xFFFFFF), a == 5); return;
            case 0: nv = 0; if (r[0] == v) return; break; case 0x3F: case 0x54: case 0x60: case 0x61: case 0x62: case 15: return;
            case 6: case 7: if (again(a, v)) return; close(); r[a] = v; clut(v); return; case 0x16: case 0x17: close(); r[a - 0x10] = (r[a - 0x10] & ~0xFFFFFFE003F00000ull) | (v & 0xFFFFFFE003F00000ull); clut(r[a - 0x10]); return;
            case 0x53: close(); r[a] = v; own_need = 0; own.clear(); if ((v & 3) == 2) copy(); else if (!(v & 3)) own_need = (r[0x52] & 0xFFF) * (r[0x52] >> 32 & 0xFFF) * bits_of(r[0x50] >> 56 & 63) / 8; return;
        }
        if (r[a] != v) { close(); r[a] = v; if (a == 0x4C) vu.unseen = (v & 0x1FF) == GLOW; }      /* at every cut the game sends the models a second time into this buffer; the picture does not use it */
    }
private:
    std::vector<Cell> cell; Pal pal[16]; u32 cbp[2] = {~0u, ~0u}; bool dirty = true, open = false, skip = false; Batch cur; float s = 0, t = 0, q = 1; u32 col = 0; int uu = 0, vv = 0; u8 fog = 0; struct P { int x, y; u32 z; float s, t, q; int u, v; u32 c; u8 f; } pv[3]; int nv = 0; u64 cur_tex0 = 0, cur_clamp = 0; u32 cur_target = 0, fog_sum = 0, fog_n = 0; std::vector<u32> px, hold; std::unordered_map<u64, std::vector<u32>> find; std::unordered_map<u64, std::vector<u16>> places;
    static bool upper(u32 psm) { return psm == T8H || psm == T4HL || psm == T4HH; }
    /* formats: size of a block and of a page in blocks; the number of the block at (bx, by) */
    static void shape(u32 psm, u32& bw, u32& bh, u32& pw, u32& ph, const u8*& B) { switch (psm) { case T8: bw = bh = 16; pw = 8; ph = 4; B = B_8; return; case T4: bw = 32; bh = 16; pw = 4; ph = 8; B = B_4; return; case CT16: bw = 16; bh = 8; pw = 4; ph = 8; B = B_16; return; case CT16S: bw = 16; bh = 8; pw = 4; ph = 8; B = B_16S; return; default: bw = bh = 8; pw = 8; ph = 4; B = B_32; return; } }
/* the same without dividing (the 3DS's processor cannot, it takes 30 to 60 steps for each): everything here is a power of two. One Grid for a whole loop */
    struct Grid
    {
        u32 bp, pages, lw, lh; u32 kw, kh; const u8* B;      /* kw, kh: log2 of a block's size; lw, lh: log2 of the blocks in a page */
        Grid(u32 bp_, u32 width, u32 psm) : bp(bp_) { switch (psm) { case T8: kw = kh = 4; lw = 3; lh = 2; B = B_8; break; case T4: kw = 5; kh = 4; lw = 2; lh = 3; B = B_4; break; case CT16: kw = 4; kh = 3; lw = 2; lh = 3; B = B_16; break; case CT16S: kw = 4; kh = 3; lw = 2; lh = 3; B = B_16S; break; default: kw = kh = 3; lw = 3; lh = 2; B = B_32; } pages = std::max<u32>(1, width * 64 >> (kw + lw)); }
        u32 operator()(u32 bx, u32 by) const { return (bp + ((by >> lh) * pages + (bx >> lw)) * 32 + B[((by & ((1u << lh) - 1)) << lw) + (bx & ((1u << lw) - 1))]) & 16383; }
    };
    static u32 place(u32 bp, u32 width, u32 psm, u32 bx, u32 by) { return Grid(bp, width, psm)(bx, by); }
    u32 gen = 1, pgen = 1, clut_gen = 0; u64 clut_v = ~0ull;      /* gen: counts changes of the chip's memory (cell), pgen: of the colours (pal). The game says the same texture again before nearly every spark: when nothing has changed since, there is nothing to do */
    bool again(u32 a, u64 v) const { if (r[a] != v || (open && cur.fog)) return false; const u32 psm = v >> 20 & 63; return bits_of(psm) > 8 || !(v >> 61 & 7) || (v == clut_v && gen == clut_gen); }      /* fog: one value for a whole draw, the mean of its corners; so there the pieces stay as they are */
    struct Memo { u32 lo, hi, ta, csa, gen, pgen; u64 cl; int at; u16 bx0, bx1, by0, by1, wx0, wx1, wy0, wy1; }; Memo memo[64] = {};
    /* a picture that does not begin or end at the edge of a block, over an older one: a new picture of whole blocks is put together from both */
    std::map<std::pair<u64, u64>, u32> mended;
    u32 mend(u32 id, u32 bp, u32 wd, u32 psm, u32 dx, u32 dy, u32 bw, u32 bh)
    {
        if (!pool.all[id]->data) return id;
        const u32 px = bits_of(psm) / 8, x0 = dx / bw, y0 = dy / bh, w0 = pool.all[id]->w, h0 = pool.all[id]->h, nx = (dx + w0 + bw - 1) / bw - x0, ny = (dy + h0 + bh - 1) / bh - y0, W = nx * bw, H = ny * bh; const Cell* c = &cell[16384]; u64 h = 14695981039346656037ull;
        for (u32 y = 0; y < ny; y++) for (u32 x = 0; x < nx; x++) { const Cell& k = c[place(bp, wd, psm, x0 + x, y0 + y)]; h = (h ^ ((u64)k.image << 16 | k.block)) * 1099511628211ull; } u32& m = mended[{h, (u64)id << 32 | dy << 16 | dx}]; if (m && pool.all[m]->data) { pool.all[m]->used = pool.now; return m; }
        std::vector<u8> n(W * H * px); for (u32 y = 0; y < ny; y++) for (u32 x = 0; x < nx; x++) { const Cell& k = c[place(bp, wd, psm, x0 + x, y0 + y)]; if (!k.image || k.image >= KEPT || k.image >= pool.all.size()) continue; const Image& o = *pool.all[k.image]; if (!o.data || o.psm != psm) continue; const u32 across = (o.w + bw - 1) / bw, ox = k.block % across * bw, oy = k.block / across * bh; for (u32 j = 0; j < bh && oy + j < o.h; j++) memcpy(&n[((y * bh + j) * W + x * bw) * px], o.data + ((oy + j) * o.w + ox) * px, std::min<u32>(bw, o.w - ox) * px); }
        const Image& i = *pool.all[id]; for (u32 y = 0; y < h0; y++) memcpy(&n[((dy - y0 * bh + y) * W + dx - x0 * bw) * px], i.data + y * w0 * px, w0 * px); m = pool.get(1, n.data(), n.size(), psm, W, H)->id; return m;
    }
    void upload(u32 id)
    {
        const u64 b = r[0x50], ps = r[0x51]; const u32 bp = b >> 32 & 0x3FFF, wd = b >> 48 & 63, psm = b >> 56 & 63; u32 dx = ps >> 32 & 0x7FF, dy = ps >> 48 & 0x7FF; u32 bw, bh, pw, ph; const u8* B; shape(psm, bw, bh, pw, ph, B); if (id >= KEPT) { close(); kept(id - KEPT, bp, wd, psm, dx, dy); return; } if (bp == SCENE * 32 && psm <= CT24) missed(M_TARGET, 0x1b00); if (!bits_of(psm)) { close(); missed(M_FORMAT, psm); return; }
        if (dx % bw || dy % bh) { if (bits_of(psm) >= 8 && !upper(psm) && psm != CT24) { if (lock) lock(true); id = mend(id, bp, wd, psm, dx, dy, bw, bh); if (lock) lock(false); dx -= dx % bw; dy -= dy % bh; } else missed(M_COPY, dx << 16 | dy); } const Image& im = *pool.all[id]; const u32 nx = (im.w + bw - 1) / bw, ny = (im.h + bh - 1) / bh;
        /* the same places are filled in every picture: their numbers are kept (dividing is slow on the 3DS) */
        auto& P = places[(u64)bp | (u64)wd << 14 | (u64)psm << 20 | (u64)(dx / bw) << 26 | (u64)(dy / bh) << 34 | (u64)nx << 42 | (u64)ny << 52]; if (P.empty()) { P.reserve(nx * ny); for (u32 y = 0; y < ny; y++) for (u32 x = 0; x < nx; x++) P.push_back(place(bp, wd, psm, dx / bw + x, dy / bh + y)); }
        const u32 n = P.size(); const u16* const q = P.data(); const bool A = !upper(psm), H = psm == CT32 || psm == T8 || psm == T4 || psm == CT16 || psm == CT16S || psm == T8H || psm == T4HL, L = psm != CT24 && psm != T4HL;
        auto same = [&](const Cell* c) { for (u32 i = 0; i < n; i++) if (c[q[i]].image != id || c[q[i]].block != (u16)i) return false; return true; }; if (!(open && cur.fog) && (!A || same(&cell[0])) && (!H || same(&cell[16384])) && (!L || same(&cell[32768]))) return;      /* it lies there already */
        close(); gen++; auto fill = [&](Cell* c) { for (u32 i = 0; i < n; i++) c[q[i]] = {id, (u16)i, 0}; }; if (A) fill(&cell[0]); if (H) fill(&cell[16384]); if (L) fill(&cell[32768]);
    }
    void kept(u32 row, u32 bp, u32 wd, u32 psm, u32 dx, u32 dy)      /* the kept picture comes back: over the picture itself, or as a texture */
    {
        const u32 w = r[0x52] & 0xFFF, h = r[0x52] >> 32 & 0xFFF; if (psm > CT24 || dx || dy % 8 || row % 8) { missed(M_COPY, psm << 24 | dx << 12 | dy); return; }
        if (bp == SCENE * 32) { Batch b; memset(&b, 0, sizeof(b)); b.kind = DRAW; b.tex = KEPT_PICTURE; b.tfx = 1; b.tcc = 1; b.colour = true; b.atst = 1; b.ztst = 1; b.sx1 = 511; b.sy1 = 415; b.first = out->v.size(); b.count = 6; static const u8 K[6] = {0, 1, 3, 0, 3, 2}; for (u8 k : K) { Corner c; c.x = k & 1 ? w : 0; c.y = dy + (k & 2 ? h : 0); c.z = 0; c.w = 1; c.s = (k & 1 ? w : 0) / 512.f; c.t = (row + (k & 2 ? h : 0)) / 512.f; memset(c.c, 128, 4); out->v.push_back(c); } out->b.push_back(b); return; }
        gen++; for (u32 y = 0; y < h / 8; y++) for (u32 x = 0; x < w / 8; x++) for (int k = 0; k < 3; k++) if (psm == CT32 || k == 0) cell[k * 16384 + place(bp, wd, psm, x, dy / 8 + y)] = {KEPT, (u16)((row / 8 + y) * 64 + x), 0};
    }
    void copy()
    {
        const u64 b = r[0x50], ps = r[0x51], z = r[0x52]; const u32 sb = b & 0x3FFF, sw = b >> 16 & 63, sp = b >> 24 & 63, db = b >> 32 & 0x3FFF, dw = b >> 48 & 63, dp = b >> 56 & 63, w = z & 0xFFF, h = z >> 32 & 0xFFF; u32 bw, bh, pw, ph; const u8* B; shape(sp, bw, bh, pw, ph, B); if (sp != dp || (ps & 0x07FF07FF07FF07FFull) % bw || w % bw || h % bh) { missed(M_COPY, sb << 16 | db); return; }
        gen++; for (u32 y = 0; y < h / bh; y++) for (u32 x = 0; x < w / bw; x++) { const u32 f = place(sb, sw, sp, (ps & 0x7FF) / bw + x, (ps >> 16 & 0x7FF) / bh + y), t_ = place(db, dw, dp, (ps >> 32 & 0x7FF) / bw + x, (ps >> 48 & 0x7FF) / bh + y); for (int k = 0; k < 3; k++) cell[k * 16384 + t_] = cell[k * 16384 + f]; }
    }
    void clut(u64 v)      /* TEX0 with a palette: 16 or 256 colours go into the chip's colour memory */
    {
        clut_v = v; clut_gen = gen; const u32 psm = v >> 20 & 63, bp = v >> 37 & 0x3FFF, cp = v >> 51 & 15, csa = v >> 56 & 15, cld = v >> 61 & 7; if (bits_of(psm) > 8 || !cld) return; bool go = cld == 1; if (cld == 2 || cld == 3) { cbp[cld - 2] = bp; go = true; } if (cld == 4 || cld == 5) { go = cbp[cld - 4] != bp; cbp[cld - 4] = bp; } if (!go) return;
        const u32 n = bits_of(psm) == 8 ? 16 : 1; for (u32 k = 0; k < n; k++) { Pal p; p.psm = cp; if (cp <= 1) { p.c = cell[(bp + (k & 1) + (k >> 3) * 2) & 16383]; p.row = k >> 1 & 3; } else { p.c = cell[(bp + (k >> 3)) & 16383]; p.row = k & 7; } if (Pal& o = pal[(csa + k) & 15]; !(o == p)) o = p, pgen++; }
    }
    void setup()
    {
        dirty = false; const u32 pr = r[0x1A] & 1 ? (u32)r[0] : ((u32)r[0] & 7) | ((u32)r[0x1B] & 0x7F8), c = pr >> 9 & 1; Batch& b = cur; memset(&b, 0, sizeof(b)); b.kind = DRAW; b.tex = pr >> 4 & 1 ? 0 : NONE; b.fog = pr >> 5 & 1; b.blend = pr >> 6 & 1; const u64 fr = r[0x4C + c], z = r[0x4E + c], al = r[0x42 + c], te = r[0x47 + c], sc = r[0x40 + c]; const u32 msk = fr >> 32;
        cur_target = fr & 0x1FF; cur_tex0 = r[6 + c]; cur_clamp = r[8 + c]; b.colour = (msk & 0xFFFFFF) != 0xFFFFFF; b.alpha = !(msk >> 24) && (fr >> 24 & 63) == CT32; if ((msk & 0xFFFFFF) && b.colour) missed(M_BLEND, msk); b.a = al & 3; b.b = al >> 2 & 3; b.c = al >> 4 & 3; b.d = al >> 6 & 3; b.fix = al >> 32; b.zwrite = !(z >> 32 & 1); b.ztst = te >> 16 & 1 ? te >> 17 & 3 : 1; if (!(te >> 16 & 1)) b.zwrite = false;
        b.atst = 1; if (te & 1) { b.atst = te >> 1 & 7; b.aref = te >> 4; const u32 fail = te >> 12 & 3; if (b.atst == 0) { if (fail == 0) b.colour = b.zwrite = false; else if (fail == 1) b.zwrite = false; else if (fail == 2) b.colour = false; else b.zwrite = b.alpha = false; if (fail) b.atst = 1; } else if (fail == 1 && b.ztst == 1 && !b.zwrite) b.atst = 1; } if (te >> 14 & 1) missed(M_BLEND, 0x4000); { Mix q; if (!mix(b, q)) missed(M_BLEND, 0x10000 | (al & 0xFF)); }
        b.tcc = cur_tex0 >> 34 & 1; b.tfx = cur_tex0 >> 35 & 3; b.linear = r[0x14 + c] >> 5 & 1; const u32 wu = cur_clamp & 3, wv = cur_clamp >> 2 & 3; b.rep_u = wu == 0 || wu == 3; b.rep_v = wv == 0 || wv == 3; b.fogcol = r[0x3D] & 0xFFFFFF; b.sx0 = sc & 0x7FF; b.sx1 = sc >> 16 & 0x7FF; b.sy0 = sc >> 32 & 0x7FF; b.sy1 = sc >> 48 & 0x7FF; b.first = out->v.size(); fog_sum = fog_n = 0; open = true; ctx = c; prim = pr;
        const u32 tb = cur_tex0 & 0x3FFF, tp = cur_tex0 >> 20 & 63; skip = false; if (cur_target != SCENE) { skip = true; if (cur_target == GLOW && b.tex != NONE && tb == SCENE * 32) { glowing = true; small = 1; } else if (cur_target == GLOW) { drawn(GLOW, (fr >> 16 & 63)); small = 0; } else if (cur_target != 0) missed(M_TARGET, cur_target); }
        else if (figure && b.tex != NONE && tb == GLOW * 32 && tp <= CT24) b.tex = FIGURE_PICTURE; else if (b.tex != NONE && tb == SCENE * 32 && tp <= CT24) b.tex = PICTURE; else if (b.tex != NONE && !tb && tp <= CT24) b.tex = LAST_PICTURE; else if (b.tex != NONE && tb == GLOW * 32 && tp <= CT24 && small && !(b.blend && b.a == 0 && b.b == 2 && b.d == 1))      /* not blurred and not added: the small copy itself */
        {
            if (small == 1) { small = 2; glowing = false; Batch g; memset(&g, 0, sizeof(g)); g.kind = HALVES; g.first = b.first; g.tex = NONE; out->b.push_back(g); } b.tex = HALF_PICTURE;
        }
        else if (b.tex != NONE && tb == GLOW * 32 && tp <= CT24 && cell[tb].image == DRAWN + GLOW) { skip = true; if (glowing) { glowing = false; Batch g = b; g.kind = GLOWS; g.count = 0; g.tex = NONE; out->b.push_back(g); } }
        if (!b.colour && !b.zwrite && (!b.alpha || b.ztst == 0)) skip = true;      /* some draws write only alpha: which parts of the picture are near (then blurred) */
    }
    u32 ctx = 0, prim = 0, small = 0; bool glowing = false;
    void drawn(u32 target, u32 width) { const Grid g(target * 32, width, CT32); bool ch = false; for (u32 y = 0; y < 26; y++) for (u32 x = 0; x < width * 8; x++) { const u32 p = g(x, y); for (int k = 0; k < 3; k++) { Cell& c = cell[k * 16384 + p]; if (c.image != DRAWN + target || c.block) c = {DRAWN + target, 0, 0}, ch = true; } } gen += ch; }
    void vertex(int x, int y, u32 z, bool draw)
    {
        if (blind) return; if (!open) setup(); static const int need[8] = {1, 2, 2, 3, 3, 3, 2, 0}; const u32 type = r[0] & 7; const int n = need[type]; if (!n) return;
        if (nv == n) { if (type == 5) pv[1] = pv[2]; else for (int i = 0; i + 1 < n; i++) pv[i] = pv[i + 1]; nv = n - 1; } pv[nv++] = {x, y, z, s, t, q, uu, vv, col, fog}; if (nv < n) return;
        if (draw && !skip) { if (type >= 3 && type <= 5) { const u32 c = pv[2].c; const bool iip = prim >> 3 & 1; for (int i = 0; i < 3; i++) put(pv[i], pv[i].z, iip ? pv[i].c : c); } else if (type == 6) sprite(pv[0], pv[1]); else if (type == 0) { P b = pv[0]; b.x += 16; b.y += 16; sprite(pv[0], b); } else line(pv[0], pv[1]); } if (type == 0 || type == 1 || type == 3 || type == 6) nv = 0;
    }
    /* what the last corners of a packet leave behind, as if each had gone through reg() */
    void last(const u8* p, u32 n, bool st)
    {
        const u32 step = st ? 48 : 32, m = n < 3 ? n : 3; if (blind) { p += (n - 1) * step; take(p, st); return; }
        P k[6]; int c = 0; if (n < 3) for (int i = 0; i < nv; i++) k[c++] = pv[i]; for (u32 i = n - m; i < n; i++) { const word* w = take(p + i * step, st); k[c++] = {(int)(w[0] & 0xFFFF), (int)(w[1] & 0xFFFF), w[2] >> 4 & 0xFFFFFF, s, t, q, uu, vv, col, fog}; }
        nv = c > 3 ? 3 : c; for (int i = 0; i < nv; i++) pv[i] = k[c - nv + i];
    }
    typedef u32 __attribute__((may_alias)) word; const word* take(const u8* p, bool st) { const word* w = (const word*)p; if (st) { memcpy(&s, w, 4); memcpy(&t, w + 1, 4); memcpy(&q, w + 2, 4); w += 4; } else q = 1; col = (w[0] & 255) | (w[1] & 255) << 8 | (w[2] & 255) << 16 | w[3] << 24; fog = w[7] >> 4; return w + 4; }
    void put(const P& p, u32 z, u32 c) { const Corner k = corner(p, z, c); if (cur.fog) fog_sum += p.f, fog_n++; out->v.push_back(k); }
    Corner corner(const P& p, u32 z, u32 c)
    {
        Corner k; k.x = (p.x - (int)(r[0x18 + ctx] & 0xFFFF)) * (1 / 16.f); k.y = (p.y - (int)(r[0x18 + ctx] >> 32 & 0xFFFF)) * (1 / 16.f); k.z = (float)z; k.w = 1; k.s = k.t = 0; memcpy(k.c, &c, 4);
        if (cur.tex != NONE) { if (prim >> 8 & 1) { k.s = p.u / (16.f * (1 << (cur_tex0 >> 26 & 15))); k.t = p.v / (16.f * (1 << (cur_tex0 >> 30 & 15))); } else { const float iq = p.q != 0 ? 1 / p.q : 1; k.s = p.s * iq; k.t = p.t * iq; k.w = std::fabs(iq); } } return k;
    }
    void sprite(const P& a, const P& b) { P c = a, d = b; c.x = b.x; c.u = b.u; c.s = b.s; d.x = a.x; d.u = a.u; d.s = a.s; if (!(prim >> 8 & 1)) { c.s = b.s / (b.q ? b.q : 1); c.t = a.t / (a.q ? a.q : 1); d.s = a.s / (a.q ? a.q : 1); d.t = b.t / (b.q ? b.q : 1); P e = a, f = b; e.s /= a.q ? a.q : 1; e.t /= a.q ? a.q : 1; f.s /= b.q ? b.q : 1; f.t /= b.q ? b.q : 1; c.q = d.q = e.q = f.q = 1; put(e, b.z, b.c); put(c, b.z, b.c); put(f, b.z, b.c); put(e, b.z, b.c); put(f, b.z, b.c); put(d, b.z, b.c); return; } put(a, b.z, b.c); put(c, b.z, b.c); put(b, b.z, b.c); put(a, b.z, b.c); put(b, b.z, b.c); put(d, b.z, b.c); }
    void line(const P& a, const P& b)      /* one point wide: two triangles */
    {
        const bool flat = std::abs(b.x - a.x) >= std::abs(b.y - a.y); P k[4] = {a, a, b, b}; for (int i = 0; i < 4; i++) { const int d = (i == 1 || i == 2) ? 8 : -8; (flat ? k[i].y : k[i].x) += d; } static const u8 T[6] = {0, 1, 2, 0, 2, 3}; const bool iip = prim >> 3 & 1; for (u8 i : T) put(k[i], k[i].z, iip ? k[i].c : b.c);
    }
    void close()      /* a setting is about to change: what was collected becomes a draw */
    {
        dirty = true; if (!open) return; open = false; if (skip) return; cur.count = out->v.size() - cur.first; if (!cur.count) return; if (cur.fog) cur.fogcol |= (fog_n ? fog_sum / fog_n : 255) << 24; const u32 p = cur_tex0 & 0x3FFF;
        if (cur.tex == PICTURE || cur.tex == LAST_PICTURE) { const float ku = (1 << (cur_tex0 >> 26 & 15)) / 512.f, kv = (1 << (cur_tex0 >> 30 & 15)) / 512.f; if (ku != 1 || kv != 1) for (size_t i = cur.first; i < out->v.size(); i++) out->v[i].s *= ku, out->v[i].t *= kv; }      /* the game may call it 1024 x 1024 */
        if (cur.sx1 - cur.sx0 == 31 && cur.tex < 0)      /* rectangles over the whole picture come in 16 strips of 32 points, each time with the whole rectangle: once is enough */
        {
            float lo = 1e9f, hi = -1e9f; for (size_t i = cur.first; i < out->v.size(); i++) lo = std::min(lo, out->v[i].x), hi = std::max(hi, out->v[i].x); if (lo <= 4 && hi >= 508) { if (cur.sx0) { out->v.resize(cur.first); return; } cur.sx1 = 511; }
        }
        if (cur.tex == HALF_PICTURE) { const float ku = (1 << (cur_tex0 >> 26 & 15)) / 256.f, kv = (1 << (cur_tex0 >> 30 & 15)) / 256.f; for (size_t i = cur.first; i < out->v.size(); i++) out->v[i].s *= ku, out->v[i].t *= kv; }
        if (cur.tex >= 0) { cur.tex = texture(); if (cur.tex == NONE) { out->v.resize(cur.first); missed(M_NOTEX, p);
#ifndef __3DS__
            if (getenv("NOTEX") && picture == (u32)atoi(getenv("NOTEX"))) { const u32 psm = cur_tex0 >> 20 & 63, np = bits_of(psm) == 8 ? 16 : bits_of(psm) == 4 ? 1 : 0, csa = cur_tex0 >> 56 & 15; printf("NOTEX %u: tex0 %llx format %x %ux%u, block %x, blend %d %d%d%d%d fix %x, tfx %d tcc %d, alpha test %d %d, z %d, clut", picture, (unsigned long long)cur_tex0, psm, 1u << (cur_tex0 >> 26 & 15), 1u << (cur_tex0 >> 30 & 15), cell[p].image, cur.blend, cur.a, cur.b, cur.c, cur.d, cur.fix, cur.tfx, cur.tcc, cur.atst, cur.aref, cur.ztst); for (u32 i = 0; i < np; i++) printf(" %x", pal[(csa + i) & 15].c.image); printf("\n"); }
#endif
            return; } }
#ifndef __3DS__
        if (static const bool da = getenv("DSTA"); da && cur.blend && cur.c == 1) { static std::map<u32, u32> seen; const bool only = !out->b.empty() && !out->b.back().colour && out->b.back().alpha; const u32 key = (cur.a << 6 | cur.b << 4 | cur.d << 2 | only) << 8 | (u32)(cur.tex < 0 ? -cur.tex : 0); if (!seen[key]++ || seen[key] % 500 == 0) printf("DSTA %u: (%d - %d) * alpha of the picture + %d, tex %d, after a draw of alpha only %d, writes alpha %d, times %u\n", picture, cur.a, cur.b, cur.d, cur.tex, only, cur.alpha, seen[key]); }
#endif
        if (!out->b.empty()) { Batch& l = out->b.back(); Batch x = cur; x.first = l.first; x.count = l.count; if (l.kind == DRAW && l.first + l.count == cur.first && !memcmp(&x, &l, sizeof(x))) { l.count += cur.count; return; } } out->b.push_back(cur);
    }
    /* the texture for the current draw: the same picture, colours and settings as before? Only the blocks this draw touches count */
    int texture()
    {
        const u32 psm = cur_tex0 >> 20 & 63, tw = cur_tex0 >> 26 & 15, th = cur_tex0 >> 30 & 15, bp = cur_tex0 & 0x3FFF, wd = cur_tex0 >> 14 & 63; if (!bits_of(psm) || tw > 10 || th > 10) { missed(M_FORMAT, psm << 8 | tw << 4 | th); return NONE; } const int w = 1 << tw, h = 1 << th; u32 bw, bh, pw, ph; const u8* B; shape(psm, bw, bh, pw, ph, B);
        const u32 lo = cur_tex0, hi = cur_tex0 >> 32 & 7; const bool region = (cur_clamp & 2) || (cur_clamp & 8); const u64 cl = region ? cur_clamp : 0; const u32 ta = psm == CT24 || psm == CT16 || psm == CT16S ? (u32)(r[0x3B] & 0x80FF) | (u32)(r[0x3B] >> 32 & 0xFF) << 16 : 0; const u32 np = bits_of(psm) == 8 ? 16 : bits_of(psm) == 4 ? 1 : 0, csa = cur_tex0 >> 56 & 15;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; for (size_t i = cur.first; i < out->v.size(); i++) { const Corner& c = out->v[i]; x0 = std::min(x0, c.s); x1 = std::max(x1, c.s); y0 = std::min(y0, c.t); y1 = std::max(y1, c.t); }
        auto turn = [](float& a, float& b) { const float f = std::floor((a + b) / 2); if (a - f >= 0 && b - f <= 1) a -= f, b -= f; }; if (cur.rep_u) turn(x0, x1); if (cur.rep_v) turn(y0, y1);      /* 1.5 to 1.9 of a repeated texture is .5 to .9 */
        auto range = [&](float a, float b, int n, u32 blk, bool rep, u32 mode, u32 mn, u32 mx, u32& f, u32& l, float edge) { int i = (int)std::floor(std::max(-4.f, std::min(5.f, a)) * n - edge), j = (int)std::ceil(std::max(-4.f, std::min(5.f, b)) * n + edge) - 1; if (mode == 3) i = 0, j = n - 1; else if (mode == 2) { i = std::max<int>(i, mn); j = std::min<int>(j, mx); } else if (rep && (i < -1 || j > n)) i = 0, j = n - 1; i = std::clamp(i, 0, n - 1); j = std::clamp(j, i, n - 1); f = i >> blk; l = j >> blk; };
        const Grid grid(bp, wd, psm); u32 bx0, bx1, by0, by1, ex0, ex1, ey0, ey1; const u64 C = cur_clamp; const float edge = cur.linear ? .5f : 0; range(x0, x1, w, grid.kw, cur.rep_u, C & 3, C >> 4 & 0x3FF, C >> 14 & 0x3FF, bx0, bx1, edge); range(y0, y1, h, grid.kh, cur.rep_v, C >> 2 & 3, C >> 24 & 0x3FF, C >> 34 & 0x3FF, by0, by1, edge);
        range(x0, x1, w, grid.kw, cur.rep_u, C & 3, C >> 4 & 0x3FF, C >> 14 & 0x3FF, ex0, ex1, -.5f); range(y0, y1, h, grid.kh, cur.rep_v, C >> 2 & 3, C >> 24 & 0x3FF, C >> 34 & 0x3FF, ey0, ey1, -.5f);      /* without the half points at the edge: these blocks must be there */
        u32 wx0 = bx0, wx1 = bx1, wy0 = by0, wy1 = by1; if (cur.rep_u && (x0 * w < edge || x1 * w > w - edge)) wx0 = 0, wx1 = ((w + bw - 1) >> grid.kw) - 1; if (cur.rep_v && (y0 * h < edge || y1 * h > h - edge)) wy0 = 0, wy1 = ((h + bh - 1) >> grid.kh) - 1;      /* a repeated texture is mixed over its edges */
        const Cell* plane = &cell[psm == T4HL ? 16384 : psm == T4HH || psm == T8H ? 32768 : 0]; const u32 nx = (w + bw - 1) >> grid.kw, ny = (h + bh - 1) >> grid.kh;
        Memo& M = memo[(lo ^ lo >> 7 ^ hi ^ csa * 5) & 63]; const bool mine = M.gen == gen && (!np || M.pgen == pgen) && M.lo == lo && M.hi == hi && M.cl == cl && M.ta == ta && M.csa == csa;      /* asked the same with the same memory: the answer is known */
        if (mine && bx0 >= M.bx0 && bx1 <= M.bx1 && by0 >= M.by0 && by1 <= M.by1) { Texture& T = *tex[M.at]; T.used = now; if (!T.whole && !(wx0 >= M.wx0 && wx1 <= M.wx1 && wy0 >= M.wy0 && wy1 <= M.wy1)) more(T, psm, wx0, wx1, wy0, wy1); return M.at; }
        auto keep = [&](int at) { M = {lo, hi, ta, csa, gen, pgen, cl, at, (u16)bx0, (u16)bx1, (u16)by0, (u16)by1, (u16)wx0, (u16)wx1, (u16)wy0, (u16)wy1}; return at; };
        auto& list = find[((u64)hi << 32 | lo) ^ cl * 0x9E3779B97F4A7C15ull];
        for (u32 k = list.size(); k--;) { Texture& T = *tex[list[k]]; if (T.lo != lo || T.hi != hi || T.clamp != cl || T.texa != ta) continue; bool ok = true; for (u32 i = 0; i < np && ok; i++) ok = T.pal[i] == pal[(csa + i) & 15]; for (u32 y = by0; y <= by1 && ok; y++) for (u32 x = bx0; x <= bx1 && ok; x++) ok = T.cells[y * nx + x] == plane[grid(x, y)]; if (ok) { T.used = now; if (!T.whole) more(T, psm, wx0, wx1, wy0, wy1); return keep(list[k]); } }
        if (psm <= CT24) { const Cell& c = plane[grid(ex0, ey0)]; if (c.image == KEPT) { const float dx = (c.block % 64) * 8.f - ex0 * 8.f, dy = (c.block / 64) * 8.f - ey0 * 8.f; for (size_t i = cur.first; i < out->v.size(); i++) out->v[i].s = (out->v[i].s * w + dx) / 512, out->v[i].t = (out->v[i].t * h + dy) / 512; return KEPT_PICTURE; } }
        for (u32 y = ey0; y <= ey1; y++) for (u32 x = ex0; x <= ex1; x++) { const Cell& c = plane[grid(x, y)]; if (!c.image || c.image >= KEPT || !pool.all[c.image]->data) return NONE; } for (u32 i = 0; i < np; i++) { const Pal& p = pal[(csa + i) & 15]; if (!p.c.image || p.c.image >= KEPT || !pool.all[p.c.image]->data) return NONE; }
        Texture* T = new Texture; T->lo = lo; T->hi = hi; T->clamp = cl; T->texa = ta; T->w = w; T->h = h; for (u32 i = 0; i < np; i++) T->pal.push_back(pal[(csa + i) & 15]); T->bw = nx; T->bh = ny; T->blw = bw; T->blh = bh; T->cells.resize(nx * ny); for (u32 y = 0; y < ny; y++) for (u32 x = 0; x < nx; x++) T->cells[y * nx + x] = plane[grid(x, y)]; T->used = now; T->own = nullptr; T->bytes = T->sum = 0;
        T->whole = cl || !np || w < 8 || h < 8; T->have.assign(nx * ny, 0); palette(*T); T->most = np ? 0 : 255; for (u32 c : T->colour) T->most = std::max(T->most, c >> 24);
        { u32 n = 2166136261u; auto one = [&](u32 v) { n = (n ^ v) * 16777619u; n ^= n >> 15; }; auto what = [&](const Cell& c) { one(!c.image || c.image >= KEPT ? c.image : pool.all[c.image]->hash); one(c.block); }; one(lo); one(hi); one(ta); one(cl); one(cl >> 32); for (auto& c : T->cells) what(c); for (auto& q : T->pal) { one(q.row << 8 | q.psm); what(q.c); } T->sum = n; }
        if (T->whole) { decode(*T, psm); if (T->most == 255) { T->most = 0; for (u32 k : px) T->most = std::max(T->most, k >> 24); } if (make) make(*T); if (fill) fill(*T, 0, 0, w, h, px.data(), w); } else { if (make) make(*T); more(*T, psm, wx0, wx1, wy0, wy1); } decoded++; tex_bytes += T->bytes; u32 at = 0; while (at < tex.size() && tex[at]) at++; if (at == tex.size()) tex.push_back(T); else tex[at] = T; list.push_back(at); return keep(at);
    }
    /* one block of a picture as it lies in the chip's memory */
    void block(const Cell& c, u32* o)
    {
        const Image& im = *pool.all[c.image]; u32 bw, bh, pw, ph; const u8* B; shape(im.psm, bw, bh, pw, ph, B); const u32 nx = (im.w + bw - 1) / bw, X = c.block % nx * bw, Y = c.block / nx * bh, b = bits_of(im.psm), row = im.w * b / 8; u8* d = (u8*)o; if (b < 32) memset(o, 0, 256);
        for (u32 y = 0; y < bh && Y + y < im.h; y++) { const u8* p = im.data + (Y + y) * row + X * b / 8; const u32 n = std::min(bw, im.w - X); switch (im.psm) { case CT32: for (u32 x = 0; x < n; x++) memcpy(&o[P_32[y * 8 + x]], p + 4 * x, 4); break; case CT24: for (u32 x = 0; x < n; x++) o[P_32[y * 8 + x]] = p[3 * x] | p[3 * x + 1] << 8 | p[3 * x + 2] << 16; break;
            case CT16: case CT16S: { const u8* P = im.psm == CT16 ? P_16 : P_16S; for (u32 x = 0; x < n; x++) memcpy(d + 2 * P[y * 16 + x], p + 2 * x, 2); break; } case T8: for (u32 x = 0; x < n; x++) d[P_8[y * 16 + x]] = p[x]; break; case T4: for (u32 x = 0; x < n; x++) { const u32 k = P_4[y * 32 + x]; d[k >> 1] |= (p[x >> 1] >> (4 * (x & 1)) & 15) << (4 * (k & 1)); } break;
            case T8H: for (u32 x = 0; x < n; x++) o[P_32[y * 8 + x]] = (u32)p[x] << 24; break; case T4HL: for (u32 x = 0; x < n; x++) o[P_32[y * 8 + x]] = (u32)(p[x >> 1] >> (4 * (x & 1)) & 15) << 24; break; case T4HH: for (u32 x = 0; x < n; x++) o[P_32[y * 8 + x]] = (u32)(p[x >> 1] >> (4 * (x & 1)) & 15) << 28; break; } }
    }
    static u32 five(u32 p) { return (p & 31) << 3 | (p >> 5 & 31) << 11 | (p >> 10 & 31) << 19; }
    void palette(Texture& T) { T.colour.assign(T.pal.size() * 16, 0); for (size_t i = 0; i < T.pal.size(); i++) { u32 b[64]; const Pal& p = T.pal[i]; block(p.c, b); for (u32 k = 0; k < 16; k++) { if (p.psm <= 1) T.colour[16 * i + k] = b[p.row * 16 + P_32[(k >> 3) * 8 + (k & 7)]]; else { const u16 c = ((const u16*)b)[(p.row >> 1) * 32 + (p.psm == CT16 ? P_16 : P_16S)[(k >> 3) * 16 + (p.row & 1) * 8 + (k & 7)]]; T.colour[16 * i + k] = five(c) | (c >> 15 ? 0x80000000u : 0); } } } }
    void unpack(const Texture& T, u32 psm, const Cell& c, u32* o, u32 row, u32 n, u32 m)      /* one block, n x m points of it */
    {
        const u32* const colour = T.colour.data(); auto fix24 = [&](u32 c) { c &= 0xFFFFFF; return c | (T.texa >> 15 & 1 && !c ? 0 : (T.texa & 255) << 24); }; auto fix16 = [&](u32 c) { return five(c) | (c >> 15 ? T.texa >> 16 & 255 : T.texa >> 15 & 1 && !(c & 0x7FFF) ? 0 : T.texa & 255) << 24; }; u32 b[64]; block(c, b); const u8* d = (const u8*)b;
        for (u32 y = 0; y < m; y++, o += row) switch (psm)
        {
            case CT32: for (u32 x = 0; x < n; x++) o[x] = b[P_32[y * 8 + x]]; break; case CT24: for (u32 x = 0; x < n; x++) o[x] = fix24(b[P_32[y * 8 + x]]); break; case CT16: case CT16S: { const u8* P = psm == CT16 ? P_16 : P_16S; for (u32 x = 0; x < n; x++) o[x] = fix16(((const u16*)b)[P[y * 16 + x]]); break; } case T8: for (u32 x = 0; x < n; x++) o[x] = colour[d[P_8[y * 16 + x]]]; break;
            case T4: for (u32 x = 0; x < n; x++) { const u32 k = P_4[y * 32 + x]; o[x] = colour[d[k >> 1] >> (4 * (k & 1)) & 15]; } break; case T8H: for (u32 x = 0; x < n; x++) o[x] = colour[b[P_32[y * 8 + x]] >> 24]; break; case T4HL: for (u32 x = 0; x < n; x++) o[x] = colour[b[P_32[y * 8 + x]] >> 24 & 15]; break; case T4HH: for (u32 x = 0; x < n; x++) o[x] = colour[b[P_32[y * 8 + x]] >> 28]; break;
        }
    }
    bool there(const Cell& c) const { return c.image && c.image < KEPT && pool.all[c.image]->data; }
    void more(Texture& T, u32 psm, u32 x0, u32 x1, u32 y0, u32 y1)      /* the blocks that are still missing in this part of it */
    {
        u32 q[512]; for (u32 by = y0; by <= y1; by++) for (u32 bx = x0; bx <= x1; bx++) { u8& has = T.have[by * T.bw + bx]; if (has) continue; has = 1; const Cell& c = T.cells[by * T.bw + bx]; const u32 X = bx * T.blw, Y = by * T.blh, n = std::min<u32>(T.blw, T.w - X), m = std::min<u32>(T.blh, T.h - Y); if (there(c)) unpack(T, psm, c, q, T.blw, n, m); else memset(q, 0, sizeof(q)); if (fill) fill(T, X, Y, n, m, q, T.blw); }
    }
    void decode(Texture& T, u32 psm)
    {
        const u32 w = T.w, h = T.h; if (px.capacity() < 512 * 512) px.reserve(512 * 512); px.assign(w * h, 0); for (u32 by = 0; by < T.bh; by++) for (u32 bx = 0; bx < T.bw; bx++) { const Cell& c = T.cells[by * T.bw + bx]; const u32 X = bx * T.blw, Y = by * T.blh; if (there(c)) unpack(T, psm, c, &px[Y * w + X], w, std::min<u32>(T.blw, w - X), std::min<u32>(T.blh, h - Y)); }
        if (T.clamp) { std::vector<u32>& k = hold; if (k.capacity() < 512 * 512) k.reserve(512 * 512); k.assign(px.begin(), px.end()); const u64 C = T.clamp; auto at = [](u32 m, u32 v, u32 lo, u32 hi) { return m == 2 ? std::clamp(v, lo, std::max(lo, hi)) : m == 3 ? (v & lo) | hi : v; }; for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) px[y * w + x] = k[std::min(h - 1, at(C >> 2 & 3, y, C >> 24 & 0x3FF, C >> 34 & 0x3FF)) * w + std::min(w - 1, at(C & 3, x, C >> 4 & 0x3FF, C >> 14 & 0x3FF))]; }      /* a part of the texture that is held or repeated */
    }
    void tidy()      /* the textures that were not used for the longest time go, until a quarter is free */
    {
        gen++; std::vector<std::pair<u32, u32>> o; for (u32 i = 0; i < tex.size(); i++) if (tex[i] && tex[i]->used + 4 < now) o.push_back({tex[i]->used, i}); std::sort(o.begin(), o.end()); for (auto& [u, i] : o) { if (tex_bytes < tex_limit * 3 / 4) break; Texture* T = tex[i]; if (drop) drop(*T); tex_bytes -= T->bytes; for (auto& [k, l] : find) l.erase(std::remove(l.begin(), l.end(), i), l.end()); delete T; tex[i] = nullptr; }
    }
public:
    void sizes(u32* n) const { n[0] = pool.all.size(); n[1] = mended.size(); n[2] = find.size(); n[3] = places.size(); n[4] = tex.size(); n[5] = 0; for (auto& [k, v] : places) n[5] += v.capacity() * 2; }      /* how many of everything: does something grow for ever? */
    void in_use(std::vector<u8>& m) const { m.assign(pool.all.size(), 0); for (auto& c : cell) if (c.image < m.size()) m[c.image] = 1; for (auto& p : pal) if (p.c.image < m.size()) m[p.c.image] = 1; }      /* pictures that still lie in the chip's memory */
};
/* one number over everything that is drawn, the same on PC and 3DS */
inline u32 number(const Out& o, const Flat& f)
{
    u32 h = 2166136261u; auto all = [&](const void* d, size_t n) { const u32* q = (const u32*)d; for (size_t i = 0; i < n / 4; i++) h = (h ^ q[i]) * 16777619u, h ^= h >> 15; };
    /* field by field: the bytes between the fields can hold anything */
    for (auto& b : o.b) { const u32 x[] = {(u32)b.kind, b.first, b.count, b.tex >= 0 ? f.tex[b.tex]->sum : (u32)b.tex, (u32)(b.linear | b.rep_u << 1 | b.rep_v << 2 | b.tcc << 3 | b.blend << 4 | b.zwrite << 5 | b.colour << 6 | b.alpha << 7 | b.fog << 8), (u32)(b.tfx | b.a << 8 | b.b << 16 | b.c << 24), (u32)(b.d | b.fix << 8 | b.atst << 16 | b.aref << 24), b.ztst, b.fogcol, (u32)(u16)b.sx0 | (u32)(u16)b.sy0 << 16, (u32)(u16)b.sx1 | (u32)(u16)b.sy1 << 16}; all(x, sizeof(x)); }
    all(o.v.data(), o.v.size() * sizeof(Corner)); return h;
}
}
