/* The translator: reads the list the game builds for the PS2's vector unit and turns it into draws of the converted models (gate6/pack6.py).
 * Everything that moves comes from the list: camera, places, bones, tint, fog, texture shift, and which parts are drawn. No PS2 or 3DS functions in here. */
#pragma once
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include "raw.h"
namespace lists {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16; typedef int32_t s32;
struct Tex { u16 w, h; u8 format, levels, ru, rv; u32 at, size; };
struct Draw { u8 alpha, scroll; u16 tex; u8 cull, prio; u16 nbones; u32 vb, nv, range, ranges; float grid[4], uv[4]; u16 bone[24]; };
struct Range { u16 part, pad; u32 first, count; };
struct Ident { u32 at; u16 qwc, part; u32 hlo, hhi; u16 packet, nmat; u32 mat; u64 hash() const { return (u64)hhi << 32 | hlo; } };
struct Vertex { s16 p[4]; s16 u[2]; u8 c[4]; };
enum { SOFT = 2, BODY = 4, SHINE = 8, LIT = 16 };      /* LIT: light for every corner (Port Royal's people); the corner's colour is the direction of the surface (128 = 0). */ /* Draw::scroll of gate6/pack7.py: corners on several bones; the simple body for the shadow; a reflection: instead of a place in the texture every corner has the direction of the surface (x, y in u, z in p[3], 32767 = 1) */
struct FaceSet { s32 at; u32 bytes; u16 n, pieces; u32 first, index; };      /* pictures of eyes or a mouth: place in the game's file from the model's start, size of one, how many; the pieces of our textures they change */
struct FacePiece { u32 at, size; };
enum { NOID = 0xFFFFFFFF };
struct Sample { u32 model; s32 at; u32 h; };      /* 64 bytes of a model's textures in the game's file, counted from the model's start: tells models with the same pieces apart (gate7/twins.py) */
static inline u32 sample(const u8* p) { u32 w[16], h = 2166136261u; memcpy(w, p, 64); for (u32 x : w) { h = (h ^ x) * 16777619u; h ^= h >> 15; } return h; }
struct Model
{
    mutable u32 id = NOID, slot = 0;      /* id: its number in the whole game (gate7/store.h), the same on both sides; slot: its place in Translator::models */
    const Sample* samples = nullptr; u32 nsample = 0;      /* stay when it is thrown out */ bool absent = false;      /* absent: thrown out of memory; the translator keeps short numbers of its pieces to recognise it (Translator::leave) */
    std::string name; std::vector<u8> file; u32 kind = 0, bones = 0, parts = 0, ntex = 0, ndraw = 0, nrange = 0, nident = 0, nvb = 0, nib = 0; const Tex* tex; const Draw* draw; const Range* range; const Ident* ident; const u16* mat; const u8* vb; const u16* ib; const u8* td; u32 ninv = 0, nface = 0; const float* inv = nullptr; const FaceSet* face = nullptr; const FacePiece* piece = nullptr; const u16* face_index = nullptr; const u8* face_data = nullptr; u32 ntd = 0, paper = 0; mutable bool grey = false;      /* ntd: bytes of all textures; paper: place of the textures in the game's file, counted from the model. grey: the game has taken the colours out of them (Timeless River: everything that is loaded there) */
    std::vector<u32> of_part, part_ranges;                /* part -> its ranges */
    std::vector<u16> range_draw;
    bool open(const char* path)
    {
        FILE* f = fopen(path, "rb"); if (!f) return false; fseek(f, 0, SEEK_END); file.resize(ftell(f)); rewind(f); const bool ok = fread(file.data(), 1, file.size(), f) == file.size(); fclose(f); return ok && use(file.data());
    }
    void leave(void) { ident = nullptr; nident = nrange = 0; std::vector<u32>().swap(of_part); std::vector<u32>().swap(part_ranges); std::vector<u16>().swap(range_draw); tex = nullptr; draw = nullptr; range = nullptr; mat = nullptr; vb = nullptr; ib = nullptr; td = nullptr; inv = nullptr; absent = true; }      /* before its memory is given back */
    bool use(const u8* b)          /* the file is already in memory */
    {
        const u32* h = (const u32*)b; if (h[0] != 0x374c364b) return false; kind = h[1]; bones = h[2]; parts = h[3]; ntex = h[4]; tex = (const Tex*)(b + h[5]); ndraw = h[6]; draw = (const Draw*)(b + h[7]); nrange = h[8]; range = (const Range*)(b + h[9]); nident = h[10]; ident = (const Ident*)(b + h[11]); absent = false; mat = (const u16*)(b + h[13]); nvb = h[14]; vb = b + h[15]; nib = h[16]; ib = (const u16*)(b + h[17]); td = b + h[19]; ntd = h[18]; paper = h[30]; ninv = h[20]; inv = (const float*)(b + h[21]); nface = h[22]; face = (const FaceSet*)(b + h[23]); piece = (const FacePiece*)(b + h[25]); face_index = (const u16*)(b + h[27]); face_data = b + h[29];
        range_draw.resize(nrange); for (u32 d = 0; d < ndraw; d++) for (u32 r = 0; r < draw[d].ranges; r++) range_draw[draw[d].range + r] = d;
        of_part.assign(parts + 1, 0); for (u32 r = 0; r < nrange; r++) of_part[range[r].part + 1]++; for (u32 p = 0; p < parts; p++) of_part[p + 1] += of_part[p]; part_ranges.resize(nrange); std::vector<u32> k(of_part.begin(), of_part.end()); for (u32 r = 0; r < nrange; r++) part_ranges[k[range[r].part]++] = r; return true;
    }
};
struct Piece { u32 addr, qwc; u32 tag[4]; const u8* data; };          /* one step of the list: 4 words of its tag, then the data */
struct Block { float m[16]; u32 tint[4]; float fog[4]; };             /* camera (with the place of the model), row vectors, w = distance; the result is in 1/1 points of the PS2's 4096 x 4096 field */
struct State { u64 frame, zbuf, test, alpha, fogcol, xyoffset, scissor; bool operator==(const State& o) const { return !memcmp(this, &o, sizeof(o)); } };
struct Call { const Model* m; u16 draw; u16 block, state; s16 du, dv; u32 first, count; u32 bones; u32 shine; };      /* shine: for a reflection, place of its 8 numbers in Picture::shine; bones: place of the first of m->bones matrices in Picture::bone */
struct Shade { u16 size, first, count, block, state; u8 alpha; };      /* a character's shadow: its body (Picture::bodies, first and count) drawn into a picture of its own, size x size points */
struct Ground { u16 shade, matrix; u32 before; };      /* a piece of the room (Picture::grounds) drawn once more with that picture on it, before the call with this number */
struct Look_ { const Model* m; u16 face, picture; };
struct Picture { std::vector<Shade> shades; std::vector<Call> bodies, grounds; std::vector<Ground> ground; std::vector<float> matrix, shine; std::vector<Look_> looks;      /* shine: x, y, z, 1 of a direction times these = place in the texture, 4096 = its width */
   
    void clear(void) { shades.clear(); bodies.clear(); grounds.clear(); ground.clear(); matrix.clear(); shine.clear(); looks.clear(); blocks.clear(); states.clear(); calls.clear(); bone.clear(); bone_set.clear(); unknown_at.clear(); first_unknown = parts = unknown = missing_bones = skipped_target = shadow = 0; }
    std::vector<Block> blocks; std::vector<State> states; std::vector<Call> calls; raw_vector<float> bone; std::vector<u8> bone_set; u32 first_unknown = 0;      /* unknown pieces before the first known one: the Gummi menus begin with a rectangle that makes everything behind it far away, and with the ship */
    u32 parts = 0, unknown = 0, missing_bones = 0, skipped_target = 0, shadow = 0; std::vector<u32> unknown_at; };
inline u64 fnv(const u8* p, u32 n) { u64 h = 0xcbf29ce484222325ull; for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull; return h; }
class Translator
{
    struct Slot { u32 addr; u16 loaded, ident; }; enum { N = 1 << 15, NO = 0xFFFF }; std::vector<Slot> tab = std::vector<Slot>(N, Slot{0, 0, 0}); struct Loaded { const Model* m; u32 base; u8 head[16]; u32 paint; }; std::vector<Loaded> loaded; u32 used = 0;       /* an entry with loaded = NO: this address is not a model */
    struct H { u64 h; u16 model, ident; bool operator<(const H& o) const { return h != o.h ? h < o.h : model != o.model ? model < o.model : ident < o.ident; } }; std::vector<H> hashes;      /* sorted by h, else in the order of the models */
    struct Gone { u32 h; u16 model, pad; bool operator<(const Gone& o) const { return h != o.h ? h < o.h : model < o.model; } }; std::vector<Gone> gone; std::vector<u16> left_; std::vector<const Model*> lost; u32 tries = 0, repaints = 0;      /* repaints: other textures at the place of a known model: its twin is there now. gone: the pieces of the models that were thrown out; left_: these models, the oldest first; lost: wanted again and not here yet */
    const u8* (*mem)(u32 addr);
    static u32 slot(u32 a) { return (a >> 4) * 2654435761u >> 17; }
    const Slot* look(u32 a) const { for (u32 i = slot(a);; i = (i + 1) & (N - 1)) { if (tab[i].addr == a) return &tab[i]; if (!tab[i].addr) return nullptr; } }
    void put(u32 a, u16 l, u16 id) { u32 i = slot(a); while (tab[i].addr && tab[i].addr != a) i = (i + 1) & (N - 1); if (!tab[i].addr) { tab[i] = {a, l, id}; used++; } else if (tab[i].loaded == NO) tab[i] = {a, l, id}; }
    void forget() { std::fill(tab.begin(), tab.end(), Slot{0, 0, 0}); loaded.clear(); used = 0; }
    /* how many of its samples are in the game's memory, in 1/1000 */
    u32 fits(const Model* m, u32 base) const { u32 n = 0; for (u32 i = 0; i < m->nsample; i++) { const u8* p = mem(base + m->samples[i].at); n += p && sample(p) == m->samples[i].h; } n = m->nsample ? n * 1000 / m->nsample : 0; return n < 1000 && greyed(m, base) && m->name.find("_WI") != std::string::npos ? 500 + n / 2 : n; }      /* in Timeless River the game has changed the colours that tell twins apart: the one made for that world, then */
    bool greyed(const Model* m, u32 base) const { static const u8 is[4] = {0, 0, 1, 0}; const u8* q = m->paper ? mem(base + m->paper) : nullptr; return q && !memcmp(q, is, 4); }      /* the mark the game itself puts there (0x131DA8) when it takes the colours out */
    u32 paint(const Model* m, u32 base) const { u32 h = 0; for (u32 i = 0; i < m->nsample; i++) if (const u8* p = mem(base + m->samples[i].at)) h = h * 31 + sample(p); return h; }
    const Slot* find(u32 a, const u8* d, u32 q)
    {
        u64 v; memcpy(&v, d, 8); const u16 mark = v ^ v >> 16 ^ v >> 32 ^ v >> 48; if (const Slot* s = look(a)) { if (s->loaded != NO) return s; if (s->ident == mark) return nullptr; }      /* something else is there now: look again */
        if (used > N * 3 / 4) return nullptr;      /* full: run_list() empties it before the next picture */
        const u64 h = fnv(d, q * 16 < 64 ? q * 16 : 64); u32 bm = 0, bb = 0, bf = 0; bool best = false;
        for (auto it = std::lower_bound(hashes.begin(), hashes.end(), h, [](const H& x, u64 v) { return x.h < v; }); it != hashes.end() && it->h == h; ++it) if (const H& e = *it; models[e.model]->ident[e.ident].qwc == q) { const Model* m = models[e.model]; const u32 base = a - m->ident[e.ident].at; if (best && m->nident < models[bm]->nident) continue; const bool twin = best && m->nident == models[bm]->nident; if (twin && (!m->nsample || bf == 1000)) continue;      /* every piece of the model must be there; the first one that is not ends it */
            u32 k = 0; while (k < m->nident) { const Ident& i = m->ident[k]; const u8* p = mem(base + i.at); if (!p || fnv(p, i.qwc * 16 < 64 ? i.qwc * 16 : 64) != i.hash()) break; k++; } if (k == m->nident) { const u32 f = fits(m, base); if (twin && f <= bf) continue; best = true; bm = e.model; bb = base; bf = f; } }
        if (!best) { for (auto g = std::lower_bound(gone.begin(), gone.end(), (u32)h, [](const Gone& x, u32 v) { return x.h < v; }); g != gone.end() && g->h == (u32)h; ++g) want(models[g->model]); put(a, NO, mark); return nullptr; }
        if (models[bm]->nsample && bf < 1000) for (auto g = std::lower_bound(gone.begin(), gone.end(), (u32)h, [](const Gone& x, u32 v) { return x.h < v; }); g != gone.end() && g->h == (u32)h; ++g) if (const Model* m = models[g->model]; m->nsample && fits(m, bb) == 1000) want(m);      /* the right one was thrown out: its twin until it is back */
        Loaded l; l.paint = paint(models[bm], bb); l.m = models[bm]; l.base = bb; memcpy(l.head, mem(bb + l.m->ident[0].at), 16); loaded.push_back(l); for (u32 k = 0; k < l.m->nident; k++) put(bb + l.m->ident[k].at, loaded.size() - 1, k); return look(a);
    }
    /* vector unit commands and the graphics chip's registers */
    u64 reg[256]; u32 left = 0, fill = 0; u8 op = 0; u16 imm = 0; u8 num = 0; u32 here = 0; u8 buf[4096]; struct Gif { u32 image = 0, left = 0; bool ad = false, fresh = false; } g2, g3; float sh[16], li[12] = {}; u32 last_shine = 0, last_n = 0; bool new_sh = false, mine = false; int mode = 0;      /* mine: what lies in the buffer for shadows is the body of a known model */ s16 du = 0, dv = 0; u32 extras = 0;      /* what the game's program does besides: 2 moves the texture, 0x10 lamps, 0x20 a reflection (texture places from the surface's direction), 0x4000 a shadow */ Block block; bool new_block = false;
    void picture(u32 a)      /* the game copies a picture from there: the eyes or the mouth of a known model? */
    {
        if ((reg[0x50] >> 56 & 63) != 0x13 || !out) return; for (auto& l : loaded) for (u32 k = 0; k < l.m->nface; k++) { const FaceSet& f = l.m->face[k]; const u32 o = a - (l.base + f.at); if (o >= f.bytes * f.n || o % f.bytes) continue; for (auto& x : out->looks) if (x.m == l.m && x.face == k) { x.picture = o / f.bytes; return; } out->looks.push_back({l.m, (u16)k, (u16)(o / f.bytes)}); return; }
    }
    void gif(Gif& g, const u8* p, u32 qw, u32 at = 0) { const u8* const p0 = p; for (; qw; qw--, p += 16) { if (g.image && g.fresh) { g.fresh = false; if (at) picture(at + (p - p0)); } if (u32& n = g.image ? g.image : g.left; n && (g.image || !g.ad)) { const u32 k = n < qw ? n : qw; n -= k; qw -= k - 1; p += (k - 1) * 16; continue; } if (g.left) { g.left--; u64 v; memcpy(&v, p, 8); reg[p[8]] = v; if (p[8] == 0x4C && (v & 0x1FF) == 0x140) mine = false; continue; } u64 lo; memcpy(&lo, p, 8); const u32 n = lo & 0x7FFF, fl = lo >> 58 & 3, nr = (lo >> 60 & 15) ? (u32)(lo >> 60 & 15) : 16; if (fl == 2) g.image = n, g.fresh = true; else if (fl == 0) { g.left = n * nr; u64 k; memcpy(&k, p + 8, 8); g.ad = (k ^ 0xEEEEEEEEEEEEEEEEull) << (64 - 4 * nr) == 0; } else { g.left = (n * nr + 1) / 2; g.ad = false; } } }
    void done()
    {
        if (op != 0x6C) return;
#ifndef __3DS__
        if (static const bool ex = getenv("EXTRAS"); ex && !(imm & 0x8000)) { static u32 seen[1024] = {}; u32& s = seen[(imm & 0x3FF) << 4 & 1023 | (num & 15)]; const u32 fl = num == 10 && !(imm & 0x3FF) ? ((const u32*)buf)[36] : extras; const u32 bit = 1u << (fl >> 4 & 3) * 8 + (fl & 15) % 8; if (!(s & bit)) { s |= bit; printf("SENDS %x x %u, does %x:", imm & 0x3FF, num, fl); for (u32 k = 0; k < std::min<u32>(num, 10) * 4; k++) printf(" %g", ((const float*)buf)[k]); printf("\n"); } }
#endif
        const u32 at = imm & 0x3FF; if (imm & 0x8000 && at == 0 && num >= 4) { if (!out->parts) out->first_unknown++; out->unknown++; out->unknown_at.push_back(here); }      /* the head of a vertex packet that belongs to no known model */
        if (!(imm & 0x8000) && at == 0 && num == 10) { const float* f = (const float*)buf; memcpy(block.tint, buf + 16, 16); memcpy(block.fog, buf + 32, 16); memcpy(block.m, f + 20, 64); new_block = true; }
        else if (!(imm & 0x8000) && num < 4 && at >= 10 && at + num <= 14) memcpy(sh + (at - 10) * 4, buf, num * 16);
        else if (!(imm & 0x8000) && at == 10 && num == 4) { memcpy(sh, buf, 64); new_sh = true; }
        else if (!(imm & 0x8000) && at == 5 && num == 3) memcpy(li, buf, 48);      /* where the three lights come from */
        else if (!(imm & 0x8000) && at == 9 && num == 1) { const int* v = (const int*)buf; du = (s16)v[2]; dv = (s16)v[3]; extras = (u32)v[0]; }
    }
    void feed(const u8* p, u32 n, u32 at = 0)
    {
        const u8* const p0 = p;
        while (n)
        {
            if (left) { const u32 k = n < left ? n : left; if (op == 0x50 || op == 0x51) gif(g2, p, k / 16, at ? at + (p - p0) : 0); else if (fill + k <= sizeof(buf)) memcpy(buf + fill, p, k), fill += k; p += k; n -= k; left -= k; if (!left) done(); continue; }
            memcpy(&imm, p, 2); num = p[2]; op = p[3] & 0x7F; p += 4; n -= 4; fill = 0; static const u8 W[16] = {32, 16, 8, 0, 64, 32, 16, 0, 96, 48, 24, 0, 128, 64, 32, 16};
            if (op >= 0x60) left = ((num ? num : 256) * W[op & 15] / 8 + 3) & ~3u; else if (op == 0x4A) left = (num ? num : 256) * 8; else if (op == 0x50 || op == 0x51) left = (imm ? imm : 65536) * 16; else if (op == 0x20) left = 4; else if (op == 0x30 || op == 0x31) left = 16;
        }
    }
    Picture* out = nullptr; const Model* cur = nullptr; u32 cur_loaded = 0, cur_bones = 0, cur_shine = 0; std::vector<u8> mark; std::vector<u32> run; bool ordered = false; const Ident* skin = nullptr; u32 skin_at = 0; s16 run_du = 0, run_dv = 0;
    void emit(u32 r0, u32 n, u32 d) { const Range& a = cur->range[r0]; Call c; c.m = cur; c.draw = d; c.block = out->blocks.size() - 1; c.state = out->states.size() - 1; c.du = run_du; c.dv = run_dv; c.first = a.first; c.count = cur->range[r0 + n - 1].first + cur->range[r0 + n - 1].count - a.first; c.bones = cur_bones; c.shine = cur_shine; if (mode == 1) { out->bodies.push_back(c); out->shades.back().count++; } else if (mode == 2) { out->grounds.push_back(c); out->ground.push_back({(u16)(out->shades.size() - 1), (u16)(out->matrix.size() / 16 - 1), (u32)out->calls.size()}); } else out->calls.push_back(c); }
    void flush()       /* the parts collected so far become draws. Solid parts: in the order of the pack (few state changes). Mixed with the background: in the order of the game */
    {
        if (run.empty()) return;
        if (!ordered) std::sort(run.begin(), run.end());
        for (size_t i = 0; i < run.size();) { size_t j = i + 1; const u32 d = cur->range_draw[run[i]]; while (j < run.size() && run[j] == run[j - 1] + 1 && cur->range_draw[run[j]] == d) j++; emit(run[i], j - i, d); i = j; } run.clear();
    }
    void shine(const float* v, u32 n) { if (out->shine.empty() || last_n != n || memcmp(&out->shine[last_shine], v, n * 4)) { flush(); last_shine = out->shine.size(); last_n = n; out->shine.insert(out->shine.end(), v, v + n); } cur_shine = last_shine; }
    void part(const Slot& s)
    {
        const Loaded& l = loaded[s.loaded]; const Ident& id = l.m->ident[s.ident]; if (l.m->absent) { want(l.m); out->unknown++; skin = nullptr; return; } State st = {reg[0x4C], reg[0x4E], reg[0x47], reg[0x42], reg[0x3D], reg[0x18], reg[0x40]};
        /* a body goes into the buffer for shadows (0x140); its picture lies on the pieces of the ground that come next: their texture is that buffer, or its blurred copy */
        const bool body = l.m->kind == 3 && l.m->of_part[id.part] < l.m->of_part[id.part + 1]; int want = 0;      /* most characters have a simple body for this; the others (Sora in the sea, many large opponents) are drawn whole */
        if ((st.frame & 0x1FF) != target) { if (!body || (st.frame & 0x1FF) != 0x140) { out->skipped_target++; skin = nullptr; return; } want = 1; mine = true; }
        else if ((reg[6] & 0x3FFF) >= 0x2800 && (reg[6] & 0x3FFF) < 0x2C00) { out->shadow++; if (out->shades.empty() || !mine || (!new_sh && mode != 2)) { skin = nullptr; return; } want = 2; }
        if (want != mode) { flush(); mode = want; } if (want == 2 && new_sh) { flush(); out->matrix.insert(out->matrix.end(), sh, sh + 16); new_sh = false; }
#ifndef __3DS__
        if (static const bool ex = getenv("EXTRAS"); ex) { static std::vector<std::pair<const Model*, u32>> seen; std::pair<const Model*, u32> k{l.m, extras << 2 | (u32)want}; if (std::find(seen.begin(), seen.end(), k) == seen.end()) { seen.push_back(k); const float* f = sh; printf("EXTRAS %x mode %d %s part %u, blend %llx, matrix %g %g %g %g | %g %g %g | %g %g %g | %g %g %g\n", extras, want, l.m->name.c_str(), id.part, (unsigned long long)st.alpha, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[8], f[9], f[10], f[12], f[13], f[14]); } }
#endif
        const bool fresh = want == 1 && (new_block || out->shades.empty());
        if (new_block || cur != l.m || cur_loaded != s.loaded) { flush(); if (new_block) out->blocks.push_back(block); cur = l.m; cur_loaded = s.loaded; new_block = false; if (cur->kind == 3) { cur_bones = out->bone.size() / 16; out->bone.resize(out->bone.size() + cur->bones * 16); out->bone_set.resize(out->bone.size() / 16); } }
        if (fresh) out->shades.push_back({(u16)((st.frame >> 16 & 63) * 64), (u16)out->bodies.size(), 0, (u16)(out->blocks.size() - 1), 0, (u8)(reg[1] >> 24)});
        if (out->states.empty() || !(out->states.back() == st)) { flush(); out->states.push_back(st); } if (fresh) out->shades.back().state = out->states.size() - 1;
        if (du != run_du || dv != run_dv) { flush(); run_du = du; run_dv = dv; }
        if (l.m->of_part[id.part] < l.m->of_part[id.part + 1] && l.m->draw[l.m->range_draw[l.m->part_ranges[l.m->of_part[id.part]]]].scroll & SHINE)
        {
            float v[8]; for (int k = 0; k < 2; k++) { for (int i = 0; i < 3; i++) v[k * 4 + i] = sh[4 + i * 4 + k] * sh[k] / 32767; v[k * 4 + 3] = sh[2 + k]; }
            shine(v, 8);
#ifndef __3DS__
            if (!(extras & 0x20)) { static u32 n = 0; if (!(n++ & n)) printf("SHINE: %s part %u is a reflection, but the game does not ask for one (%x)\n", l.m->name.c_str(), id.part, extras); }
#endif
        }
        else if (l.m->of_part[id.part] < l.m->of_part[id.part + 1] && l.m->draw[l.m->range_draw[l.m->part_ranges[l.m->of_part[id.part]]]].scroll & LIT)
        {
            float v[24] = {}; for (int k = 0; k < 3; k++) if (!(extras & 0x10)) v[12 + k * 4 + 3] = 128; else { for (int i = 0; i < 3; i++) v[k * 4 + i] = li[i * 4 + k]; for (int i = 0; i < 4; i++) v[12 + k * 4 + i] = sh[i * 4 + k] * 128; }      /* three rows: how much of each light; red, green, blue: of the three lights, and what is there without */
            shine(v, 24);
        }
        const u32 a = st.alpha & 0xFF; ordered = a != 0x2A && !(st.test >> 4 & 0x78); if (id.packet == 0) { out->parts++; for (u32 k = l.m->of_part[id.part]; k < l.m->of_part[id.part + 1]; k++) run.push_back(l.m->part_ranges[k]); }
        skin = id.nmat ? &id : nullptr; skin_at = 0;
    }
public:
    u32 repainted(void) const { return repaints; }
    std::vector<const Model*> models; u32 target = 0xD8;
    Translator(const u8* (*memory)(u32)) : mem(memory) { memset(reg, 0, sizeof(reg)); }
    std::vector<const Model*> wanted;      /* models of the list that are not in memory any more */
    void want(const Model* m) { for (auto* w : wanted) if (w == m) return; wanted.push_back(m); if (std::find(lost.begin(), lost.end(), m) == lost.end()) lost.push_back(m); }
    void drop_gone(u32 slot) { gone.erase(std::remove_if(gone.begin(), gone.end(), [&](const Gone& g) { return g.model == slot; }), gone.end()); left_.erase(std::remove(left_.begin(), left_.end(), slot), left_.end()); }
    void leave(Model* m)      /* thrown out: before its memory is given back. Only a short number for each piece stays. Of very many the oldest are forgotten: the game reads them from the disc again when it needs them */
    {
        const size_t n = gone.size(); const u32 s = m->slot; for (u32 k = 0; k < m->nident; k++) gone.push_back({(u32)m->ident[k].hash(), (u16)s, 0}); std::sort(gone.begin() + n, gone.end()); gone.erase(std::unique(gone.begin() + n, gone.end(), [](const Gone& a, const Gone& b) { return a.h == b.h; }), gone.end()); std::inplace_merge(gone.begin(), gone.begin() + n, gone.end()); left_.push_back(s);
        while (gone.size() > 100000 && left_.size() > 1) drop_gone(left_.front()); hashes.erase(std::remove_if(hashes.begin(), hashes.end(), [&](const H& h) { return h.model == s; }), hashes.end()); forget(); m->leave();
    }
    void back(const Model* m) { drop_gone(m->slot); lost.erase(std::remove(lost.begin(), lost.end(), m), lost.end()); enter(m); }      /* it is in memory again */
    void enter(const Model* m) { const size_t n = hashes.size(); for (u32 k = 0; k < m->nident; k++) hashes.push_back({m->ident[k].hash(), (u16)m->slot, (u16)k}); std::sort(hashes.begin() + n, hashes.end()); std::inplace_merge(hashes.begin(), hashes.begin() + n, hashes.end()); if (used) forget(); }      /* what was no model before may be this one */
    u32 known(void) const { return hashes.size(); } u32 known_gone(void) const { return gone.size(); }
    void add(const Model* m)
    {
        if (m->id == NOID) m->id = models.size(); m->slot = models.size(); models.push_back(m); enter(m);
    }
    void set(u8 r, u64 v) { reg[r] = v; } const u64* regs() const { return reg; }
    void direct(const u8* p, u32 qwc) { gif(g3, p, qwc); }      /* the small lists that go straight to the graphics chip: only their settings matter here */
    template <class Next> void run_list(Next next, Picture& o)        /* next(Piece&) gives the pieces one after another */
    {
        out = &o; o.clear(); cur = nullptr; new_block = false; left = 0; g2 = Gif(); du = dv = run_du = run_dv = 0; run.clear(); skin = nullptr; mode = 0; new_sh = mine = false; if (used > N * 3 / 4 || (!lost.empty() && ++tries % 64 == 0)) forget(); for (auto& l : loaded) if (memcmp(l.head, mem(l.base + l.m->ident[0].at), 16) || (l.m->nsample && repaints < 2000 && paint(l.m, l.base) != l.paint && ++repaints)) { forget(); break; }
        for (auto& l : loaded) l.m->grey = greyed(l.m, l.base);
        Piece p; int depth = 0, inside = -1; u32 called = 0;
        while (next(p))
        {
            const u32 id = p.tag[0] >> 28 & 7;
            if (inside >= 0) { if (called) { const Slot* s = find(called, p.data, p.qwc); called = 0; if (s) part(*s); else inside = -1; } if (inside >= 0) { if (id == 5) depth++; if (id == 6 && --depth == inside) inside = -1; continue; } }
            if (id == 3 && p.qwc) { if (skin && p.qwc == 4 && p.tag[3] >> 24 == 0x6C && (p.tag[3] >> 16 & 0xFF) == 4) { const u32 b = cur->mat[skin->mat + skin_at++]; memcpy(&o.bone[(cur_bones + b) * 16], p.data, 64); o.bone_set[cur_bones + b] = 1; if (skin_at == skin->nmat) skin = nullptr; continue; } if (!left) if (const Slot* s = find(p.addr, p.data, p.qwc)) { part(*s); continue; } }
            here = p.addr; feed((const u8*)(p.tag + 2), 8); feed(p.data, p.qwc * 16, p.addr); if (id == 5) { called = (p.tag[1] & 0x1FFFFFFF) + 16; if constexpr (requires { next.skip(); }) if (const Slot* s = look(called); s && s->loaded != NO) { part(*s); next.skip(); called = 0; continue; }      /* a known part: nothing in there is needed */
                inside = depth++; } if (id == 6) depth--;
        }
        flush(); for (auto* v : {&o.calls, &o.bodies}) for (auto& c : *v) if (c.m->kind == 3) { const Draw& d = c.m->draw[c.draw]; for (u32 k = 0; k < d.nbones; k++) if (!o.bone_set[c.bones + d.bone[k]])
        {
            o.missing_bones++; memset(&o.bone[(c.bones + d.bone[k]) * 16], 0, 64);
#ifndef __3DS__
            if (static const bool w = getenv("BONES"); w) { u32 used = 0; for (u32 q = 0; q < c.count; q++) { const u16 at = ((const u16*)c.m->ib)[c.first + q]; if (d.scroll & SOFT) { const u8* v = c.m->vb + d.vb + at * 24; for (int j = 0; j < 4; j++) used += v[16 + j] == k * 3 && v[20 + j]; } else used += ((const s16*)(c.m->vb + d.vb + at * 16))[3] == (s16)k; } printf("BONES %s D%u: bone %u is not there, %u of %u corners drawn hang on it\n", c.m->name.c_str(), c.draw, d.bone[k], used, c.count); }
#endif
        } }
    }
};
/* goes through a list in the game's memory as the PS2's DMA would (chain mode, both levels of calls) */
struct Chain
{
    const u8* (*mem)(u32); u32 tadr, stack[2] = {}, madr, qwc; int sp = 0; bool end = false; bool chain;
    Chain(const u8* (*memory)(u32), u32 chcr, u32 madr_, u32 qwc_, u32 tadr_) : mem(memory), tadr(tadr_), madr(madr_), qwc(qwc_ & 0xFFFF), chain((chcr >> 2 & 3) == 1) {}
    void skip(void) { if (sp) tadr = stack[--sp]; else end = true; }      /* leaves the call that was just entered */
    bool operator()(Piece& p)
    {
        if (qwc) { p.addr = madr; p.qwc = qwc; memset(p.tag, 0, 16); p.data = mem(madr); qwc = 0; return true; } if (!chain || end) return false;
        const u32* t = (const u32*)mem(tadr); const u32 n = t[0] & 0xFFFF, id = t[0] >> 28 & 7, ad = t[1]; memcpy(p.tag, t, 16); p.qwc = n; p.addr = tadr + 16;
        switch (id) { case 0: p.addr = ad; end = true; break; case 1: tadr += 16 + n * 16; break; case 2: tadr = ad; break; case 3: case 4: p.addr = ad; tadr += 16; break; case 5: if (sp < 2) stack[sp++] = tadr + 16 + n * 16; tadr = ad; break; case 6: if (sp) tadr = stack[--sp]; else end = true; break; case 7: end = true; break; }
        p.data = mem(p.addr); return true;
    }
};
/* the settings in the small lists that go straight to the graphics chip, in their order: game side. The other side gives them to Translator::set before the next list */
struct Settings
{
    struct One { u8 r; u64 v; }; std::vector<One> s; u32 image = 0, left = 0; bool ad = false;
    void feed(const u8* p, u32 qw) { while (qw) { if (u32& n = image ? image : left; n && (image || !ad)) { const u32 k = n < qw ? n : qw; n -= k; qw -= k; p += k * 16; continue; } if (left) { left--; One o; memcpy(&o.v, p, 8); o.r = p[8]; if (o.r == 6 || o.r == 0x18 || o.r == 0x3D || o.r == 0x40 || o.r == 0x42 || o.r == 0x47 || o.r == 0x4C || o.r == 0x4E) s.push_back(o); qw--; p += 16; continue; } u64 lo, k; memcpy(&lo, p, 8); memcpy(&k, p + 8, 8); const u32 n = lo & 0x7FFF, fl = lo >> 58 & 3, nr = (lo >> 60 & 15) ? (u32)(lo >> 60 & 15) : 16; ad = false; if (fl == 2 || fl == 3) image = n; else if (fl == 0) { left = n * nr; ad = (k ^ 0xEEEEEEEEEEEEEEEEull) << (64 - 4 * nr) == 0; } else left = (n * nr + 1) / 2; qw--; p += 16; } }
};
/* one number over everything the translator puts out. models: their order must be the same on both sides */
inline u32 number(const Picture& p, const std::vector<const Model*>& models)
{
    u32 h = 2166136261u; auto w = [&](u32 x) { h = (h ^ x) * 16777619u; h ^= h >> 15; }; auto all = [&](const void* d, size_t n) { const u32* q = (const u32*)d; for (size_t i = 0; i < n / 4; i++) w(q[i]); };
    for (auto& b : p.blocks) all(&b, sizeof(b)); for (auto& s : p.states) { all(&s, 48); w(s.scissor); w(s.scissor >> 32); } (void)models; for (auto& c : p.calls) { w(c.m->id); w(c.draw); w(c.block << 16 | c.state); w((u16)c.du | (u32)(u16)c.dv << 16); w(c.first); w(c.count); w(c.bones); if (c.m->draw[c.draw].scroll & (SHINE | LIT)) w(c.shine); } if (!p.shine.empty()) all(p.shine.data(), p.shine.size() * 4);
    if (!p.bone.empty()) for (size_t i = 0; i < p.bone_set.size(); i++) { w(p.bone_set[i]); if (p.bone_set[i]) all(&p.bone[i * 16], 64); } w(p.parts); w(p.unknown); w(p.missing_bones); w(p.shadow); w(p.skipped_target);
    if (!p.shades.empty() || !p.looks.empty()) { auto id = [&](const Model* x) { w(x->id); }; for (auto& s : p.shades) { w(s.size | s.first << 16); w(s.count | s.block << 16); w(s.state | s.alpha << 16); } for (auto* v : {&p.bodies, &p.grounds}) for (auto& c : *v) { id(c.m); w(c.draw); w(c.block << 16 | c.state); w(c.first); w(c.count); w(c.bones); } for (auto& g : p.ground) { w(g.shade | g.matrix << 16); w(g.before); } if (!p.matrix.empty()) all(p.matrix.data(), p.matrix.size() * 4); for (auto& l : p.looks) { id(l.m); w(l.face << 16 | l.picture); } }
    return h;
}
}
