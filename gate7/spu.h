/* The PS2's sound chip in software: 2 x 24 voices, envelopes, echo, a stream of plain samples. 48000 samples a second.
 * Two of these run: one without sound beside the game (it answers the sound program's questions, so the game goes the same way on the PC and on the 3DS), one that makes the sound, on another core, a little later. Both get the same orders (Order) */
#pragma once
#include "r3.h"
#include <stdlib.h>
#include <algorithm>
enum { SPU_RATE = 48000, SPU_CYCLES = 6144 };      /* cycles of the PS2's main processor for one sample */
#ifdef __3DS__
extern "C" u64 svcGetSystemTick(void); extern u64 spu_t[4]; extern u32 spu_k[2]; static inline u64 spu_clock(void) { return svcGetSystemTick(); }      /* ticks: voices, echo and mixing, orders; blocks, voices */
#else
extern u64 spu_t[4]; extern u32 spu_k[2]; static inline u64 spu_clock(void) { return 0; }
#endif
struct Order { u32 time; u8 kind; u8 core; u16 entry; u32 value; u8* data; };      /* kind: 0 a value, 1 a switch, 2 an address, 3 an attribute, 4 samples into the chip's memory (data, value = place, size in the first 4 bytes), 5 the echo (entry = mode, data = nothing; value = delay | feedback << 16), 6 a piece of the stream (data: 1024 bytes x value) */
struct Spu
{
    struct Voice { u32 at = 0, start = 0, loop = 0, pos = 0, next = 0; s32 h1 = 0, h2 = 0; s16 buf[31] = {}; u8 phase = 0, flags = 0; bool own_loop = false, fresh = false, on_lr = false; s32 env = 0, count = 0, volL = 0, volR = 0; u16 reg[8] = {}, pitch = 0; };      /* phase: 0 off 1 attack 2 decay 3 sustain 4 release */
    struct Echo { int mode = 0; u32 size = 0, at = 0; s16* mem = nullptr; s32 r[32]; s16 volL = 0, volR = 0; s32 inL = 0, inR = 0, outL = 0, outR = 0; u32 calm = 0; bool on = false; };
    struct Core { u16 reg[32] = {}; u32 vmixl = 0, vmixr = 0, vmixel = 0, vmixer = 0, noise = 0, pmon = 0; } core[2]; Voice v[48]; Echo echo[2]; u8* ram = nullptr; u8* flag = nullptr; const bool sound; const u16 (*table)[34] = nullptr; u32 noise_seed = 1, noise_count = 0, noise_clock = 0; u32 time = 0; bool odd = false;
    s16* stream = nullptr; u32 stream_n = 0, stream_at = 0; s16* stream2 = nullptr; u32 stream2_n = 0; u32 active = 0; bool wide = false; s32 end[512];      /* end: the finished sound; wide: not cut off at 16 bits (the loudspeaker's side turns it down instead, stretch.h) */
    Spu(bool s) : sound(s) {}
    #ifdef __3DS__
    static inline s32 clip(s32 x) { asm("ssat %0, #16, %1" : "=r"(x) : "r"(x)); return x; }
    static inline s32 four(const s16* q, const s16* g) { u32 a, b, c, d; memcpy(&a, q, 4); memcpy(&b, q + 2, 4); memcpy(&c, g, 4); memcpy(&d, g + 2, 4); s32 x; asm("smuad %0, %1, %2" : "=r"(x) : "r"(a), "r"(c)); asm("smlad %0, %1, %2, %3" : "=r"(x) : "r"(b), "r"(d), "r"(x)); return x >> 15; }
#else
    static inline s32 clip(s32 x) { return x > 32767 ? 32767 : x < -32768 ? -32768 : x; }
    static inline s32 four(const s16* q, const s16* g) { return (q[0] * g[0] + q[1] * g[1] + q[2] * g[2] + q[3] * g[3]) >> 15; }
#endif
    u8 flags(u32 at) const { return sound ? ram[(at & 0x1FFFF0) + 1] : flag[(at & 0x1FFFFF) >> 4]; }
    /* ---- one block of 28 samples */
    void block(Voice& o)
    {
        const u32 at = o.at & 0x1FFFF0; o.flags = flags(at); if (o.flags & 4 && !o.own_loop) o.loop = at; if (!sound) return;
        const u8* b = ram + at; static const s16 F[16][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}}; const int s = std::min(b[0] & 15, 12), f = b[0] >> 4; const s32 f0 = F[f][0], f1 = F[f][1]; s32 h1 = o.h1, h2 = o.h2; o.buf[0] = o.buf[28]; o.buf[1] = o.buf[29]; o.buf[2] = o.buf[30]; s16* q = o.buf + 3;
        for (int i = 0; i < 14; i++) { const s32 x = (s8)b[2 + i]; s32 a = clip(((s32)((u32)x << 28) >> 16 >> s) + ((h1 * f0 + h2 * f1 + 32) >> 6)); *q++ = a; h2 = clip((((x & ~15) << 8) >> s) + ((a * f0 + h1 * f1 + 32) >> 6)); *q++ = h2; h1 = h2; h2 = a; } o.h1 = h1; o.h2 = h2;
    }
    void next_block(Voice& o) { if (o.flags & 1) { o.at = o.loop; if (!(o.flags & 2)) { o.phase = 0; o.env = 0; return; } } else o.at = (o.at + 16) & 0x1FFFFF; block(o); }
    /* ---- the envelope: a step every so many samples */
    void rate(const Voice& o, bool& exp, bool& down, int& shift, int& step) const
    {
        const u32 a = o.reg[3], b = o.reg[4]; switch (o.phase) { case 1: exp = a >> 15; down = false; shift = a >> 10 & 31; step = 7 - (a >> 8 & 3); break; case 2: exp = true; down = true; shift = a >> 4 & 15; step = -8; break; case 3: exp = b >> 15; down = b >> 14 & 1; shift = b >> 8 & 31; step = down ? -8 + (int)(b >> 6 & 3) : 7 - (int)(b >> 6 & 3); break; default: exp = b >> 5 & 1; down = true; shift = b & 31; step = -8; }
    }
    void envelope(Voice& o, u32 n)      /* n samples further */
    {
        while (n && o.phase) {
            bool exp, down; int shift, step; rate(o, exp, down, shift, step); s32 cycles = 1 << std::max(0, shift - 11); s32 st = step * (1 << std::max(0, 11 - shift)); if (exp && !down && o.env > 0x6000) cycles *= 4; if (exp && down) st = (st * o.env) >> 15; if ((o.phase == 3 && shift == 31 && !(o.reg[4] >> 6 & 3 && 0)) || (o.phase == 4 && shift == 31)) return;
            const u32 left = o.count < cycles ? cycles - o.count : 1; if (n < left) { o.count += n; return; } n -= left; o.count = 0; o.env += st; if (o.env < 0) o.env = 0; if (o.env > 0x7FFF) o.env = 0x7FFF;
            if (o.phase == 1 && o.env >= 0x7FFF) o.phase = 2; else if (o.phase == 2 && o.env <= (s32)std::min(0x7FFFu, ((o.reg[3] & 15) + 1) * 0x800u)) o.phase = 3; else if (o.phase == 4 && !o.env) o.phase = 0;
        }
    }
    static s32 vol(u16 x) { return x & 0x8000 ? ((x & 0x2000) ? 0 : 0x7FFF) : (s16)(x << 1); }      /* moving volumes: at once where they lead to */
    void key_on(int i) { Voice& o = v[i]; o.at = o.start; if (!o.own_loop) o.loop = o.start; o.phase = 1; o.env = 0; o.count = 0; o.pos = 0; o.h1 = o.h2 = 0; memset(o.buf, 0, sizeof(o.buf)); block(o); }
    /* ---- orders */
    void order(const Order& a)
    {
        if (!sound) { if (a.kind == 0 || a.kind == 2) { if ((a.entry >> 1 & 31) < 24) look((a.entry >> 1 & 31) + 24 * (a.entry & 1)); } else if (a.kind == 1) { for (int i = 0; i < 24; i++) if (a.value >> i & 1) look(i + 24 * (a.entry & 1)); } else if (a.kind == 4) look_all(); }
        if (a.kind == 0) { const int c = a.entry & 1, i = (a.entry >> 1 & 31) + 24 * c, p = a.entry >> 8; if (p < 8) { if ((a.entry >> 1 & 31) < 24) { Voice& o = v[i]; o.reg[p] = a.value; if (p < 2) o.volL = vol(o.reg[0]), o.volR = vol(o.reg[1]); if (p == 2) o.pitch = std::min<u32>(a.value & 0xFFFF, 0x3FFF); if (p == 5) o.env = a.value & 0x7FFF; } } else if (p < 32) core[c].reg[p] = a.value; }
        else if (a.kind == 1) { const int c = a.entry & 1; Core& k = core[c]; const u32 m = a.value & 0xFFFFFF; switch (a.entry >> 8) { case 0x13: k.pmon = m; break; case 0x14: k.noise = m; break; case 0x15: for (int i = 0; i < 24; i++) if (m >> i & 1) key_on(i + 24 * c); break; case 0x16: for (int i = 0; i < 24; i++) if (m >> i & 1 && v[i + 24 * c].phase) v[i + 24 * c].phase = 4, v[i + 24 * c].count = 0; break; case 0x18: k.vmixl = m; break; case 0x19: k.vmixel = m; break; case 0x1A: k.vmixr = m; break; case 0x1B: k.vmixer = m; break; } }
        else if (a.kind == 2) { const int c = a.entry & 1, i = (a.entry >> 1 & 31) + 24 * c; const u32 x = a.value & 0x1FFFFE; if ((a.entry >> 1 & 31) < 24) switch (a.entry >> 8 & 0xFF) { case 0x20: v[i].start = x & ~15u; v[i].own_loop = false; break; case 0x21: v[i].loop = x & ~15u; v[i].own_loop = true; break; } }
        else if (a.kind == 3) { if ((a.entry & ~1) == 2) echo[a.entry & 1].on = a.value; if ((a.entry & ~1) == 8) noise_clock = a.value & 63; }
        else if (a.kind == 4) { u32 n; memcpy(&n, a.data, 4); for (u32 i = 0; i < n; i++) if (sound) { const u32 k = std::min<u32>(n - i, 0x200000 - (a.value + i & 0x1FFFFF)); memcpy(ram + (a.value + i & 0x1FFFFF), a.data + 4 + i, k); i += k - 1; } else { if ((a.value + i & 15) == 1) flag[(a.value + i & 0x1FFFFF) >> 4] = a.data[4 + i]; else i += (17 - (a.value + i & 15) & 15) - 1; } if (sound) free(a.data); }
        else if (a.kind == 5) echo_mode(a.core, a.entry, a.value & 0xFFFF, a.value >> 16);
        else if (a.kind == 6) { if (!sound) return; if (stream2) { free(stream); stream = stream2; stream_n = stream2_n; stream_at = 0; } stream2 = nullptr; if (!stream) { stream = (s16*)a.data; stream_n = a.value * 256; stream_at = 0; } else { stream2 = (s16*)a.data; stream2_n = a.value * 256; } }
        else if (a.kind == 7) { if (sound) { free(stream); free(stream2); } stream = stream2 = nullptr; }
    }
    void echo_mode(int c, int mode, u32 delay, u32 feedback)
    {
        static const u32 SIZE[10] = {16, 0x26C0, 0x1F40, 0x4840, 0x6FE0, 0xADE0, 0xF6C0, 0x18040, 0x18040, 0x3C00}; Echo& e = echo[c]; e.mode = mode & 0xFF; if (e.mode > 9) e.mode = 0; if (!sound || !e.mode || !table) return;
        for (int i = 0; i < 32; i++) e.r[i] = table[e.mode - 1][i]; for (int i : {2, 3, 4, 5, 6, 7, 8, 9, 30, 31}) e.r[i] = (s16)e.r[i];
        if (e.mode == 7 || e.mode == 8) { const u32 L = delay * 0x2000 >> 7 & 0xFFFF, H = delay * 0x1000 >> 7 & 0xFFFF; e.r[10] = L + H - e.r[0]; e.r[11] = L - e.r[1]; e.r[16] = e.r[11] + 1; e.r[12] = H + 1; e.r[13] = 1; e.r[27] = 0; e.r[26] = H; e.r[7] = (s16)(feedback * 0x102); e.r[17] = L & 0xFFFF; for (int i : {10, 11, 16, 12, 17}) e.r[i] &= 0xFFFF; }
        e.size = SIZE[e.mode] / 2; free(e.mem); e.mem = (s16*)calloc(e.size, 2); e.at = 0; e.calm = 0;
    }
    /* ---- the echo, 24000 times a second (the PS2's rule): n steps, in = two numbers for every step, out the same. All places in its memory move on together, so between two wraps they are plain pointers */
    static void echo_run(Echo& e, const s32* in, s32* out, u32 n)
    {
        const u32 S = e.size; const s32* r = e.r; bool any = false; for (u32 i = 0; i < 2 * n; i++) any |= in[i] != 0;
        if (any) e.calm = 0; else if (e.calm > 2 * S) { memset(out, 0, 8 * n); e.outL = e.outR = 0; e.at = (e.at + n) % S; return; }
        s32 o[24]; int k = 0; for (int d : {10, 11, 18, 19}) o[k++] = r[d] * 4 - 1; for (int d : {16, 17, 25, 24}) o[k++] = r[d] * 4; for (int d : {10, 11, 18, 19, 12, 14, 20, 22, 13, 15, 21, 23, 26, 27, 28, 29}) o[k++] = r[d] * 4; s32 z[4] = {(r[26] - r[0]) * 4, (r[27] - r[0]) * 4, (r[28] - r[1]) * 4, (r[29] - r[1]) * 4};
        const s32 r2 = r[2], r3 = r[3], r4 = r[4], r5 = r[5], r6 = r[6], r7 = r[7], r8 = r[8], r9 = r[9], rl = r[30], rr = r[31]; s32 loud = 0;
        while (n)
        {
            s16* p[24]; s16* q[4]; u32 run = n; auto place = [&](s32 x) { s64 a = (s64)e.at + x; a %= (s64)S; if (a < 0) a += S; run = std::min<u32>(run, S - (u32)a); return e.mem + a; }; for (int i = 0; i < 24; i++) p[i] = place(o[i]); for (int i = 0; i < 4; i++) q[i] = place(z[i]);
            for (u32 s = 0; s < run; s++)
            {
                const s32 Li = (rl * clip(in[0])) >> 15, Ri = (rr * clip(in[1])) >> 15; in += 2;
                #define WALL(d, from, x) { const s32 old = p[d][s]; p[8 + d][s] = clip((((s32)clip(x + ((p[4 + d][s] * r7) >> 15) - old) * r2) >> 15) + old); }
                WALL(0, 4, Li) WALL(1, 5, Ri) WALL(2, 6, Li) WALL(3, 7, Ri)
                #undef WALL
                s32 L = ((r3 * p[12][s]) >> 15) + ((r4 * p[13][s]) >> 15) + ((r5 * p[14][s]) >> 15) + ((r6 * p[15][s]) >> 15), Z = ((r3 * p[16][s]) >> 15) + ((r4 * p[17][s]) >> 15) + ((r5 * p[18][s]) >> 15) + ((r6 * p[19][s]) >> 15);
                auto pass = [&](s32 x, int k, s32 g) { const s32 b = q[k][s]; x = clip(x - ((g * b) >> 15)); p[20 + k][s] = x; return clip(((x * g) >> 15) + b); }; L = pass(clip(L), 0, r8); Z = pass(clip(Z), 1, r8); L = pass(L, 2, r9); Z = pass(Z, 3, r9); out[0] = L; out[1] = Z; out += 2; loud |= (L + 4) & ~7; loud |= (Z + 4) & ~7; e.outL = L; e.outR = Z;
            }
            e.at = (e.at + run) % S; n -= run; if (!any) e.calm = loud ? 0 : e.calm + run;
        }
        if (e.calm > 2 * S) memset(e.mem, 0, S * 2);      /* died away: nothing to do until something comes in again */
    }
    /* ---- time goes on */
    void onward(Voice& o, u32 n) { if (!o.phase) return; envelope(o, n); u64 p = (u64)o.pos + (u64)n * o.pitch; while (p >= 28 << 12 && o.phase) { p -= 28 << 12; next_block(o); } o.pos = (u32)p; }
    /* the chip without sound is asked rarely but told something all the time: a voice goes on only when somebody looks at it or changes it (n and then m samples are the same as n + m) */
    u32 upto[48] = {}; void look(int i) { if (sound) return; const u32 n = time - upto[i]; upto[i] = time; if (n) onward(v[i], n); } void look_all(void) { if (!sound) for (int i = 0; i < 48; i++) look(i); }
    void silent(u32 n) { if (sound) for (Voice& o : v) onward(o, n); time += n; if (!sound && time - upto[0] > 48000) look_all(); }
    static const s16* curve() { static s16 g[256][4]; static bool made = false; if (!made) { for (int i = 0; i < 256; i++) { double w[4], s = 0; for (int k = 0; k < 4; k++) { const double x = (k - 1) - i / 256.0; w[k] = __builtin_exp(-x * x * 1.35) ; s += w[k]; } for (int k = 0; k < 4; k++) g[i][k] = (s16)(w[k] / s * 32767); } made = true; } return &g[0][0]; }
    /* how many samples the envelope stays as it is, in steps of 8 */
    u32 steady(const Voice& o) const { bool exp, down; int shift, step; rate(o, exp, down, shift, step); if (shift == 31 && (o.phase == 3 || o.phase == 4)) return 1 << 20; s32 cycles = 1 << std::max(0, shift - 11); if (exp && !down && o.env > 0x6000) cycles *= 4; const s32 left = cycles - o.count; return left > 8 ? (left - 1) & ~7 : 0; }
    void render(s16* out, u32 n)      /* n: at most 256, even */
    {
        static s32 bus[2][3][512]; bool used[2][3] = {}; const s16* const G = curve(); active = 0; const u64 t0 = spu_clock();      /* for each half of the chip: straight out only, both, into the echo only */
        auto want = [&](int c, int b) { if (!used[c][b]) used[c][b] = true, memset(bus[c][b], 0, n * 8); return bus[c][b]; };
        for (int i = 0; i < 48; i++) {
            Voice& o = v[i]; if (!o.phase) continue; active++; const int c = i / 24, b = i % 24; const Core& k = core[c]; const u32 way = (k.vmixl >> b & 1) | (k.vmixr >> b & 1) << 1 | (k.vmixel >> b & 1) << 2 | (k.vmixer >> b & 1) << 3; const bool ns = k.noise >> b & 1; u32 p = o.pos; const u32 pitch = o.pitch;
            struct Way { s32* to; s32 l, r; } w[2]; int ways = 0; const u32 dry = way & 3, wet = way >> 2; const s32 vl = o.volL, vr = o.volR; auto add = [&](int which, u32 m) { const s32 l = m & 1 ? vl : 0, r = m & 2 ? vr : 0; if (l | r) w[ways++] = {want(c, which), l, r}; }; if (dry == wet) add(1, dry); else { add(0, dry); add(2, wet); }
            for (u32 s = 0; s < n && o.phase;) {
                const u32 rest = n - s, calm = rest > 8 ? steady(o) : 0; u32 part = calm > 8 ? std::min(rest, calm) : std::min<u32>(rest, 8); envelope(o, part); const s32 env = o.env;      /* the envelope in steps of 8 samples */
                while (part) {
                    u32 run = part; if (pitch) { const u32 left = ((28 << 12) - p + pitch - 1) / pitch; run = std::min(part, left); }
                    if (ns) { for (u32 e = 0; e < run; e++) { const s32 x = (s16)noise_seed; for (int y = 0; y < ways; y++) { w[y].to[2 * (s + e)] += (x * ((w[y].l * env) >> 15)) >> 15; w[y].to[2 * (s + e) + 1] += (x * ((w[y].r * env) >> 15)) >> 15; } noise_seed = noise_seed << 1 | ((noise_seed >> 15 ^ noise_seed >> 12 ^ noise_seed >> 11 ^ noise_seed >> 10) & 1); } p += pitch * run; }
                    else if (!ways || !env) p += pitch * run;
                    else if (ways == 1) { s32* d = w[0].to + 2 * s; s32* const e = d + 2 * run; const s32 l = (w[0].l * env) >> 15, r = (w[0].r * env) >> 15; const s16* const q = o.buf; while (d < e) { const s32 x = four(q + (p >> 12), G + (p >> 4 & 255) * 4); d[0] += (x * l) >> 15; d[1] += (x * r) >> 15; d += 2; p += pitch; } }
                    else { const s32 l0 = (w[0].l * env) >> 15, r0 = (w[0].r * env) >> 15, l1 = (w[1].l * env) >> 15, r1 = (w[1].r * env) >> 15; s32 *d = w[0].to + 2 * s, *f = w[1].to + 2 * s; for (u32 e = 0; e < run; e++) { const s32 x = four(o.buf + (p >> 12), G + (p >> 4 & 255) * 4); d[0] += (x * l0) >> 15; d[1] += (x * r0) >> 15; f[0] += (x * l1) >> 15; f[1] += (x * r1) >> 15; d += 2; f += 2; p += pitch; } }
                    s += run; part -= run; if (p >= 28 << 12) { p -= 28 << 12; next_block(o); if (!o.phase) { p = 0; break; } }
                }
            }
            o.pos = p;
        }
        const u64 t1 = spu_clock(); spu_t[0] += t1 - t0; spu_k[0] += n; spu_k[1] += active * n;
        static const s32 none[512] = {}; static s32 in[2 * 128 + 2], eo[2][512]; auto M = [&](int c, int r) { return r == 9 || r == 10 ? vol(core[c].reg[r]) : (s32)(s16)core[c].reg[r]; };      /* only voices and the main volume are doubled */ auto mu = [](s32 a, s32 b) { return (a * b) >> 15; }; const bool wd = wide; auto last = [wd](s32 x, s32 g) { return wd ? (s32)(((s64)x * g) >> 15) : (clip(x) * g) >> 15; };      /* both have 16 bits */
        const u32 m0 = core[0].reg[8], m1 = core[1].reg[8]; const s32 e0l = M(0, 11), e0r = M(0, 12), e1l = M(1, 11), e1r = M(1, 12), a1l = M(1, 13), a1r = M(1, 14), b0l = M(0, 15), b0r = M(0, 16), g0l = M(0, 9), g0r = M(0, 10), g1l = M(1, 9), g1r = M(1, 10);
        static s32 mid[512]; bool str = false; static s32 st[512]; if (stream) { str = true; for (u32 s = 0; s < n; s++) { s32 sl = 0, sr = 0; if (stream) { sl = stream[(stream_at & ~255u) * 2 + (stream_at & 255)]; sr = stream[(stream_at & ~255u) * 2 + 256 + (stream_at & 255)]; if (++stream_at >= stream_n) { free(stream); stream = stream2; stream_n = stream2_n; stream2 = nullptr; stream_at = 0; } } st[2 * s] = mu(sl, b0l); st[2 * s + 1] = mu(sr, b0r); } }
        /* one half of the chip: its voices and what comes in (x: the stream, or the first half) -> its echo -> to[] */
        auto half = [&](int c, const s32* x, u32 m, u32 dl, u32 dr, u32 wl, u32 wr, u32 xl, u32 xr, u32 ql, u32 qr, s32 el, s32 er, s32 gl, s32 gr, s32* to) {
            const s32 *A = used[c][0] ? bus[c][0] : none, *B = used[c][1] ? bus[c][1] : none, *C = used[c][2] ? bus[c][2] : none; const s32 DL = m & dl ? -1 : 0, DR = m & dr ? -1 : 0, WL = m & wl ? -1 : 0, WR = m & wr ? -1 : 0, XL = x && m & xl ? -1 : 0, XR = x && m & xr ? -1 : 0, QL = x && m & ql ? -1 : 0, QR = x && m & qr ? -1 : 0; if (!x) x = none; Echo& e = echo[c]; const bool ec = e.mode && e.mem;
            if (ec) { const u32 f = odd ? 0 : 1; u32 k = 0; const s32 on = e.on ? -1 : 0; for (u32 s = f; s < n; s += 2, k += 2) { in[k] = (((B[2 * s] + C[2 * s]) & WL) + (x[2 * s] & QL)) & on; in[k + 1] = (((B[2 * s + 1] + C[2 * s + 1]) & WR) + (x[2 * s + 1] & QR)) & on; } s32 lastL = e.outL, lastR = e.outR; echo_run(e, in, eo[c], k / 2); const s32* o = eo[c]; for (u32 s = 0; s < n; s++) { if ((s & 1) == f) lastL = *o++, lastR = *o++; to[2 * s] = last(((A[2 * s] + B[2 * s]) & DL) + (x[2 * s] & XL) + mu(lastL, el), gl); to[2 * s + 1] = last(((A[2 * s + 1] + B[2 * s + 1]) & DR) + (x[2 * s + 1] & XR) + mu(lastR, er), gr); } }
            else for (u32 s = 0; s < n; s++) { to[2 * s] = last(((A[2 * s] + B[2 * s]) & DL) + (x[2 * s] & XL), gl); to[2 * s + 1] = last(((A[2 * s + 1] + B[2 * s + 1]) & DR) + (x[2 * s + 1] & XR), gr); }
        };
        half(0, str ? st : nullptr, m0, 0x800, 0x400, 0x200, 0x100, 0x80, 0x40, 0x20, 0x10, e0l, e0r, g0l, g0r, mid); if (a1l != 0x7FFF || a1r != 0x7FFF || true) for (u32 s = 0; s < n; s++) mid[2 * s] = (s32)(((s64)mid[2 * s] * a1l) >> 15), mid[2 * s + 1] = (s32)(((s64)mid[2 * s + 1] * a1r) >> 15);
        half(1, mid, m1, 0x800, 0x400, 0x200, 0x100, 8, 4, 2, 1, e1l, e1r, g1l, g1r, end); if (out) for (u32 s = 0; s < 2 * n; s++) out[s] = clip(end[s]);
        time += n; spu_t[1] += spu_clock() - t1;
    }
};
