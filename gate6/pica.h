/* PC: draws what gate6/flat.h puts out with the operations the 3DS has (one texture, a product, alpha and depth test, one blend), at the PS2's size. For comparing with the reference */
#pragma once
#include <cstdlib>
#include "flat.h"
struct Canvas
{
    int w = 512, h = 416; std::vector<uint32_t> c, z; std::vector<uint8_t> px; flat::Flat* f = nullptr; uint32_t cannot = 0, no_last = 0; std::vector<uint32_t> kept, last, half; std::vector<std::vector<uint32_t>> data; Canvas() : c(512 * 416), z(512 * 416) {}
    typedef uint32_t u32; static u32 lerp(u32 a, u32 b, float k) { u32 r = 0; for (int i = 0; i < 32; i += 8) r |= (u32)((a >> i & 255) * (1 - k) + (b >> i & 255) * k + .5f) << i; return r; }
    static u32 sample(const u32* d, int w, int h, float u, float v, bool lin, bool ru, bool rv) { auto at = [&](int x, int y) { x = ru ? x & (w - 1) : std::clamp(x, 0, w - 1); y = rv ? y & (h - 1) : std::clamp(y, 0, h - 1); return d[y * w + x]; }; if (!lin) return at((int)std::floor(u), (int)std::floor(v)); u -= .5f; v -= .5f; const int x = (int)std::floor(u), y = (int)std::floor(v); return lerp(lerp(at(x, y), at(x + 1, y), u - x), lerp(at(x, y + 1), at(x + 1, y + 1), u - x), v - y); }
    void glow()
    {
        const int W = 256, H = 208; std::vector<u32> g(W * H), k; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const u32 p = c[(y * 2) * w + x * 2]; g[y * W + x] = p >> 24 > 128 ? p & 0xFFFFFF : 0; }
        /* twelve times half of itself, moved: by 1 and 2 points each way, then stretched by 6 points from each side */
        static const float M[12][4] = {{0, 1, -1, 1}, {1, 1, 0, 1}, {0, 1, 1, 1}, {-1, 1, 0, 1}, {0, 1, -2, 1}, {0, 1, 0, 1}, {0, 1, 2, 1}, {0, 1, 0, 1}, {0, 1, 0, 202 / 208.f}, {0, 250 / 256.f, 0, 1}, {0, 1, 6, 202 / 208.f}, {6, 250 / 256.f, 0, 1}};
        static const float U[12] = {0, -1, 0, 1, 0, -2, 0, 2, 0, 0, 0, 6}; const bool same = getenv("RECURSE");      /* as the reference: reads what it has just written */
        for (int p = 0; p < 12; p++) { k = g; auto& K = same ? g : k; const int x0 = p == 1 ? 1 : p == 5 ? 2 : 0, x1 = p == 3 ? W - 1 : p == 7 ? W - 2 : W, y0 = p == 0 ? 1 : p == 4 ? 2 : 0, y1 = p == 2 ? H - 1 : p == 6 ? H - 2 : H; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { const u32 a = sample(K.data(), W, H, (x + .0f) * M[p][1] + U[p] + .5f, y * M[p][3] + M[p][2] + .5f, true, false, false), o = K[y * W + x]; u32 r = 0; for (int i = 0; i < 24; i += 8) r |= (u32)(((((int)(a >> i & 255) - (int)(o >> i & 255)) * 64) >> 7) + (int)(o >> i & 255)) << i; g[y * W + x] = r; } }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const u32 a = sample(g.data(), W, H, x / 2.f + .5f, y / 2.f + .5f, true, false, false); u32& o = c[y * w + x]; u32 r = o & 0xFF000000; for (int i = 0; i < 24; i += 8) r |= std::min(255u, (o >> i & 255) + (a >> i & 255)) << i; o = r; }
    }
    void draw(const flat::Out& o)
    {
        for (auto& b : o.b) { if (b.kind == flat::GLOWS) { glow(); continue; } if (b.kind == flat::HALVES) { half.assign(256 * 256, 0); for (int y = 0; y < 208; y++) for (int x = 0; x < 256; x++) { u32 r = 0; for (int i = 0; i < 32; i += 8) { u32 s = 0; for (int k = 0; k < 4; k++) s += c[std::max(0, y * 2 - (k >> 1)) * w + std::max(0, x * 2 - (k & 1))] >> i & 255; /* the game's copy: points 2x - 1 and 2x */ r |= (s + 2) / 4 << i; } half[y * 256 + x] = r; } continue; } if (b.kind == flat::KEEPS) { kept.assign(512 * 512, 0); for (int y = 0; y < h; y++) memcpy(&kept[y * 512], &c[y * w], 2048); continue; } flat::Mix mx; if (!flat::mix(b, mx)) cannot++; std::vector<u32> pic; const u32* t = nullptr; int tw = 0, th = 0; if (b.tex >= 0) { const flat::Texture& T = *f->tex[b.tex]; t = data[(size_t)T.own - 1].data(); tw = T.w; th = T.h; } else if (b.tex == flat::KEPT_PICTURE) { if (kept.empty()) kept.assign(512 * 512, 0); t = kept.data(); tw = th = 512; } else if (b.tex == flat::HALF_PICTURE) { if (half.empty()) half.assign(256 * 256, 0); t = half.data(); tw = th = 256; } else if (b.tex == flat::LAST_PICTURE) { if (last.empty()) last.assign(512 * 512, 0), no_last++; t = last.data(); tw = th = 512; } else if (b.tex == flat::PICTURE) { pic.assign(512 * 512, 0); for (int y = 0; y < h; y++) memcpy(&pic[y * 512], &c[y * w], 2048); t = pic.data(); tw = th = 512; }
            for (u32 i = b.first; i + 2 < b.first + b.count; i += 3) tri(b, &o.v[i], t, tw, th); }
    }
    void tri(const flat::Batch& b, const flat::Corner* v, const u32* t, int tw, int th)
    {
        int X[3], Y[3], k[3] = {0, 1, 2}; for (int i = 0; i < 3; i++) X[i] = (int)std::lround(v[i].x * 16), Y[i] = (int)std::lround(v[i].y * 16); long long ar = (long long)(X[1] - X[0]) * (Y[2] - Y[0]) - (long long)(X[2] - X[0]) * (Y[1] - Y[0]); if (!ar) return; if (ar < 0) { std::swap(X[1], X[2]); std::swap(Y[1], Y[2]); std::swap(k[1], k[2]); ar = -ar; }
        const int x0 = std::max({(std::min({X[0], X[1], X[2]}) + 15) >> 4, 0, (int)b.sx0}), x1 = std::min({std::max({X[0], X[1], X[2]}) >> 4, w - 1, (int)b.sx1}), y0 = std::max({(std::min({Y[0], Y[1], Y[2]}) + 15) >> 4, 0, (int)b.sy0}), y1 = std::min({std::max({Y[0], Y[1], Y[2]}) >> 4, h - 1, (int)b.sy1});
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
        {
            float L[3]; bool in = true; for (int i = 0; i < 3; i++) { const int j = (i + 1) % 3, l = (i + 2) % 3, dx = X[l] - X[j], dy = Y[l] - Y[j]; const long long e = (long long)dx * (y * 16 - Y[j]) - (long long)dy * (x * 16 - X[j]); const bool tl = dy < 0 || (dy == 0 && dx > 0); if (e < 0 || (e == 0 && !tl)) { in = false; break; } L[i] = (float)((double)e / ar); } if (!in) continue;
            float z_ = 0, iw = 0, s = 0, tt = 0, C[4] = {}; for (int i = 0; i < 3; i++) { const flat::Corner& q = v[k[i]]; const float a = L[i] / q.w; z_ += L[i] * q.z; iw += a; s += a * q.s; tt += a * q.t; for (int n = 0; n < 4; n++) C[n] += a * q.c[n]; } s /= iw; tt /= iw; for (float& n : C) n /= iw * 255;
            float o[4] = {C[0], C[1], C[2], C[3]}; if (t) { const u32 p = sample(t, tw, th, s * tw, tt * th, b.linear, b.rep_u, b.rep_v); float T[4]; for (int n = 0; n < 4; n++) T[n] = (p >> (8 * n) & 255) / 255.f; for (int n = 0; n < 3; n++) o[n] = b.tfx == 1 ? T[n] : std::min(1.f, T[n] * C[n] * 2); o[3] = b.tcc ? (b.tfx == 1 ? T[3] : std::min(1.f, T[3] * C[3] * 2)) : C[3]; }
            if (b.fog) { const float g = (b.fogcol >> 24) / 255.f; for (int n = 0; n < 3; n++) o[n] = o[n] * g + (b.fogcol >> (8 * n) & 255) / 255.f * (1 - g); }
            const int al = (int)(o[3] * 255 + .5f), rf = b.aref; const bool ok = b.atst == 1 ? true : b.atst == 2 ? al < rf : b.atst == 3 ? al <= rf : b.atst == 4 ? al == rf : b.atst == 5 ? al >= rf : b.atst == 6 ? al > rf : b.atst == 7 ? al != rf : false; if (!ok) continue; u32 zz = z_ <= 0 ? 0 : z_ >= 16777215 ? 0xFFFFFF : (u32)z_, &dz = z[y * w + x]; if (b.ztst == 0 || (b.ztst == 2 && zz < dz) || (b.ztst == 3 && zz <= dz)) continue;
            if (b.zwrite) dz = zz; u32& d = c[y * w + x]; if (!b.colour) { if (b.alpha) d = (d & 0xFFFFFF) | (u32)al << 24; continue; } float D[3], r[3]; for (int n = 0; n < 3; n++) D[n] = (d >> (8 * n) & 255) / 255.f; if (b.blend) { const float K = b.c == 0 ? std::min(1.f, o[3] * 255 / 128) : b.c == 2 ? std::min(1.f, b.fix / 128.f) : 1; for (int n = 0; n < 3; n++) { auto pick = [&](int a) { return a == 0 ? o[n] : a == 1 ? D[n] : 0.f; }; r[n] = (pick(b.a) - pick(b.b)) * K + pick(b.d); } } else for (int n = 0; n < 3; n++) r[n] = o[n];
            u32 q = b.alpha ? (u32)al << 24 : d & 0xFF000000; for (int n = 0; n < 3; n++) q |= (u32)(std::clamp(r[n], 0.f, 1.f) * 255 + .5f) << (8 * n); d = q;
        }
    }
};
