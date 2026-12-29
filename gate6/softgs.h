/* The PS2's graphics chip in software: the emulator Play! keeps the memory, image transfers and colour tables (CGSHandler), this draws into that memory.
 * Written from the known behaviour of the chip: pixel centres at whole numbers, top-left rule, 12.4 coordinates. Left out: anti-aliasing (AA1), small textures (mip maps), dithering */
#pragma once
#include "gs/GSHandler.h"
#include "gs/GsPixelFormats.h"
#include <map>
#include <cmath>
#include <cstring>
#include <algorithm>
class CGSH_Soft : public CGSHandler
{
public:
    bool on = true; FILE* log = nullptr; struct Fb { u64 draws = 0, pixels = 0; }; std::map<u32, Fb> used; u64 tris = 0, pixels = 0;      /* used: frame registers (address, width, format) with their draws */
    FILE* geo = nullptr;      /* every triangle: 6 numbers in 1/16 points, texture place, frame buffer */
    bool trace = false; u64 tk[7] = {}, tp = 0; long tn = 0; void trace_end(void) { if (trace && tn) printf("  frame %03llx mask %08llx z %03llx%s test %05llx blend %llx tex %05llx psm %02llx prim %03llx: %ld primitives, %llu pixels\n", (unsigned long long)tk[0] & 0x1FF, (unsigned long long)tk[0] >> 32, (unsigned long long)tk[1] & 0x1FF, tk[1] >> 32 & 1 ? " kept" : "", (unsigned long long)tk[2], (unsigned long long)tk[3], (unsigned long long)tk[4] & 0x3FFF, (unsigned long long)tk[4] >> 20 & 63, (unsigned long long)tk[5], tn, (unsigned long long)(pixels - tp)); tn = 0; }
    u64 reg(int r) const { return m_nReg[r]; }
    u32 pixel(u32 bp, u32 bw, u32 psm, u32 x, u32 y) { return get(bp, bw, psm, x, y); }
    void copy_out(u32 frame, int w, int h, std::vector<u8>& o) { const u32 bp = (frame & 0x1FF) * 8192, bw = frame >> 16 & 63, psm = frame >> 24 & 63; o.resize(w * h * 3); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const u32 c = rgba(psm, get(bp, bw, psm, x, y)); memcpy(&o[3 * (y * w + x)], &c, 3); } }
protected:
    void InitializeImpl() override {} void ReleaseImpl() override {} void ProcessHostToLocalTransfer() override {} void ProcessLocalToHostTransfer() override {} void ProcessClutTransfer(uint32, uint32) override {}
    void ProcessLocalToLocalTransfer() override
    {
        const u64 b = m_nReg[GS_REG_BITBLTBUF], p = m_nReg[GS_REG_TRXPOS], r = m_nReg[GS_REG_TRXREG]; const u32 sb = (b & 0x3FFF) * 256, sw = b >> 16 & 63, sp = b >> 24 & 63, db = (b >> 32 & 0x3FFF) * 256, dw = b >> 48 & 63, dp = b >> 56 & 63, sx = p & 0x7FF, sy = p >> 16 & 0x7FF, dx = p >> 32 & 0x7FF, dy = p >> 48 & 0x7FF, w = r & 0xFFF, h = r >> 32 & 0xFFF;
        std::vector<u32> t(w * h); for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) t[y * w + x] = get(sb, sw, sp, (sx + x) & 2047, (sy + y) & 2047); for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) put(db, dw, dp, (dx + x) & 2047, (dy + y) & 2047, t[y * w + x]);
    }
    void TransferWrite(const uint8* d, uint32 n) override { if (log) { fputc(0xFF, log); fwrite(&n, 4, 1, log); fwrite(d, 1, n, log); } CGSHandler::TransferWrite(d, n); }
    void WriteRegisterImpl(uint8 r, uint64 v) override
    {
        if (log && r != GS_REG_HWREG) { fputc(r & 0x7F, log); fwrite(&v, 8, 1, log); }
        CGSHandler::WriteRegisterImpl(r, v); r &= 0x7F; if (!on) { if (r == GS_REG_PRIM) nv = 0; return; }
        switch (r)
        {
        case GS_REG_PRIM: nv = 0; break;
        case GS_REG_RGBAQ: { cur.c = (u32)v; const u32 q = v >> 32; memcpy(&cur.q, &q, 4); } break;
        case GS_REG_ST: { const u32 s = (u32)v, t = v >> 32; memcpy(&cur.s, &s, 4); memcpy(&cur.t, &t, 4); } break;
        case GS_REG_UV: cur.u = v & 0x3FFF; cur.v = v >> 16 & 0x3FFF; break;
        case GS_REG_FOG: cur.f = v >> 56; break;
        case GS_REG_XYZF2: case GS_REG_XYZF3: cur.f = v >> 56; vertex(v & 0xFFFF, v >> 16 & 0xFFFF, v >> 32 & 0xFFFFFF, r == GS_REG_XYZF2); break;
        case GS_REG_XYZ2: case GS_REG_XYZ3: vertex(v & 0xFFFF, v >> 16 & 0xFFFF, v >> 32, r == GS_REG_XYZ2); break;
        }
    }
private:
    struct V { int x, y; u32 z, c; float s, t, q; int u, v, f; } cur = {}, q[3]; int nv = 0;
    template <typename S> typename S::Unit* at(u32 bp, u32 bw, u32 x, u32 y) { CGsPixelFormats::CPixelIndexor<S> i(m_pRAM, bp, bw); return i.GetPixelAddress(x, y); }
    static u32 nib(u32 x) { return x; }
    u32 t4(u32 bp, u32 bw, u32 x, u32 y) { CGsPixelFormats::CPixelIndexorPSMT4 i(m_pRAM, bp, bw); return i.GetPixel(x, y); }
    u32 get(u32 bp, u32 bw, u32 psm, u32 x, u32 y)
    {
        using F = CGsPixelFormats; switch (psm) { case PSMCT32: return *at<F::STORAGEPSMCT32>(bp, bw, x, y); case PSMCT24: return *at<F::STORAGEPSMCT32>(bp, bw, x, y) & 0xFFFFFF; case PSMCT16: return *at<F::STORAGEPSMCT16>(bp, bw, x, y); case PSMCT16S: return *at<F::STORAGEPSMCT16S>(bp, bw, x, y);
            case PSMT8: return *at<F::STORAGEPSMT8>(bp, bw, x, y); case PSMT4: return t4(bp, bw, x, y); case PSMT8H: return *at<F::STORAGEPSMCT32>(bp, bw, x, y) >> 24; case PSMT4HL: return *at<F::STORAGEPSMCT32>(bp, bw, x, y) >> 24 & 15; case PSMT4HH: return *at<F::STORAGEPSMCT32>(bp, bw, x, y) >> 28;
            case PSMZ32: return *at<F::STORAGEPSMZ32>(bp, bw, x, y); case PSMZ24: return *at<F::STORAGEPSMZ32>(bp, bw, x, y) & 0xFFFFFF; case PSMZ16: return *at<F::STORAGEPSMZ16>(bp, bw, x, y); case PSMZ16S: return *at<F::STORAGEPSMZ16S>(bp, bw, x, y); } bad(psm); return 0;
    }
    void put(u32 bp, u32 bw, u32 psm, u32 x, u32 y, u32 v)
    {
        using F = CGsPixelFormats; auto m = [&](u32* p, u32 mask, int sh) { *p = (*p & ~mask) | (v << sh & mask); };
        switch (psm) { case PSMCT32: *at<F::STORAGEPSMCT32>(bp, bw, x, y) = v; return; case PSMCT24: m(at<F::STORAGEPSMCT32>(bp, bw, x, y), 0xFFFFFF, 0); return; case PSMCT16: *at<F::STORAGEPSMCT16>(bp, bw, x, y) = v; return; case PSMCT16S: *at<F::STORAGEPSMCT16S>(bp, bw, x, y) = v; return;
            case PSMT8: *at<F::STORAGEPSMT8>(bp, bw, x, y) = v; return; case PSMT4: { CGsPixelFormats::CPixelIndexorPSMT4 i(m_pRAM, bp, bw); i.SetPixel(x, y, v); return; } case PSMT8H: m(at<F::STORAGEPSMCT32>(bp, bw, x, y), 0xFF000000, 24); return; case PSMT4HL: m(at<F::STORAGEPSMCT32>(bp, bw, x, y), 0x0F000000, 24); return; case PSMT4HH: m(at<F::STORAGEPSMCT32>(bp, bw, x, y), 0xF0000000, 28); return;
            case PSMZ32: *at<F::STORAGEPSMZ32>(bp, bw, x, y) = v; return; case PSMZ24: m(at<F::STORAGEPSMZ32>(bp, bw, x, y), 0xFFFFFF, 0); return; case PSMZ16: *at<F::STORAGEPSMZ16>(bp, bw, x, y) = v; return; case PSMZ16S: *at<F::STORAGEPSMZ16S>(bp, bw, x, y) = v; return; } bad(psm);
    }
    void bad(u32 psm) { static std::map<u32, int> n; if (!n[psm]++) printf("softgs: pixel format %x is not known\n", psm); }
    static u32 rgba(u32 psm, u32 p) { if (psm == PSMCT16 || psm == PSMCT16S) return (p & 31) << 3 | (p >> 5 & 31) << 11 | (p >> 10 & 31) << 19 | (p >> 15 & 1) << 31; return p; }
    u32 texa(u32 psm, u32 p) const      /* pixels without 8 bits of alpha get it from TEXA */
    {
        const u64 a = m_nReg[GS_REG_TEXA]; const u32 ta0 = a & 255, aem = a >> 15 & 1, ta1 = a >> 32 & 255; if (psm == PSMCT24) return (p & 0xFFFFFF) | (aem && !(p & 0xFFFFFF) ? 0 : ta0 << 24);
        if (psm == PSMCT16 || psm == PSMCT16S) { const u32 c = rgba(psm, p) & 0xFFFFFF; return c | (p & 0x8000 ? ta1 : aem && !(p & 0x7FFF) ? 0 : ta0) << 24; } return p;
    }
    void vertex(int x, int y, u32 z, bool draw)
    {
        cur.x = x; cur.y = y; cur.z = z; const int type = m_nReg[GS_REG_PRIM] & 7; static const int need[8] = {1, 2, 2, 3, 3, 3, 2, 0}; const int n = need[type]; if (!n) return;
        if (nv == n) { if (type == 5) q[1] = q[2]; else for (int i = 0; i + 1 < n; i++) q[i] = q[i + 1]; nv = n - 1; } q[nv++] = cur; if (nv < n) return;
        if (draw) { if (type >= 3 && type <= 5) triangle(q[0], q[1], q[2]); else if (type == 6) sprite(q[0], q[1]); else if (type == 0) { V b = q[0]; b.x += 16; b.y += 16; sprite(q[0], b); } else line(q[0], q[1]); }
        if (type == 0 || type == 1 || type == 3 || type == 6) nv = 0;
    }
    /* everything about the current draw, worked out once per primitive */
    struct D { int ctx; u32 prim; u32 fbp, fbw, fpsm, fmsk, zbp, zpsm, zmsk; int sx0, sx1, sy0, sy1, ox, oy; u64 test, alpha, tex0, clamp; bool tme, fge, abe, fst, iip, linear; int tw, th; Fb* fb; } d;
    std::array<uint32, 256> clut; u64 clut_for = ~0ull;
    void setup(void)
    {
        const u32 pr = m_nReg[GS_REG_PRIM], md = m_nReg[GS_REG_PRMODECONT] & 1 ? pr : (pr & 7) | (m_nReg[GS_REG_PRMODE] & 0x7F8); d.prim = md; d.ctx = md >> 9 & 1; const int c = d.ctx; d.iip = md >> 3 & 1; d.tme = md >> 4 & 1; d.fge = md >> 5 & 1; d.abe = md >> 6 & 1; d.fst = md >> 8 & 1;
        const u64 f = m_nReg[GS_REG_FRAME_1 + c], z = m_nReg[GS_REG_ZBUF_1 + c], s = m_nReg[GS_REG_SCISSOR_1 + c], o = m_nReg[GS_REG_XYOFFSET_1 + c]; d.fbp = (f & 0x1FF) * 8192; d.fbw = f >> 16 & 63; d.fpsm = f >> 24 & 63; d.fmsk = f >> 32; d.zbp = (z & 0x1FF) * 8192; d.zpsm = 0x30 | (z >> 24 & 15); d.zmsk = z >> 32 & 1;
        d.sx0 = s & 0x7FF; d.sx1 = s >> 16 & 0x7FF; d.sy0 = s >> 32 & 0x7FF; d.sy1 = s >> 48 & 0x7FF; d.ox = o & 0xFFFF; d.oy = o >> 32 & 0xFFFF; d.test = m_nReg[GS_REG_TEST_1 + c]; d.alpha = m_nReg[GS_REG_ALPHA_1 + c]; d.tex0 = m_nReg[GS_REG_TEX0_1 + c]; d.clamp = m_nReg[GS_REG_CLAMP_1 + c]; d.linear = m_nReg[GS_REG_TEX1_1 + c] >> 5 & 1;
        d.tw = d.tex0 >> 26 & 15; d.th = d.tex0 >> 30 & 15; if (d.tme) { const u32 psm = d.tex0 >> 20 & 63; if (psm == PSMT8 || psm == PSMT4 || psm == PSMT8H || psm == PSMT4HL || psm == PSMT4HH) MakeLinearCLUT(make_convertible<TEX0>(d.tex0), clut); }
        d.fb = &used[(u32)f & 0x3F3F01FF]; d.fb->draws++; tris++;
        if (trace) { const u64 k[7] = {f, z & 0x1FFFFFFFF, d.test, d.abe ? d.alpha : 0, d.tme ? d.tex0 & 0x1FFFFFFFFull : 0, pr, 0}; if (memcmp(k, tk, 56)) { trace_end(); memcpy(tk, k, 56); tn = 0; tp = pixels; } tn++; }
    }
    static int wrap(int m, int v, int lo, int hi, int size) { switch (m) { case 0: return v & (size - 1); case 1: return std::clamp(v, 0, size - 1); case 2: return std::clamp(v, lo, hi); default: return (v & lo) | hi; } }
    std::vector<u8> before; bool still = false;      /* BEFORE=1: a rectangle that is drawn from its own place reads what was there before it began, not the points it has just written */
    u32 texel(int u, int v)
    {
        const u64 c = d.clamp; u = wrap(c & 3, u, c >> 4 & 0x3FF, c >> 14 & 0x3FF, 1 << d.tw); v = wrap(c >> 2 & 3, v, c >> 24 & 0x3FF, c >> 34 & 0x3FF, 1 << d.th); const u32 psm = d.tex0 >> 20 & 63, p = still ? *(const u32*)(before.data() + ((const u8*)at<CGsPixelFormats::STORAGEPSMCT32>((d.tex0 & 0x3FFF) * 256, d.tex0 >> 14 & 63, u, v) - (const u8*)m_pRAM)) & (psm == PSMCT24 ? 0xFFFFFF : ~0u) : get((d.tex0 & 0x3FFF) * 256, d.tex0 >> 14 & 63, psm, u, v);
        switch (psm) { case PSMT8: case PSMT8H: return clut[p]; case PSMT4: case PSMT4HL: case PSMT4HH: return clut[p]; default: return texa(psm, p); }
    }
    u32 sample(float u, float v)
    {
        if (!(std::fabs(u) < 1e6f && std::fabs(v) < 1e6f)) return 0; if (!d.linear) return texel((int)std::floor(u), (int)std::floor(v)); u -= .5f; v -= .5f; const int x = (int)std::floor(u), y = (int)std::floor(v), fx = (int)((u - x) * 16), fy = (int)((v - y) * 16); const u32 a = texel(x, y), b = texel(x + 1, y), c = texel(x, y + 1), e = texel(x + 1, y + 1); u32 r = 0;
        for (int k = 0; k < 32; k += 8) { const int t = (a >> k & 255) * (16 - fx) + (b >> k & 255) * fx, w = (c >> k & 255) * (16 - fx) + (e >> k & 255) * fx; r |= (u32)((t * (16 - fy) + w * fy) >> 8) << k; } return r;
    }
    void plot(int x, int y, u32 z, const int* cf, float s, float t, float qq, int fog)
    {
        if (static const bool none = getenv("NOGLOW"); none && d.abe && d.fbp == 0xD8 * 8192 && (d.tex0 & 0x3FFF) == 0x2800 && (d.alpha & 0xFF) == 0x68) return;      /* NOGLOW=1: the picture before the glow is added */
        const u64 T = d.test; int c[4] = {cf[0], cf[1], cf[2], cf[3]};
        static int px = -2, py; if (px == -2) { px = -1; if (const char* e = getenv("PIXEL")) sscanf(e, "%d %d", &px, &py); } const bool look = trace && x == px && y == py; const u32 z0 = z;      /* PIXEL="x y" with TRACE: everything that lands on one point */
        struct End { bool on; CGSH_Soft* g; int x, y; u32 z; const int* c; ~End() { if (on) printf("PIXEL frame %x tex %x blend %x test %x: z %x, colour %d %d %d %d, depth now %x, picture now %08x\n", g->d.fbp >> 8, (u32)g->d.tex0 & 0x3FFF, g->d.abe ? (u32)g->d.alpha & 0xFF : 0, (u32)g->d.test, z, c[0], c[1], c[2], c[3], g->get(g->d.zbp, g->d.fbw, g->d.zpsm, x, y), g->get(g->d.fbp, g->d.fbw, g->d.fpsm, x, y)); } } end{look, this, x, y, z0, c};
        if (d.tme) {
            float u, v; if (d.fst) { u = s / 16; v = t / 16; } else { u = s / qq * (1 << d.tw); v = t / qq * (1 << d.th); } const u32 p = sample(u, v); const int tc = d.tex0 >> 34 & 1, fn = d.tex0 >> 35 & 3; const int at = p >> 24, af = cf[3];
            for (int k = 0; k < 3; k++) { const int tx = p >> (8 * k) & 255; c[k] = fn == 1 ? tx : fn == 0 ? tx * cf[k] >> 7 : (tx * cf[k] >> 7) + af; if (c[k] > 255) c[k] = 255; } c[3] = fn == 1 ? (tc ? at : af) : fn == 0 ? (tc ? at * af >> 7 : af) : fn == 2 ? (tc ? at + af : af) : (tc ? at : af); if (c[3] > 255) c[3] = 255;
        }
        if (trace && d.tme) { static const u32 want = getenv("TEXAT") ? strtoul(getenv("TEXAT"), 0, 16) : ~0u; static long k = 0; if ((d.tex0 & 0x3FFF) == want && k++ % 5000 == 0) printf("TEXAT %d %d: corner colour %d %d %d %d, after the texture %d %d %d %d, uv %.1f %.1f, fog %d\n", x, y, cf[0], cf[1], cf[2], cf[3], c[0], c[1], c[2], c[3], s / qq * (1 << d.tw), t / qq * (1 << d.th), fog); }
        if (d.fge) { const u32 fc = m_nReg[GS_REG_FOGCOL]; for (int k = 0; k < 3; k++) c[k] = (fog * c[k] + (255 - fog) * (int)(fc >> (8 * k) & 255)) >> 8; }
        bool wf = true, wz = !d.zmsk, wa = true;
        if (T & 1) { const int m = T >> 1 & 7, ref = T >> 4 & 255, a = c[3]; const bool ok = m == 0 ? false : m == 1 ? true : m == 2 ? a < ref : m == 3 ? a <= ref : m == 4 ? a == ref : m == 5 ? a >= ref : m == 6 ? a > ref : a != ref; if (!ok) switch (T >> 12 & 3) { case 0: return; case 1: wz = false; break; case 2: wf = false; break; case 3: wz = false; wa = false; break; } }
        const u32 od = rgba(d.fpsm, get(d.fbp, d.fbw, d.fpsm, x, y)); if (T >> 14 & 1) { const u32 da = d.fpsm == PSMCT24 ? 1 : od >> 31; if (da != (T >> 15 & 1)) return; }
        if (T >> 16 & 1) { const int m = T >> 17 & 3; if (m == 0) return; if (d.zpsm != 0x30) { const u32 mx = d.zpsm == 0x31 ? 0xFFFFFF : 0xFFFF; if (z > mx) z = mx; } if (m > 1) { const u32 oz = get(d.zbp, d.fbw, d.zpsm, x, y); if (m == 2 ? z < oz : z <= oz) return; } }
        if (d.abe && !(m_nReg[GS_REG_PABE] & 1 && c[3] < 128)) {
            const u64 A = d.alpha; const int a = A & 3, b = A >> 2 & 3, cc = A >> 4 & 3, dd = A >> 6 & 3, fix = A >> 32 & 255, da = d.fpsm == PSMCT24 ? 128 : od >> 24, k = cc == 0 ? c[3] : cc == 1 ? da : fix;
            for (int i = 0; i < 3; i++) { const int cs = c[i], cd = od >> (8 * i) & 255; auto pick = [&](int s) { return s == 0 ? cs : s == 1 ? cd : 0; }; int r = ((pick(a) - pick(b)) * k >> 7) + pick(dd); c[i] = m_nReg[GS_REG_COLCLAMP] & 1 ? std::clamp(r, 0, 255) : r & 255; }
        }
        if (wf) {
            u32 v = c[0] | c[1] << 8 | c[2] << 16 | (u32)c[3] << 24; if (m_nReg[GS_REG_FBA_1 + d.ctx] & 1) v |= 0x80000000u; u32 msk = d.fmsk; if (!wa) msk |= 0xFF000000u; v = (v & ~msk) | (od & msk);
            if (d.fpsm == PSMCT16 || d.fpsm == PSMCT16S) v = (v >> 3 & 31) | (v >> 11 & 31) << 5 | (v >> 19 & 31) << 10 | (v >> 31) << 15; put(d.fbp, d.fbw, d.fpsm, x, y, v); d.fb->pixels++; pixels++;
        }
        if (wz) put(d.zbp, d.fbw, d.zpsm, x, y, z);
    }
    void triangle(const V& a, const V& b, const V& c)
    {
        if (geo) { const int g[8] = {a.x, a.y, b.x, b.y, c.x, c.y, (int)(m_nReg[6] & 0x3FFF), (int)(m_nReg[0x4C] & 0x1FF)}; fwrite(g, 4, 8, geo); }
        setup(); const V* p[3] = {&a, &b, &c}; int X[3], Y[3]; for (int i = 0; i < 3; i++) { X[i] = p[i]->x - d.ox; Y[i] = p[i]->y - d.oy; } int64_t ar = (int64_t)(X[1] - X[0]) * (Y[2] - Y[0]) - (int64_t)(X[2] - X[0]) * (Y[1] - Y[0]); if (!ar) return; if (ar < 0) { std::swap(p[1], p[2]); std::swap(X[1], X[2]); std::swap(Y[1], Y[2]); ar = -ar; }
        const int x0 = std::max((std::min({X[0], X[1], X[2]}) + 15) >> 4, d.sx0), x1 = std::min(std::max({X[0], X[1], X[2]}) >> 4, d.sx1), y0 = std::max((std::min({Y[0], Y[1], Y[2]}) + 15) >> 4, d.sy0), y1 = std::min(std::max({Y[0], Y[1], Y[2]}) >> 4, d.sy1); if (x0 > x1 || y0 > y1) return;
        int64_t E[3], ex[3], ey[3]; for (int i = 0; i < 3; i++) { const int j = (i + 1) % 3, k = (i + 2) % 3; const int dx = X[k] - X[j], dy = Y[k] - Y[j]; ex[i] = -(int64_t)dy * 16; ey[i] = (int64_t)dx * 16; const bool tl = dy < 0 || (dy == 0 && dx > 0); E[i] = (int64_t)dx * (y0 * 16 - Y[j]) - (int64_t)dy * (x0 * 16 - X[j]) + (tl ? 0 : -1); }
        const double in = 1.0 / ar; const V& last = c; for (int y = y0; y <= y1; y++) { int64_t w[3] = {E[0], E[1], E[2]}; for (int x = x0; x <= x1; x++, w[0] += ex[0], w[1] += ex[1], w[2] += ex[2]) {
            if ((w[0] | w[1] | w[2]) < 0) continue; const double A = w[0] * in, B = w[1] * in, G = 1 - A - B; const double z = p[0]->z * A + p[1]->z * B + p[2]->z * G; double CA = A, CB = B, CG = G; if (static const bool deep = getenv("DEEPCOLOUR"); deep && !d.fst) { CA *= p[0]->q; CB *= p[1]->q; CG *= p[2]->q; const double n = CA + CB + CG; CA /= n; CB /= n; CG /= n; }      /* DEEPCOLOUR=1: colours in correct perspective, as the 3DS chip mixes them; the PS2 mixes them straight across the screen */
            int col[4]; for (int k = 0; k < 4; k++) col[k] = d.iip ? std::clamp((int)((p[0]->c >> 8 * k & 255) * CA + (p[1]->c >> 8 * k & 255) * CB + (p[2]->c >> 8 * k & 255) * CG + 1e-6), 0, 255) : last.c >> 8 * k & 255;
            float s, t, qq = 1; if (d.fst) { s = p[0]->u * A + p[1]->u * B + p[2]->u * G; t = p[0]->v * A + p[1]->v * B + p[2]->v * G; } else { s = p[0]->s * A + p[1]->s * B + p[2]->s * G; t = p[0]->t * A + p[1]->t * B + p[2]->t * G; qq = p[0]->q * A + p[1]->q * B + p[2]->q * G; }
            plot(x, y, z <= 0 ? 0 : z >= 4294967295.0 ? 0xFFFFFFFFu : (u32)z, col, s, t, qq, (int)(p[0]->f * A + p[1]->f * B + p[2]->f * G)); } for (int i = 0; i < 3; i++) E[i] += ey[i]; }
    }
    void sprite(const V& a, const V& b)
    {
        setup(); static const bool want = getenv("BEFORE"); struct Off { bool& s; ~Off() { s = false; } } off{still}; if (const u32 ps = d.tex0 >> 20 & 63; want && d.tme && (d.tex0 & 0x3FFF) * 256 == d.fbp && (ps == PSMCT32 || ps == PSMCT24)) { before.assign((const u8*)m_pRAM, (const u8*)m_pRAM + 4 * 1024 * 1024); still = true; } int X0 = a.x - d.ox, X1 = b.x - d.ox, Y0 = a.y - d.oy, Y1 = b.y - d.oy; float s0, t0, s1, t1; if (d.fst) { s0 = a.u; t0 = a.v; s1 = b.u; t1 = b.v; } else { s0 = a.s / a.q; t0 = a.t / a.q; s1 = b.s / b.q; t1 = b.t / b.q; } if (X0 > X1) { std::swap(X0, X1); std::swap(s0, s1); } if (Y0 > Y1) { std::swap(Y0, Y1); std::swap(t0, t1); } if (X0 == X1 || Y0 == Y1) return; if (static const bool say = getenv("SPRITES"); say && trace && (d.fbp == 0x140 * 8192 || (d.tex0 & 0x3FFF) == 0x2800)) printf("SPRITE frame %x tex %x blend %x: x %.2f..%.2f y %.2f..%.2f u %.3f..%.3f v %.3f..%.3f linear %d clamp %llx colour %08x scissor %d %d %d %d tw %d th %d\n", d.fbp >> 13, (u32)d.tex0 & 0x3FFF, d.abe ? (u32)d.alpha & 0xFF : 0, X0 / 16., X1 / 16., Y0 / 16., Y1 / 16., d.fst ? s0 / 16 : s0 * (1 << d.tw), d.fst ? s1 / 16 : s1 * (1 << d.tw), d.fst ? t0 / 16 : t0 * (1 << d.th), d.fst ? t1 / 16 : t1 * (1 << d.th), d.linear, (unsigned long long)d.clamp, b.c, d.sx0, d.sx1, d.sy0, d.sy1, d.tw, d.th);
        const int x0 = std::max((X0 + 15) >> 4, d.sx0), x1 = std::min((X1 + 15) >> 4, d.sx1 + 1), y0 = std::max((Y0 + 15) >> 4, d.sy0), y1 = std::min((Y1 + 15) >> 4, d.sy1 + 1); int col[4]; for (int k = 0; k < 4; k++) col[k] = b.c >> 8 * k & 255;
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) plot(x, y, b.z, col, s0 + (s1 - s0) * (x * 16 - X0) / (X1 - X0), t0 + (t1 - t0) * (y * 16 - Y0) / (Y1 - Y0), 1, b.f);
    }
    void line(const V& a, const V& b) { setup(); const int X0 = a.x - d.ox, Y0 = a.y - d.oy, X1 = b.x - d.ox, Y1 = b.y - d.oy, n = std::max({std::abs(X1 - X0), std::abs(Y1 - Y0), 16}) >> 4; for (int i = 0; i < n; i++) { const float k = (float)i / n; const int x = (int)(X0 + (X1 - X0) * k) >> 4, y = (int)(Y0 + (Y1 - Y0) * k) >> 4; if (x < d.sx0 || x > d.sx1 || y < d.sy0 || y > d.sy1) continue; int col[4]; for (int j = 0; j < 4; j++) col[j] = (int)((a.c >> 8 * j & 255) * (1 - k) + (b.c >> 8 * j & 255) * k); plot(x, y, (u32)(a.z * (1.0 - k) + b.z * (double)k), col, a.u * (1 - k) + b.u * k, a.v * (1 - k) + b.v * k, 1, b.f); } }
};
