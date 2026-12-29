/* Pieces of the models' list that belong to no converted model: things the game puts together or colours while it runs (the player's Gummi ship: its blocks get their colours from small pictures the game sends before them). They go the slow way: through the copy of the vector unit (vu1.h) in flat.h.
 * strange() goes through the list once more, only when the translator found such pieces, and copies what the unit needs for them: its program, the camera, the settings before them, the pieces themselves, and of the pictures only those that a piece uses. The known models are left out */
#pragma once
#include "lists.h"
#include "flat.h"
namespace flat {
template <class Chain> void strange(Chain next, const std::vector<u32>& at, Feed& f)
{
    enum { MOST = 72 };      /* more: a whole room that is still on its way from the card */
    static const u8 W[16] = {4, 2, 1, 0, 8, 4, 2, 0, 12, 6, 3, 0, 16, 8, 4, 2}; f.clear(); if (at.empty() || at.size() > MOST) return;
    struct Bit { const u8* d; u32 n; s32 image; };      /* image: number of the picture it belongs to, -1: none */ struct Image { u32 from, to; bool used; const u8* data; }; static std::vector<Bit> bits; static std::vector<Image> images; bits.clear(); images.clear(); lists::Piece p; size_t k = 0; bool mine = false, take = false, data = false, head = false; const u8* code = nullptr; u32 left = 0; u64 tex0 = 0; s32 now = -1;
    auto put = [&](const u8* d, u32 n) { if (!n) return; if (!bits.empty() && bits.back().image == now && bits.back().d + bits.back().n == d) bits.back().n += n; else bits.push_back({d, n, now}); };
    auto use = [&](u32 a, u32 n) { for (size_t i = images.size(); i--;) if (images[i].from < a + n && images[i].to > a) { images[i].used = true; if (images[i].from <= a && images[i].to >= a + n) break; } };
    auto piece = [&] {
#ifndef __3DS__
        if (getenv("ODDPIECE")) printf("ODDPIECE at %x, texture %x, format %x\n", at[k], (u32)tex0 & 0x3FFF, (u32)(tex0 >> 20) & 63);
#endif
        static const u8 bpp[4] = {32, 24, 16, 16}; const u32 psm = tex0 >> 20 & 63, b = psm < 3 ? bpp[psm] : psm == 10 ? 16 : psm == 0x13 ? 8 : psm == 0x14 ? 4 : 32; use(tex0 & 0x3FFF, std::max<u32>(1, ((1u << (tex0 >> 26 & 15)) * (1u << (tex0 >> 30 & 15)) * b / 8 + 255) / 256)); if (psm >= 0x13) use(tex0 >> 37 & 0x3FFF, 4); };
    auto go = [&](const u8* d, u32 n, bool strange_)
    {
        while (n >= 4)
        {
            if (left)
            {
                const u32 q = std::min(left, n);
                if (head)      /* a picture's head: where it goes, and at the end how much comes */
                {
                    head = false; u64 v[2], e; if (q >= 32) memcpy(v, d + 16, 16), memcpy(&e, d + q - 16, 8);
                    if (q == 96 && left == 96 && v[1] == 0x50 && (e >> 58 & 3) == 2) { const u32 b = v[0] >> 32 & 0x3FFF; images.push_back({b, b + (u32)((e & 0x7FFF) + 15) / 16, false, nullptr}); bits.back().n -= 4; if (!bits.back().n) bits.pop_back(); now = images.size() - 1; put(code, 4); }
                    else for (u32 i = 16; i + 16 <= q; i += 16) { memcpy(v, d + i, 16); if (v[1] == 6) tex0 = v[0]; }
                } if (take) put(d, q); if (data && !images[now].data) images[now].data = d; left -= q; d += q; n -= q; if (!left && data) data = false, now = -1; continue; }
            u32 w; memcpy(&w, d, 4); const u32 op = w >> 24 & 0x7F, num = w >> 16 & 0xFF, imm = w & 0xFFFF; take = true;
            if (op >= 0x60) { left = ((num ? num : 256) * W[op & 15] + 3) & ~3u; if (imm & 0x8000) { if (!(imm & 0x3FF)) { mine = strange_; if (mine) piece(); } take = mine; } }
            else if (op == 0x4A) left = (num ? num : 256) * 8; else if (op == 0x50 || op == 0x51)
            {
                left = (imm ? imm : 65536) * 16; if (now >= 0) data = true; else head = true, code = d;      /* what a picture's head has announced, or settings: looked at when they come (the command can stand in the tag, before them) */
            }
            else if (op == 0x20) left = 4; else if (op == 0x30 || op == 0x31) left = 16; else if (op == 0x17) take = mine;
            if (take && op) put(d, 4); d += 4; n -= 4;
        }
    };
    while (next(p)) { const bool s = k < at.size() && p.addr == at[k]; if (k == at.size() && !mine) break; static u8 tags[8192][8]; static u32 nt = 0; u8* t = tags[nt++ & 8191]; memcpy(t, p.tag + 2, 8); go(t, 8, false); go(p.data, p.qwc * 16, s); if (s) k++; else if (k == at.size() && ((p.tag[2] >> 24 & 0x7F) == 0x17 || (p.tag[3] >> 24 & 0x7F) == 0x17)) break; }
    static std::vector<u32> lies; lies.clear();      /* the pictures that lie in the chip's memory now: the game sends the same one before each block */
    for (u32 i = 0; i < images.size(); i++) { Image& m = images[i]; if (!m.used) continue; bool same = false; for (u32 k : lies) same |= images[k].data == m.data && images[k].from == m.from && images[k].to == m.to; if (same && m.data) { m.used = false; continue; } lies.erase(std::remove_if(lies.begin(), lies.end(), [&](u32 k) { return images[k].from < m.to && images[k].to > m.from; }), lies.end()); lies.push_back(i); }
#ifndef __3DS__
    if (getenv("ODDWHAT")) { static int once = 0; if (once++ % 200 == 0) { u32 a = 0, c = 0; for (auto& b : bits) (b.image < 0 ? a : c) += b.n; printf("ODDWHAT: %zu pieces, other %u KB, pictures %u KB in %zu:", at.size(), a / 1024, c / 1024, images.size()); for (auto& m : images) printf(" %x-%x%s@%p", m.from, m.to, m.used ? "*" : "", (const void*)m.data); printf("\n"); } }
#endif
    f.put(4, 0); f.w.push_back(3u << 28); const size_t rec = f.w.size(); for (auto& b : bits) if (b.image < 0 || images[b.image].used) { const size_t o = f.w.size(); f.w.resize(o + b.n / 4); memcpy(&f.w[o], b.d, b.n); } f.w[rec - 1] += f.w.size() - rec;
}
}
