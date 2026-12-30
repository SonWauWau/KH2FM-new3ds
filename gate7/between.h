/* The picture between two steps of the game. The game calculates 30 steps a second; the drawing puts one more picture between two of them: the same draws as the newer step, but everything stands in the middle between its two places.
 * Every object of the new step is looked for in the step before (same model, nearest to where it would be if only the camera had moved). What is not found there stands still in the room. Effects are flat corners by now: they move with the camera.
 * No 3DS functions in here: gate4/live.cpp tests it on the PC (BETWEEN=1) */
#pragma once
#include <math.h>
#include "../gate6/lists.h"
#include "../gate6/flat.h"
namespace between {
using namespace lists; typedef double D4[4][4];
struct Inst { const Model* m; u32 block, bones; float q[3]; s32 from; };      /* one object: its matrices in the picture; q: where its middle is, seen from the camera; from: the same object in the step before, -1 = none */
/* what is kept of a step for the next one */
struct Step { std::vector<Block> blocks; raw_vector<float> bone; std::vector<u8> bone_set; std::vector<Inst> inst; std::vector<float> matrix; struct Sh { const Model* m; u32 count; s32 matrix; }; std::vector<Sh> shade; struct Slide { u32 inst; u16 draw; s16 du, dv; }; std::vector<Slide> slide; s32 room = -1; bool there = false; };
struct Lens { float fx = 500, fy = 500, cx = 2048, cy = 2048; };
static inline void row(const float* v, const float* m, float* o) { for (int k = 0; k < 4; k++) o[k] = v[0] * m[k] + v[1] * m[4 + k] + v[2] * m[8 + k] + m[12 + k]; }
struct Between
{
    std::vector<s16> slide;      /* textures that move over their surface (water): du, dv for every call, or empty */ std::vector<Block> blocks; raw_vector<float> bone; std::vector<float> matrix; float K[16]; bool moves = false; double za = 0, zb = 0; Lens lens; u32 found = 0, lost = 0; float shift = 0; const char* why = "";      /* K: a place in the new picture (x w, y w, z w, w; field coordinates) -> in the middle one; za, zb: z = za + zb / w; shift: how far the camera moves things, in points */
    static bool inverse(const float* a, D4 o)
    {
        double m[4][8]; for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) m[i][k] = a[i * 4 + k], m[i][4 + k] = i == k;
        /* the columns have very different sizes (z up to 2^24): each is brought to about 1 first */
        double s[4]; for (int k = 0; k < 4; k++) { s[k] = 0; for (int i = 0; i < 4; i++) s[k] = std::max(s[k], fabs(m[i][k])); if (!(s[k] > 0)) return false; for (int i = 0; i < 4; i++) m[i][k] /= s[k]; }
        for (int c = 0; c < 4; c++) { int p = c; for (int i = c + 1; i < 4; i++) if (fabs(m[i][c]) > fabs(m[p][c])) p = i; if (fabs(m[p][c]) < 1e-12) return false; if (p != c) for (int k = 0; k < 8; k++) std::swap(m[p][k], m[c][k]); const double d = 1 / m[c][c]; for (int k = c; k < 8; k++) m[c][k] *= d; for (int i = 0; i < 4; i++) if (i != c) { const double f = m[i][c]; if (f != 0) for (int k = c; k < 8; k++) m[i][k] -= f * m[c][k]; } }
        for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) o[i][k] = m[i][4 + k] / s[i]; return true;
    }
    /* the camera's middle and how strongly it enlarges, from the room's matrix */
    static Lens lens_of(const float* m)
    {
        Lens l; double ww = 0, xw = 0, yw = 0; for (int i = 0; i < 3; i++) ww += m[i * 4 + 3] * m[i * 4 + 3], xw += m[i * 4] * m[i * 4 + 3], yw += m[i * 4 + 1] * m[i * 4 + 3]; if (!(ww > 0)) return l; l.cx = xw / ww; l.cy = yw / ww; double a = 0, b = 0;
        for (int i = 0; i < 3; i++) { const double x = m[i * 4] - l.cx * m[i * 4 + 3], y = m[i * 4 + 1] - l.cy * m[i * 4 + 3]; a += x * x; b += y * y; } l.fx = std::max(1., sqrt(a / ww)); l.fy = std::max(1., sqrt(b / ww)); return l;
    }
    void seen(const float* h, float* q) const { q[0] = (h[0] - lens.cx * h[3]) / lens.fx; q[1] = (h[1] - lens.cy * h[3]) / lens.fy; q[2] = h[3]; }
    static float apart(const float* a, const float* b) { const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; }
    /* the objects of a picture. While its models are still in memory */
    void list(const Picture& p, Step& s)
    {
        s.inst.clear(); s.shade.clear(); s.slide.clear(); s.room = -1; size_t most = 0, n = 0; s32 last_block = -1; const Model* last_m = nullptr; u32 last_b = ~0u;
        for (auto& c : p.calls) { if (c.m == last_m && c.block == last_block && (c.m->kind != 3 || c.bones == last_b)) { if (c.m->kind == 2 && ++n > most) most = n, s.room = s.inst.size() - 1; continue; } last_m = c.m; last_block = c.block; last_b = c.bones; n = 0; s.inst.push_back({c.m, c.block, c.m->kind == 3 ? c.bones : ~0u, {}, -1}); if (c.m->kind == 2 && !most) most = 1, s.room = s.inst.size() - 1; }
        if (s.room >= 0) lens = lens_of(p.blocks[s.inst[s.room].block].m); else if (!s.inst.empty()) lens = lens_of(p.blocks[s.inst[0].block].m); size_t at = 0; last_m = nullptr; last_block = -1; last_b = ~0u;
        for (auto& c : p.calls)
        {
            if ((c.du | c.dv) && at && c.m == last_m && c.block == last_block && (c.m->kind != 3 || c.bones == last_b)) s.slide.push_back({(u32)at - 1, c.draw, c.du, c.dv}); else if (c.du | c.dv) s.slide.push_back({(u32)at, c.draw, c.du, c.dv});
            if (c.m == last_m && c.block == last_block && (c.m->kind != 3 || c.bones == last_b)) continue; last_m = c.m; last_block = c.block; last_b = c.bones; Inst& i = s.inst[at++]; const Draw& d = c.m->draw[c.draw]; float h[4], g[4]; const float* v = d.grid;
            if (i.bones != ~0u) { const float* B = &p.bone[(c.bones + (d.nbones ? d.bone[0] : 0)) * 16]; for (int k = 0; k < 3; k++) g[k] = B[12 + k]; v = g; } row(v, p.blocks[c.block].m, h); seen(h, i.q);
        }
        for (u32 i = 0; i < p.shades.size(); i++) s.shade.push_back({p.shades[i].count ? p.bodies[p.shades[i].first].m : nullptr, p.shades[i].count, -1}); for (auto& g : p.ground) if (g.shade < s.shade.size() && s.shade[g.shade].matrix < 0) s.shade[g.shade].matrix = g.matrix; s.there = true;
    }
    /* the numbers of a picture that is done are kept for the next one (changed places with the older ones, nothing is copied) */
    static void keep(Picture& p, Step& s) { std::swap(p.blocks, s.blocks); std::swap(p.bone, s.bone); std::swap(p.bone_set, s.bone_set); std::swap(p.matrix, s.matrix); }
    static void half(const float* a, const float* b, float* o) { for (int i = 0; i < 16; i++) o[i] = (a[i] + b[i]) * .5f; }
    /* the middle of two turned things is too small; each of the three directions gets its length back. false: they point in opposite directions */
    static bool stretch(const float* a, const float* b, float* o, const Lens* l)
    {
        for (int i = 0; i < 3; i++)
        {
            float A[3], B[3], O[3]; if (l) { auto s = [&](const float* m, float* q) { q[0] = (m[i * 4] - l->cx * m[i * 4 + 3]) / l->fx; q[1] = (m[i * 4 + 1] - l->cy * m[i * 4 + 3]) / l->fy; q[2] = m[i * 4 + 3]; }; s(a, A); s(b, B); s(o, O); } else for (int k = 0; k < 3; k++) A[k] = a[i * 4 + k], B[k] = b[i * 4 + k], O[k] = o[i * 4 + k];
            const float la = A[0] * A[0] + A[1] * A[1] + A[2] * A[2], lb = B[0] * B[0] + B[1] * B[1] + B[2] * B[2], lo = O[0] * O[0] + O[1] * O[1] + O[2] * O[2], w = (la + lb) * .5f; if (lo > w * .995f || w <= 0) continue; if (lo < w * .08f) return false; const float f = sqrtf(w / lo); for (int k = 0; k < 4; k++) o[i * 4 + k] *= f;
        }
        return true;
    }
    enum { FAR = 220 };      /* nothing moves further in one step; more is another object, or it was put somewhere else */
    /* a: the step before; p, s: the new one (list(p, s) was called). false: no picture between them (why) */
    bool make(const Step& a, const Picture& p, Step& s)
    {
        moves = false; found = lost = 0; shift = 0; if (!a.there || a.inst.empty() || s.inst.empty()) { why = "nothing before"; return false; }
        /* how the camera moved: the largest piece of the room, before and now */
        D4 C; bool cam = false; if (s.room >= 0) { const Inst& r = s.inst[s.room]; const float* now = p.blocks[r.block].m; const Inst* o = nullptr; float near = 1e30f; for (auto& x : a.inst) if (x.m == r.m) { const float d = apart(x.q, r.q); if (d < near) near = d, o = &x; } D4 I; if (o && inverse(now, I)) { const float* b4 = a.blocks[o->block].m; for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) { double v = 0; for (int j = 0; j < 4; j++) v += I[i][j] * b4[j * 4 + k]; C[i][k] = v; } cam = true;
            double ww = 0, zw = 0; for (int i = 0; i < 3; i++) ww += now[i * 4 + 3] * (double)now[i * 4 + 3], zw += now[i * 4 + 2] * (double)now[i * 4 + 3]; za = zw / ww; zb = now[14] - za * now[15]; } }
        if (!cam) { why = "no room"; return false; }
        for (int px = 0; px < 5; px++) for (float w : {400.f, 3000.f}) { static const float P[5][2] = {{0, 0}, {-200, -150}, {200, -150}, {-200, 150}, {200, 150}}; const double x = lens.cx + P[px][0], y = lens.cy + P[px][1], z = za + zb / w, h[4] = {x * w, y * w, z * w, w}; double o[4]; for (int k = 0; k < 4; k++) { o[k] = 0; for (int j = 0; j < 4; j++) o[k] += h[j] * C[j][k]; } if (o[3] < w * .25) { why = "cut"; return false; } if (w > 1000 || !px) shift = std::max<float>(shift, hypot(o[0] / o[3] - x, o[1] / o[3] - y)); }
        if (shift > 170) { why = "cut"; return false; }
        for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) K[i * 4 + k] = (float)((C[i][k] + (i == k)) * .5); moves = true;
        /* the same objects in both */
        static std::vector<u8> taken; taken.assign(a.inst.size(), 0); static std::vector<float> want; want.resize(s.inst.size() * 3); for (size_t i = 0; i < s.inst.size(); i++) { const Inst& x = s.inst[i]; const double h[4] = {x.q[0] * lens.fx + lens.cx * (double)x.q[2], x.q[1] * lens.fy + lens.cy * (double)x.q[2], za * x.q[2] + zb, x.q[2]}; float o[4]; for (int k = 0; k < 4; k++) { double v = 0; for (int j = 0; j < 4; j++) v += h[j] * C[j][k]; o[k] = (float)v; } seen(o, &want[i * 3]); s.inst[i].from = -1; }
        for (int round = 0; round < 2; round++) { size_t hint = 0; for (size_t i = 0; i < s.inst.size(); i++)
        {
            Inst& x = s.inst[i]; if (x.from >= 0) continue; const float lim = round ? (float)(FAR * FAR) : 4; float best = lim; s32 at = -1; const size_t n = a.inst.size(); for (size_t j = 0; j < n; j++) { size_t t = hint + j; if (t >= n) t -= n; const Inst& y = a.inst[t]; if (taken[t] || y.m != x.m || (x.bones == ~0u) != (y.bones == ~0u)) continue; const float d = apart(y.q, &want[i * 3]); if (d < best) { best = d; at = t; if (d < 4) break; } }
            if (at >= 0) { x.from = at; taken[at] = 1; hint = at + 1; if (hint >= n) hint = 0; } if (round) (at >= 0 ? found : lost)++; } } found = s.inst.size() - lost;
        /* its matrices: the middle of both */
        blocks = p.blocks; bone.resize(p.bone.size()); if (p.bone.size()) memcpy(&bone[0], &p.bone[0], p.bone.size() * 4); static std::vector<u8> done; done.assign(blocks.size(), 0); static std::vector<u8> moved; moved.assign(p.bone.size() / 16, 0);
        auto by_camera = [&](u32 b) { const float* m = p.blocks[b].m; float* o = blocks[b].m; for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) { double v = 0; for (int j = 0; j < 4; j++) v += m[i * 4 + j] * (C[j][k] + (j == k)); o[i * 4 + k] = (float)(v * .5); } };
        for (auto& x : s.inst)
        {
            if (!done[x.block]) { done[x.block] = 1; if (x.from < 0) by_camera(x.block); else { const float* b4 = a.blocks[a.inst[x.from].block].m; float* o = blocks[x.block].m; half(b4, p.blocks[x.block].m, o); if (!stretch(b4, p.blocks[x.block].m, o, &lens)) by_camera(x.block); } }
            if (x.from < 0 || x.bones == ~0u || moved[x.bones]) continue; moved[x.bones] = 1; const u32 ob = a.inst[x.from].bones; for (u32 i = 0; i < x.m->bones; i++) { if (!p.bone_set[x.bones + i] || !a.bone_set[ob + i]) continue; const float *b4 = &a.bone[(ob + i) * 16], *now = &p.bone[(x.bones + i) * 16]; float* o = &bone[(x.bones + i) * 16]; half(b4, now, o); if (!stretch(b4, now, o, nullptr)) memcpy(o, now, 48); }
        }
        for (size_t b = 0; b < blocks.size(); b++) if (!done[b]) { by_camera(b); }
        /* shadows: the small pictures are the new ones, their place on the ground is in the middle */
        matrix = p.matrix; for (size_t i = 0; i < s.shade.size(); i++) { const s32 now = s.shade[i].matrix; if (now < 0) continue; const float* n = &p.matrix[now * 16]; s32 at = -1; float best = 1e30f; for (auto& y : a.shade) if (y.m == s.shade[i].m && y.count == s.shade[i].count && y.matrix >= 0) { const float* o = &a.matrix[y.matrix * 16]; float d = 0; for (int k = 0; k < 16; k++) d += fabsf(o[k] - n[k]); if (d < best) best = d, at = y.matrix; } if (at >= 0) for (auto& g : p.ground) if (g.shade == i) { const float *o = &a.matrix[at * 16], *m = &p.matrix[g.matrix * 16]; half(o, m, &matrix[g.matrix * 16]); } }
        slide.clear(); if (!s.slide.empty())
        {
            slide.resize(p.calls.size() * 2); size_t at = 0, hint = 0; const size_t n = a.slide.size(); for (size_t i = 0; i < p.calls.size(); i++)
            {
                const Call& c = p.calls[i]; slide[i * 2] = c.du; slide[i * 2 + 1] = c.dv; if (!(c.du | c.dv) || at >= s.slide.size()) continue; const Step::Slide& x = s.slide[at++]; const s32 from = s.inst[x.inst].from; if (from < 0) continue;
                for (size_t j = 0; j < n; j++) { size_t t = hint + j; if (t >= n) t -= n; const Step::Slide& y = a.slide[t]; if (y.inst != (u32)from || y.draw != x.draw) continue; const int du = c.du - y.du, dv = c.dv - y.dv; if (abs(du) < 1024) slide[i * 2] = c.du - du / 2; if (abs(dv) < 1024) slide[i * 2 + 1] = c.dv - dv / 2; hint = t + 1 < n ? t + 1 : 0; break; }      /* further than that: it began again */
            }
        }
        why = "drawn"; return true;
    }
    /* Does a draw of windows and effects lie in the room (then it moves with the camera) or on the screen? In the room: what asks for the depth, or textured things at different depths. Not: what covers everything; what lay at exactly the same place in the step before (the portrait at the lower right asks for the depth, too) */
    static u32 spot(const flat::Corner& c) { u32 w[3], h = 2166136261u; memcpy(w, &c, 12); for (u32 x : w) { h = (h ^ x) * 16777619u; h ^= h >> 15; } return h; }
    static bool in_room(const flat::Batch& b, const flat::Corner* v, const std::vector<u32>& before)
    {
        if (b.kind != flat::DRAW || !b.count || (b.ztst < 2 && b.tex < 0)) return false; v += b.first; bool one = true; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; for (u32 i = 0; i < b.count && one; i++) { one = v[i].z == v[0].z; x0 = std::min(x0, v[i].x); x1 = std::max(x1, v[i].x); y0 = std::min(y0, v[i].y); y1 = std::max(y1, v[i].y); }
        if (one && (b.ztst < 2 || (x0 <= 0 && x1 >= 512 && y0 <= 0 && y1 >= 416))) return false; for (u32 k : {(u32)0, (u32)(b.count - 1)}) if (std::binary_search(before.begin(), before.end(), spot(v[k]))) return false; return true;
    }
    static void spots(const flat::Out& o, std::vector<u32>& to) { for (auto& b : o.b) if (b.kind == flat::DRAW && b.count) to.push_back(spot(o.v[b.first])), to.push_back(spot(o.v[b.first + b.count - 1])); }      /* sort them afterwards */
    /* ox, oy: where the picture begins in the field. n corners from v to o */
    void corners(const flat::Corner* v, flat::Corner* o, u32 n, float ox, float oy) const
    {
        const float a = (float)za, b = (float)zb; for (u32 i = 0; i < n; i++, v++, o++)
        {
            *o = *v; const float d = v->z - a; if (d * b <= 0) continue; const float w = b / d; if (w > 1e6f) continue; const float x = v->x + ox, y = v->y + oy, z = v->z;      /* everything / w */
            const float W = x * K[3] + y * K[7] + z * K[11] + K[15]; if (W < .2f) continue; const float r = 1 / W; o->x = (x * K[0] + y * K[4] + z * K[8] + K[12]) * r - ox; o->y = (x * K[1] + y * K[5] + z * K[9] + K[13]) * r - oy; o->z = (x * K[2] + y * K[6] + z * K[10] + K[14]) * r; o->w = v->w * W;
        }
    }
};
}
