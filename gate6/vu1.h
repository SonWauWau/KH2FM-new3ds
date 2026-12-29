/* The PS2's second vector unit with its command reader (VIF), as an interpreter: for everything in the drawing lists that is not a converted model - effects, unknown pieces.
 * Written from the known behaviour of the unit: upper and lower instruction side by side, results of the divider and the flags arrive late, two buffers of data. No PS2 or 3DS functions in here.
 * What comes out are packets for the graphics chip: gif(data, count of 16 bytes) */
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include <stdio.h>
#ifndef __3DS__
#include <map>
#include <unistd.h>
#include <stdlib.h>
#endif
namespace vu {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16; typedef int32_t s32;
struct alignas(16) V { float f[4]; };
/* one instruction pair, taken apart once when the program arrives */
struct Op { u8 u, ud, us, ut, um, ubc, l, ld, ls, lt, lm, lf, lg; bool end, wait_u, wait_l; s16 imm; u32 raw; };
enum U : u8 { U_NOP, U_ADD, U_SUB, U_MADD, U_MSUB, U_MAX, U_MINI, U_MUL, U_ADDA, U_SUBA, U_MADDA, U_MSUBA, U_MULA, U_ITOF, U_FTOI, U_ABS, U_CLIP, U_OPMULA, U_OPMSUB, U_BAD };
enum { BC_VEC = 4, BC_Q = 5, BC_I = 6 };      /* where the second operand comes from: 0-3 one number of ft */
enum L : u8 { L_NOP, L_LOI, L_LQ, L_SQ, L_ILW, L_ISW, L_IADDIU, L_FCEQ, L_FCSET, L_FCAND, L_FCOR, L_FCGET, L_FSAND, L_FSEQ, L_FSOR, L_FSSET, L_FMEQ, L_FMAND, L_FMOR, L_B, L_BAL, L_JR, L_JALR, L_IBEQ, L_IBNE, L_IBLTZ, L_IBGTZ, L_IBLEZ, L_IBGEZ, L_IADD, L_ISUB, L_IADDI, L_IAND, L_IOR, L_MOVE, L_MR32, L_LQI, L_SQI, L_LQD, L_SQD, L_DIV, L_SQRT, L_RSQRT, L_WAITQ, L_MTIR, L_MFIR, L_ILWR, L_ISWR, L_MFP, L_XTOP, L_XITOP, L_XGKICK, L_EFU, L_WAITP, L_BAD };
inline float num(u32 v) { float f; memcpy(&f, &v, 4); return f; } inline u32 bits(float f) { u32 v; memcpy(&v, &f, 4); return v; }
inline float tame(float f) { const u32 b = bits(f); if ((b & 0x7F800000) == 0x7F800000) return num((b & 0x80000000) | 0x7F7FFFFF); if (!(b & 0x7F800000)) return num(b & 0x80000000); return f; }      /* the unit knows no infinity and no tiny numbers */
/* for the translated programs. On the 3DS the drawing side cuts towards zero and knows no tiny numbers (Truncate in gate7/stage.cpp): too large becomes the largest number by itself, as on the PS2 */
typedef u32 __attribute__((may_alias)) u32m; typedef u16 __attribute__((may_alias)) u16m; typedef float __attribute__((may_alias)) f32m;
#ifdef __3DS__
#define TAME(x) (x)
inline float itof(float f) { float r; asm("vcvt.f32.s32 %0, %1" : "=t"(r) : "t"(f)); return r; } inline float ftoi(float f) { float r; asm("vcvt.s32.f32 %0, %1" : "=t"(r) : "t"(f)); return r; }
#else
#define TAME(x) tame(x)
inline float itof(float f) { return (float)(s32)bits(f); } inline float ftoi(float x) { return num((u32)(x >= 2147483648.f ? 0x7FFFFFFF : x <= -2147483648.f ? (s32)0x80000000 : (s32)x)); }
#endif
inline float larger(float a, float b) { return a > b ? a : b; } inline float smaller(float a, float b) { return a < b ? a : b; }
inline float divide(float a, float b) { return b == 0 ? num(((bits(a) ^ bits(b)) & 0x80000000) | 0x7F7FFFFF) : TAME(a / b); } inline float rsqrt(float a, float b) { return b == 0 ? num((bits(a) & 0x80000000) | 0x7F7FFFFF) : TAME(a / sqrtf(fabsf(b))); }
inline float one_by(float s) { return s == 0 ? num(0x7F7FFFFF) : 1 / s; } inline float one_by_root(float s) { return s == 0 ? num(0x7F7FFFFF) : 1 / sqrtf(s); }
#define AT(x) ((f32m*)mem + ((x) & 1023) * 4)
#define LOW(p) ((u32)*(const u16m*)(p))
#define PUT(p, v) (*(u32m*)(p) = (v))
#define LOST(at) do { u.bad++; u.bad_op = 0x50000 | (at); return; } while (0)
}
#if __has_include("../build/vu_programs.h") && !defined(VU_SLOW)
#include "../build/vu_programs.h"
#define VU_KNOWN 1
#endif
namespace vu {
template <class Gif> class Unit
{
public:
    Gif& gif; V vf[32], acc, mem[1024]; u16 vi[16]; u64 micro[2048]; Op ops[2048]; u8 known[2048]; float q, qn, p, pn, imm_i; u32 clip, mac; u64 t, q_at, p_at; struct Late { u64 at; u32 v; } cl[8], ml[8]; u32 cln, mln; u32 pc; u64 ready[33]; u32 bad = 0, bad_op = 0, hazard = 0; u64 steps = 0; u32 runs = 0;
    /* VIF */
    u32 base = 0, offset = 0, tops = 0, top = 0, itops = 0, itop = 0, mask = 0, row[4], col[4], mode = 0; u8 cl_ = 1, wl_ = 1; bool dbf = false;
    Unit(Gif& g) : gif(g) { memset(vf, 0, sizeof(vf)); vf[0].f[3] = 1; memset(&acc, 0, sizeof(acc)); memset(mem, 0, sizeof(mem)); memset(vi, 0, sizeof(vi)); memset(micro, 0, sizeof(micro)); memset(known, 0, sizeof(known)); memset(row, 0, sizeof(row)); memset(col, 0, sizeof(col)); q = qn = p = pn = imm_i = 0; clip = mac = 0; t = 100; q_at = p_at = 0; memset(cl, 0, sizeof(cl)); memset(ml, 0, sizeof(ml)); cln = mln = 0; pc = 0; memset(ready, 0, sizeof(ready)); }
    static void decode(u64 w, Op& o)
    {
        const u32 l = (u32)w, u = w >> 32; memset(&o, 0, sizeof(o)); o.raw = l; o.end = u >> 30 & 1; o.um = u >> 21 & 15; o.ut = u >> 16 & 31; o.us = u >> 11 & 31; o.ud = u >> 6 & 31; o.lm = l >> 21 & 15; o.lt = l >> 16 & 31; o.ls = l >> 11 & 31; o.ld = l >> 6 & 31; o.lf = l >> 21 & 3; o.lg = l >> 23 & 3; o.imm = (s16)((l & 0x7FF) << 5) >> 5;
        const u32 f = u & 63; static const u8 A[7] = {U_ADD, U_SUB, U_MADD, U_MSUB, U_MAX, U_MINI, U_MUL}, S[5] = {U_ADDA, U_SUBA, U_MADDA, U_MSUBA, U_MULA}; o.ubc = BC_VEC;
        if (f < 0x1C) { o.u = A[f >> 2]; o.ubc = f & 3; } else if (f < 0x3C) switch (f) { case 0x1C: o.u = U_MUL; o.ubc = BC_Q; break; case 0x1D: o.u = U_MAX; o.ubc = BC_I; break; case 0x1E: o.u = U_MUL; o.ubc = BC_I; break; case 0x1F: o.u = U_MINI; o.ubc = BC_I; break; case 0x20: o.u = U_ADD; o.ubc = BC_Q; break; case 0x21: o.u = U_MADD; o.ubc = BC_Q; break; case 0x22: o.u = U_ADD; o.ubc = BC_I; break; case 0x23: o.u = U_MADD; o.ubc = BC_I; break;
            case 0x24: o.u = U_SUB; o.ubc = BC_Q; break; case 0x25: o.u = U_MSUB; o.ubc = BC_Q; break; case 0x26: o.u = U_SUB; o.ubc = BC_I; break; case 0x27: o.u = U_MSUB; o.ubc = BC_I; break; case 0x28: o.u = U_ADD; break; case 0x29: o.u = U_MADD; break; case 0x2A: o.u = U_MUL; break; case 0x2B: o.u = U_MAX; break; case 0x2C: o.u = U_SUB; break; case 0x2D: o.u = U_MSUB; break; case 0x2E: o.u = U_OPMSUB; break; case 0x2F: o.u = U_MINI; break; default: o.u = U_BAD; }
        else { const u32 k = (f & 3) | (u >> 4 & 0x7C); if (k < 16) { o.u = S[k >> 2]; o.ubc = k & 3; } else if (k < 0x14) { o.u = U_ITOF; o.ubc = k & 3; } else if (k < 0x18) { o.u = U_FTOI; o.ubc = k & 3; } else if (k < 0x1C) { o.u = U_MULA; o.ubc = k & 3; } else switch (k) { case 0x1C: o.u = U_MULA; o.ubc = BC_Q; break; case 0x1D: o.u = U_ABS; break; case 0x1E: o.u = U_MULA; o.ubc = BC_I; break; case 0x1F: o.u = U_CLIP; break; case 0x20: o.u = U_ADDA; o.ubc = BC_Q; break; case 0x21: o.u = U_MADDA; o.ubc = BC_Q; break; case 0x22: o.u = U_ADDA; o.ubc = BC_I; break; case 0x23: o.u = U_MADDA; o.ubc = BC_I; break;
            case 0x24: o.u = U_SUBA; o.ubc = BC_Q; break; case 0x25: o.u = U_MSUBA; o.ubc = BC_Q; break; case 0x26: o.u = U_SUBA; o.ubc = BC_I; break; case 0x27: o.u = U_MSUBA; o.ubc = BC_I; break; case 0x28: o.u = U_ADDA; break; case 0x29: o.u = U_MADDA; break; case 0x2A: o.u = U_MULA; break; case 0x2C: o.u = U_SUBA; break; case 0x2D: o.u = U_MSUBA; break; case 0x2E: o.u = U_OPMULA; break; case 0x2F: o.u = U_NOP; break; default: o.u = U_BAD; } }
        if (u >> 31) { o.l = L_LOI; return; } if (l == 0x8000033C || !l) { o.l = L_NOP; if (l) return; }
        const u32 c = l >> 25; const s16 i15 = (l >> 10 & 0x7800) | (l & 0x7FF); switch (c) { case 0: o.l = L_LQ; break; case 1: o.l = L_SQ; break; case 4: o.l = L_ILW; break; case 5: o.l = L_ISW; break; case 8: o.l = L_IADDIU; o.imm = i15; break; case 9: o.l = L_IADDIU; o.imm = -i15; break; case 0x10: o.l = L_FCEQ; break; case 0x11: o.l = L_FCSET; break; case 0x12: o.l = L_FCAND; break; case 0x13: o.l = L_FCOR; break; case 0x14: o.l = L_FSEQ; break; case 0x15: o.l = L_FSSET; break; case 0x16: o.l = L_FSAND; break; case 0x17: o.l = L_FSOR; break; case 0x18: o.l = L_FMEQ; break; case 0x1A: o.l = L_FMAND; break; case 0x1B: o.l = L_FMOR; break; case 0x1C: o.l = L_FCGET; break; case 0x20: o.l = L_B; break; case 0x21: o.l = L_BAL; break; case 0x24: o.l = L_JR; break; case 0x25: o.l = L_JALR; break; case 0x28: o.l = L_IBEQ; break; case 0x29: o.l = L_IBNE; break; case 0x2C: o.l = L_IBLTZ; break; case 0x2D: o.l = L_IBGTZ; break; case 0x2E: o.l = L_IBLEZ; break; case 0x2F: o.l = L_IBGEZ; break;
            case 0x40: { const u32 g = l & 63; if (g < 0x3C) o.l = g == 0x30 ? L_IADD : g == 0x31 ? L_ISUB : g == 0x32 ? L_IADDI : g == 0x34 ? L_IAND : g == 0x35 ? L_IOR : L_BAD; else { const u32 k = (g & 3) | (l >> 4 & 0x7C); switch (k) { case 0x30: o.l = L_MOVE; if (!o.lm || !o.lt) o.l = L_NOP; break; case 0x31: o.l = L_MR32; break; case 0x34: o.l = L_LQI; break; case 0x35: o.l = L_SQI; break; case 0x36: o.l = L_LQD; break; case 0x37: o.l = L_SQD; break; case 0x38: o.l = L_DIV; break; case 0x39: o.l = L_SQRT; break; case 0x3A: o.l = L_RSQRT; break; case 0x3B: o.l = L_WAITQ; break; case 0x3C: o.l = L_MTIR; break; case 0x3D: o.l = L_MFIR; break; case 0x3E: o.l = L_ILWR; break; case 0x3F: o.l = L_ISWR; break; case 0x64: o.l = L_MFP; break; case 0x68: o.l = L_XTOP; break; case 0x69: o.l = L_XITOP; break; case 0x6C: o.l = L_XGKICK; break; case 0x7B: o.l = L_WAITP; break; default: if (k >= 0x70 && k <= 0x7E) { o.l = L_EFU; o.imm = k; } else o.l = L_BAD; } } if (o.l == L_IADDI) o.imm = (s16)(o.ld << 11) >> 11; break; }
            default: o.l = L_BAD; }
    }
    void load(u32 at, const u8* d, u32 n) { for (u32 i = 0; i < n; i++, d += 8) { u64 w; memcpy(&w, d, 8); const u32 a = (at + i) & 2047; if (micro[a] != w || !known[a]) { version++; micro[a] = w; known[a] = 1; } } }
    /* which numbers a late flag has: the newest one that is at least 4 steps old */
    static u32 late(const Late* l, u32 n, u64 t) { for (u32 k = 1; k <= 8; k++) { const Late& e = l[(n - k) & 7]; if (e.at + 4 <= t) return e.v; } return l[(n - 8) & 7].v; }
    void need(u32 r) { if (r && ready[r] > t) t = ready[r]; }
#ifndef __3DS__
    /* VUDUMP=folder: every program that is started, once (all instructions that can be reached from its start), with how often and how many steps: for gate6/vugen.py */
    struct Seen { u32 key; u64 runs, steps; std::vector<u32> at; }; std::map<u32, Seen> seen_; std::map<u32, u32> now_key; u32 key_version = ~0u;
    u32 identify(u32 start)
    {
        if (key_version != version) now_key.clear(), key_version = version; auto i = now_key.find(start); if (i != now_key.end()) return i->second; std::vector<u8> in(2048); std::vector<u32> todo{start};
        while (!todo.empty())
        {
            const u32 a = todo.back() & 2047, n = (a + 1) & 2047; todo.pop_back(); if (in[a] == 1 || !known[a]) continue; in[a] = 1; const Op& o = op_at(a); if (o.end) { if (!in[n]) in[n] = 2; continue; } const bool j = o.l >= L_B && o.l <= L_IBGEZ, always = o.l == L_B || o.l == L_BAL || o.l == L_JR || o.l == L_JALR;
            if (j && o.l != L_JR && o.l != L_JALR) todo.push_back(a + 1 + o.imm); if (o.l == L_BAL || o.l == L_JALR) todo.push_back(a + 2); if (always) { if (!in[n]) in[n] = 2; } else todo.push_back(n);
        }
        u32 h = 2166136261u; auto mix = [&](u32 v) { h = (h ^ v) * 16777619u; h ^= h >> 13; }; mix(start); std::vector<u32> at; for (u32 k = 0; k < 2048; k++) if (in[k]) at.push_back(k), mix(k), mix((u32)micro[k]), mix(micro[k] >> 32); auto& s = seen_[h];
        if (!s.runs) { s.key = h; s.at = at; char f[300]; snprintf(f, sizeof(f), "%s/%08x.vu", getenv("VUDUMP"), h); if (FILE* q = fopen(f, "wb")) { const u32 z[2] = {start, (u32)at.size()}; fwrite(z, 4, 2, q); for (u32 k : at) { fwrite(&k, 4, 1, q); fwrite(&micro[k], 8, 1, q); } fclose(q); } } return now_key[start] = h;
    }
    void count_out(void) { char f[300]; snprintf(f, sizeof(f), "%s/count_%d.txt", getenv("VUDUMP"), (int)getpid()); if (FILE* q = fopen(f, "w")) { for (auto& [k, s] : seen_) fprintf(q, "%08x %llu %llu %zu\n", k, (unsigned long long)s.runs, (unsigned long long)s.steps, s.at.size()); fclose(q); } }
    void run(u32 start)
    {
        static const bool dump = getenv("VUDUMP"), check = getenv("VUCHECK"), old = getenv("VUOLD"); if (check) { compare(start); return; } if (!dump) { if (old || !known_run(start)) run_(start); return; } const u32 k = identify(start & 2047); const u64 s0 = steps; run_(start); auto& s = seen_[k]; s.runs++; s.steps += steps - s0; if (runs % 2000 == 0) count_out();
    }
    /* VUCHECK=1: both ways, one after the other, from the same beginning; memory, what is left for the next program and all packets must be equal */
    std::vector<u8>* tap = nullptr; u64 same_ = 0, differ_ = 0, alone_ = 0;
    void compare(u32 start)
    {
#ifdef VU_KNOWN
        static Unit* a = nullptr; if (!a) a = (Unit*)malloc(sizeof(Unit)); auto copy = [](Unit& to, const Unit& from) { memcpy(to.vf, from.vf, sizeof(vf)); to.acc = from.acc; memcpy(to.mem, from.mem, sizeof(mem)); memcpy(to.vi, from.vi, sizeof(vi)); to.q = from.q; to.qn = from.qn; to.p = from.p; to.pn = from.pn; to.imm_i = from.imm_i; to.clip = from.clip; to.mac = from.mac; to.pc = from.pc; }; static std::vector<u8> x, y; x.clear(); y.clear();
        if (!find_known(start & 2047)) { alone_++; run_(start); return; } copy(*a, *this); tap = &x; run_(start); static V m[1024]; memcpy(m, mem, sizeof(mem)); float l0[160], l1[160]; const u32 n = left_over(*this, l0), pc0 = pc; copy(*this, *a); tap = &y; const u32 b0 = bad; known_run(start); tap = nullptr; const bool lost = bad != b0; left_over(*this, l1);
        const bool ok = !lost && !memcmp(m, mem, sizeof(mem)) && !memcmp(l0, l1, n * 4) && x == y && pc == pc0; if (ok) same_++; else if (differ_++ < 5) { int at = -1; for (int i = 0; i < 1024 && at < 0; i++) if (memcmp(&m[i], &mem[i], 16)) at = i; int r = -1; for (u32 i = 0; i < n && r < 0; i++) if (bits(l0[i]) != bits(l1[i])) r = i; printf("VUCHECK: program %08x differs%s: memory from %d, left over from %d (%08x %08x), packets %zu and %zu bytes%s, end %x %x\n", find_known(start & 2047)->key, lost ? " (LOST)" : "", at, r, r < 0 ? 0 : bits(l0[r]), r < 0 ? 0 : bits(l1[r]), x.size(), y.size(), x == y ? "" : " (differ)", pc0, pc); }
        if ((same_ + differ_) % 20000 == 0) printf("VUCHECK: %llu equal, %llu different, %llu without a translation\n", (unsigned long long)same_, (unsigned long long)differ_, (unsigned long long)alone_); for (size_t i = 0; i < y.size();) { u32 k; memcpy(&k, &y[i], 4); gif.packet(&y[i + 16], k); i += 16 + k * 16; }
#else
        run_(start);
#endif
    }
#else
    void run(u32 start) { if (!known_run(start)) run_(start); }
#endif
    /* the translated program for what lies at this place now; nothing: the interpreter does it */
    u32 version = 0, translated = 0, unknown = 0, unknown_at = 0;
#ifdef VU_KNOWN
    typedef Known<Unit> K_; struct Found { u32 start, version; const K_* k; } found[16] = {}; const K_* recent = nullptr;
    bool is(const K_& k) const { for (u32 i = 0; i < k.count; i++) { const u32* w = k.words + 3 * i; const u32* m = (const u32*)&micro[w[0]]; if (m[0] != w[1] || m[1] != w[2] || !known[w[0]]) return false; } return true; }
    const K_* find_known(u32 start) { Found& f = found[(start ^ start >> 4) & 15]; if (f.start == start && f.version == version && version) return f.k; f.start = start; f.version = version; if (f.k && f.k->start == start && is(*f.k)) return f.k; f.k = nullptr; u32 n; const K_* t = known_programs<Unit>(n); for (u32 i = 0; i < n; i++) if (t[i].start == start && is(t[i])) f.k = &t[i]; return f.k; }
    bool known_run(u32 start) { const K_* k = find_known(start & 2047); if (!k) { if (!unknown++) unknown_at = start; return false; } runs++; translated++; k->run(*this); return true; }
#else
    bool known_run(u32) { return false; }
#endif
    const Op& op_at(u32 a) { if (known[a] == 1) { decode(micro[a], ops[a]); known[a] = 2; } return ops[a]; }
    void run_(u32 start)
    {
        pc = start & 2047; t += 64;      /* a program begins when the one before is through with everything */
        int stop = 0, jump = 0; u32 to = 0; runs++; const u64 limit = steps + 400000;
        for (;;)
        {
            const Op& o = op_at(pc); steps++; if (steps > limit || !known[pc]) { bad++; bad_op = 0xFFFF0000 | pc; return; } t++; const u32 here = pc; pc = (pc + 1) & 2047; V r; bool wu = false; u32 dst = 0;
            /* upper */
            if (o.u != U_NOP) {
                if (o.u != U_BAD) { if (o.us) need(o.us); if (o.ubc <= BC_VEC && o.u != U_ITOF && o.u != U_FTOI && o.u != U_ABS) need(o.ut); }
                if (qn != q && q_at <= t) q = qn;
                const V& a = vf[o.us]; V bb; const float* b = vf[o.ut].f; if (o.ubc != BC_VEC && o.u != U_ITOF && o.u != U_FTOI) { const float x = o.ubc < 4 ? b[o.ubc] : o.ubc == BC_Q ? q : imm_i; bb = {{x, x, x, x}}; b = bb.f; }
                bool flags = true; dst = o.ud; wu = true; bool toacc = false;
                switch (o.u) {
                    case U_ADDA: toacc = true; [[fallthrough]]; case U_ADD: for (int i = 0; i < 4; i++) r.f[i] = tame(a.f[i] + b[i]); break;
                    case U_SUBA: toacc = true; [[fallthrough]]; case U_SUB: for (int i = 0; i < 4; i++) r.f[i] = tame(a.f[i] - b[i]); break;
                    case U_MULA: toacc = true; [[fallthrough]]; case U_MUL: for (int i = 0; i < 4; i++) r.f[i] = tame(a.f[i] * b[i]); break;
                    case U_MADDA: toacc = true; [[fallthrough]]; case U_MADD: for (int i = 0; i < 4; i++) r.f[i] = tame(acc.f[i] + a.f[i] * b[i]); break;
                    case U_MSUBA: toacc = true; [[fallthrough]]; case U_MSUB: for (int i = 0; i < 4; i++) r.f[i] = tame(acc.f[i] - a.f[i] * b[i]); break;
                    case U_MAX: flags = false; for (int i = 0; i < 4; i++) r.f[i] = a.f[i] > b[i] ? a.f[i] : b[i]; break; case U_MINI: flags = false; for (int i = 0; i < 4; i++) r.f[i] = a.f[i] < b[i] ? a.f[i] : b[i]; break;
                    case U_ABS: flags = false; dst = o.ut; for (int i = 0; i < 4; i++) r.f[i] = num(bits(a.f[i]) & 0x7FFFFFFF); break;
                    case U_ITOF: { static const float K[4] = {1.f, 1 / 16.f, 1 / 4096.f, 1 / 32768.f}; flags = false; dst = o.ut; for (int i = 0; i < 4; i++) r.f[i] = (float)(s32)bits(a.f[i]) * K[o.ubc]; break; }
                    case U_FTOI: { static const float K[4] = {1.f, 16.f, 4096.f, 32768.f}; flags = false; dst = o.ut; for (int i = 0; i < 4; i++) { const float x = a.f[i] * K[o.ubc]; const s32 v = x >= 2147483648.f ? 0x7FFFFFFF : x <= -2147483648.f ? (s32)0x80000000 : (s32)x; r.f[i] = num((u32)v); } break; }
                    case U_CLIP: { flags = false; wu = false; need(o.ut); const s32 w = bits(vf[o.ut].f[3]) & 0x7FFFFFFF; u32 c = 0; for (int i = 0; i < 3; i++) c |= (u32)((s32)bits(a.f[i]) > w) << (2 * i) | (u32)((s32)(bits(a.f[i]) ^ 0x80000000u) > w) << (2 * i + 1); clip = (clip << 6 | c) & 0xFFFFFF; cl[cln++ & 7] = {t, clip}; break; }
                    case U_OPMULA: case U_OPMSUB: { const float x = a.f[1] * b[2], y = a.f[2] * b[0], z = a.f[0] * b[1]; if (o.u == U_OPMULA) { toacc = true; r = {{x, y, z, acc.f[3]}}; } else r = {{tame(acc.f[0] - x), tame(acc.f[1] - y), tame(acc.f[2] - z), vf[o.ud].f[3]}}; break; }
                    default: wu = flags = false; bad++; bad_op = here; break; }
                if (flags) { u32 m = 0; for (int i = 0; i < 4; i++) if (o.um >> (3 - i) & 1) m |= (r.f[i] == 0) << (3 - i) | (bits(r.f[i]) >> 31) << (7 - i); mac = m; ml[mln++ & 7] = {t, m}; }
                if (toacc) { for (int i = 0; i < 4; i++) if (o.um >> (3 - i) & 1) acc.f[i] = r.f[i]; wu = false; }
                else if (wu && !dst) wu = false;
            }
            /* lower: reads the registers as they were before the upper one writes */
            int kick = -1;
            switch (o.l) {
                case L_NOP: break; case L_LOI: imm_i = num(o.raw); break;
                case L_LQ: load_vf(o.lt, o.lm, vi[o.ls & 15] + o.imm); break; case L_LQI: load_vf(o.lt, o.lm, vi[o.ls & 15]); if (o.ls & 15) set_vi(o.ls, vi[o.ls & 15] + 1); break; case L_LQD: if (o.ls & 15) set_vi(o.ls, vi[o.ls & 15] - 1); load_vf(o.lt, o.lm, vi[o.ls & 15]); break;
                case L_SQ: need(o.ls); store(o.ls, o.lm, vi[o.lt & 15] + o.imm); break; case L_SQI: need(o.ls); store(o.ls, o.lm, vi[o.lt & 15]); if (o.lt & 15) set_vi(o.lt, vi[o.lt & 15] + 1); break; case L_SQD: need(o.ls); if (o.lt & 15) set_vi(o.lt, vi[o.lt & 15] - 1); store(o.ls, o.lm, vi[o.lt & 15]); break;
                case L_ILW: case L_ILWR: { const V& m = mem[(vi[o.ls & 15] + (o.l == L_ILW ? o.imm : 0)) & 1023]; for (int i = 0; i < 4; i++) if (o.lm >> (3 - i) & 1) set_vi(o.lt, (u16)bits(m.f[i])); break; }
                case L_ISW: case L_ISWR: { V& m = mem[(vi[o.ls & 15] + (o.l == L_ISW ? o.imm : 0)) & 1023]; for (int i = 0; i < 4; i++) if (o.lm >> (3 - i) & 1) m.f[i] = num(vi[o.lt & 15]); break; }
                case L_IADDIU: set_vi(o.lt, vi[o.ls & 15] + o.imm); break; case L_IADDI: set_vi(o.lt, vi[o.ls & 15] + o.imm); break;
                case L_IADD: set_vi(o.ld, vi[o.ls & 15] + vi[o.lt & 15]); break; case L_ISUB: set_vi(o.ld, vi[o.ls & 15] - vi[o.lt & 15]); break; case L_IAND: set_vi(o.ld, vi[o.ls & 15] & vi[o.lt & 15]); break; case L_IOR: set_vi(o.ld, vi[o.ls & 15] | vi[o.lt & 15]); break;
                case L_FCAND: vi[1] = (late(cl, cln, t) & o.raw & 0xFFFFFF) != 0; break; case L_FCOR: vi[1] = (late(cl, cln, t) | (o.raw & 0xFFFFFF)) == 0xFFFFFF; break; case L_FCEQ: vi[1] = late(cl, cln, t) == (o.raw & 0xFFFFFF); break; case L_FCGET: set_vi(o.lt, late(cl, cln, t) & 0xFFF); break; case L_FCSET: clip = o.raw & 0xFFFFFF; for (auto& e : cl) e = {0, clip}; break;
                case L_FMAND: set_vi(o.lt, late(ml, mln, t) & vi[o.ls & 15]); break; case L_FMOR: set_vi(o.lt, late(ml, mln, t) | vi[o.ls & 15]); break; case L_FMEQ: set_vi(o.lt, late(ml, mln, t) == vi[o.ls & 15]); break;
                case L_B: jump = 2; to = here + 1 + o.imm; break; case L_BAL: jump = 2; to = here + 1 + o.imm; set_vi(o.lt, here + 2); break; case L_JR: jump = 2; to = vi[o.ls & 15]; break; case L_JALR: jump = 2; to = vi[o.ls & 15]; set_vi(o.lt, here + 2); break;
                case L_IBEQ: case L_IBNE: case L_IBLTZ: case L_IBGTZ: case L_IBLEZ: case L_IBGEZ: { const s16 a = seen(o.ls), b = seen(o.lt); hazard += a != (s16)vi[o.ls & 15] || (o.l <= L_IBNE && b != (s16)vi[o.lt & 15]); const bool j = o.l == L_IBEQ ? a == b : o.l == L_IBNE ? a != b : o.l == L_IBLTZ ? a < 0 : o.l == L_IBGTZ ? a > 0 : o.l == L_IBLEZ ? a <= 0 : a >= 0; if (j) { jump = 2; to = here + 1 + o.imm; } break; }
                case L_MOVE: { need(o.ls); const V s = vf[o.ls]; put(o.lt, o.lm, s); break; } case L_MR32: { need(o.ls); const V& s = vf[o.ls]; const V x = {{s.f[1], s.f[2], s.f[3], s.f[0]}}; put(o.lt, o.lm, x); break; }
                case L_DIV: case L_SQRT: case L_RSQRT: { if (o.l != L_SQRT) need(o.ls); need(o.lt); if (q_at > t) t = q_at; q = qn; const float b = vf[o.lt].f[o.lg]; if (o.l == L_DIV) { const float a = vf[o.ls].f[o.lf]; qn = b == 0 ? num(((bits(a) ^ bits(b)) & 0x80000000) | 0x7F7FFFFF) : tame(a / b); q_at = t + 7; } else if (o.l == L_SQRT) { qn = sqrtf(fabsf(b)); q_at = t + 7; } else { const float a = vf[o.ls].f[o.lf]; qn = b == 0 ? num((bits(a) & 0x80000000) | 0x7F7FFFFF) : tame(a / sqrtf(fabsf(b))); q_at = t + 13; } break; }
                case L_WAITQ: if (q_at > t) t = q_at; q = qn; break;
                case L_MTIR: need(o.ls); set_vi(o.lt, (u16)bits(vf[o.ls].f[o.lf])); break; case L_MFIR: { const float x = num((u32)(s32)(s16)vi[o.ls & 15]); put(o.lt, o.lm, V{{x, x, x, x}}); break; }
                case L_MFP: { if (p_at <= t) p = pn; put(o.lt, o.lm, V{{p, p, p, p}}); break; } case L_WAITP: if (p_at > t) t = p_at; p = pn; break;
                case L_EFU: { need(o.ls); if (p_at > t) t = p_at; p = pn; const float* v = vf[o.ls].f; const float s = v[0] * v[0] + v[1] * v[1] + v[2] * v[2], x = v[o.lf]; switch (o.imm) { case 0x70: pn = s; break; case 0x71: pn = s == 0 ? num(0x7F7FFFFF) : 1 / s; break; case 0x72: pn = sqrtf(s); break; case 0x73: pn = s == 0 ? num(0x7F7FFFFF) : 1 / sqrtf(s); break; case 0x74: pn = atan2f(v[1], v[0]); break; case 0x75: pn = atan2f(v[2], v[0]); break; case 0x76: pn = v[0] + v[1] + v[2] + v[3]; break; case 0x78: pn = sqrtf(fabsf(x)); break; case 0x79: pn = x == 0 ? num(0x7F7FFFFF) : 1 / sqrtf(fabsf(x)); break; case 0x7A: pn = x == 0 ? num(0x7F7FFFFF) : 1 / x; break; case 0x7C: pn = sinf(x); break; case 0x7D: pn = atanf(x); break; case 0x7E: pn = expf(-x); break; default: bad++; bad_op = here; } p_at = t + 24; break; }
                case L_XTOP: set_vi(o.lt, top); break; case L_XITOP: set_vi(o.lt, itop); break; case L_XGKICK: kick = vi[o.ls & 15] & 1023; break;
                default: bad++; bad_op = 0x10000 | here; break; }
            if (wu) { V& d = vf[dst]; if (o.um == 15) d = r; else for (int i = 0; i < 4; i++) if (o.um >> (3 - i) & 1) d.f[i] = r.f[i]; ready[dst] = t + 4; }
            if (kick >= 0) send(kick);
            if (stop && !--stop) return; if (o.end && !stop) stop = 1; if (jump && !--jump) pc = to & 2047;
        }
    }
    void load_vf(u32 r, u32 m, u32 at) { put(r, m, mem[at & 1023]); }
    void put(u32 r, u32 m, const V& s) { if (!r) return; V& d = vf[r]; if (m == 15) d = s; else for (int i = 0; i < 4; i++) if (m >> (3 - i) & 1) d.f[i] = s.f[i]; ready[r] = t + 4; }
    void store(u32 r, u32 m, u32 at) { V& d = mem[at & 1023]; const V& s = vf[r]; if (m == 15) d = s; else for (int i = 0; i < 4; i++) if (m >> (3 - i) & 1) d.f[i] = s.f[i]; }
    void set_vi(u32 r, u32 v) { if (r & 15) { old_at = steps; old_r = r & 15; old_v = vi[r & 15]; vi[r & 15] = (u16)v; } } u64 old_at = 0; u32 old_r = 0; u16 old_v = 0; u16 seen(u32 r) const { return old_at + 1 == steps && old_r == (r & 15) ? old_v : vi[r & 15]; }      /* a jump right after an instruction that changes a number still sees the old one */
    /* a packet in the unit's memory: ends with the last tag that says so (EOP) */
    std::vector<u8> wrap; void send(u32 at)
    {
        u32 n = 0, a = at; for (int k = 0; k < 300; k++) { u64 w[2]; memcpy(w, &mem[a & 1023], 16); const u32 cnt = w[0] & 0x7FFF, fl = w[0] >> 58 & 3, nr = (w[0] >> 60 & 15) ? (u32)(w[0] >> 60 & 15) : 16; const u32 s = 1 + (fl == 0 ? cnt * nr : fl == 1 ? (cnt * nr + 1) / 2 : cnt); n += s; a += s; if (w[0] >> 15 & 1 || n >= 1024) break; } if (n > 1024) { bad++; bad_op = 0x20000 | at; return; }
#ifndef __3DS__
        if (tap) { u32 h[4] = {n}; tap->insert(tap->end(), (u8*)h, (u8*)h + 16); for (u32 i = 0; i < n; i++) tap->insert(tap->end(), (u8*)&mem[(at + i) & 1023], (u8*)&mem[(at + i) & 1023] + 16); return; }
#endif
        if (at + n <= 1024) gif.packet((const u8*)&mem[at], n); else { wrap.resize(n * 16); for (u32 i = 0; i < n; i++) memcpy(&wrap[i * 16], &mem[(at + i) & 1023], 16); gif.packet(wrap.data(), n); }
    }
    /* ---- VIF: feed() takes any piece of the stream */
    u32 left = 0, fill = 0, addr = 0, cyc = 0, done = 0; u8 op = 0, cn = 0; u16 im = 0; u8 part[32]; u32 num_ = 0; bool jumped = false;
    /* unseen (set by the owner): what the programs draw now goes into a buffer that nobody looks at. They are not run, and their data is not unpacked. From then on place and memory of the unit are not known (holes) until new programs are loaded; a program that is started before that counts as an error */
    bool unseen = false, holes = false; u32 left_out = 0;
    void start(u32 at) { top = tops; itop = itops; tops = dbf ? base : base + offset; dbf = !dbf; if (unseen) { holes = true; left_out++; return; } if (holes) { bad++; bad_op = 0x40000 | at; return; } run(at); }
    void feed(const u8* p, u32 n)
    {
        while (n)
        {
            if (left)
            {
                if (op == 0x50 || op == 0x51) { const u32 k = std::min(n, left) & ~15u; if (!k) { bad++; return; } gif.packet(p, k / 16); p += k; n -= k; left -= k; continue; }      /* the packets are read as a stream: they may be cut anywhere */
                if (op == 0x4A) { const u32 k = std::min(n, left); if (fill || k < 8) { while (n && left) { part[fill++] = *p++; n--; left--; if (fill == 8) { load(addr++, part, 1); fill = 0; if (left >= 8 && n >= 8) break; } } continue; } const u32 q = k / 8; load(addr, p, q); addr += q; p += q * 8; n -= q * 8; left -= q * 8; continue; }
                if (op >= 0x60) { const u32 es = esize(op); if (num_ == 0) { const u32 k = std::min(n, left); p += k; n -= k; left -= k; continue; }      /* filling up to 4 bytes */
                    if (fill || n < es) { while (n && fill < es) { part[fill++] = *p++; n--; left--; } if (fill < es) continue; fill = 0; one(part); num_--; continue; }
                    while (num_ && n >= es) { one(p); p += es; n -= es; left -= es; num_--; } continue; }
                while (n && left) { part[fill++] = *p++; n--; left--; } if (!left) { if (op == 0x20) memcpy(&mask, part, 4); else if (op == 0x30) memcpy(row, part, 16); else memcpy(col, part, 16); } continue;
            }
            if (n < 4) { bad++; return; } memcpy(&im, p, 2); cn = p[2]; op = p[3] & 0x7F; p += 4; n -= 4; fill = 0;
            if (op >= 0x60) { num_ = cn ? cn : 256; const u32 c = num_; if (wl_ > cl_) { num_ = cl_ * (c / wl_) + std::min<u32>(c % wl_, cl_); } left = (num_ * esize(op) + 3) & ~3u; addr = (im & 0x3FF) + (im >> 15 ? tops : 0); cyc = 0; done = c; if (unseen && holes) num_ = 0; continue; }
            switch (op) { case 0: case 6: case 7: case 0x10: case 0x11: case 0x13: break; case 1: cl_ = im & 255; wl_ = im >> 8; break; case 2: offset = im & 0x3FF; dbf = false; tops = base; break; case 3: base = im & 0x3FF; break; case 4: itops = im & 0x3FF; break; case 5: mode = im & 3; break; case 0x14: case 0x15: start(im); break; case 0x17: start(pc); break; case 0x20: left = 4; break; case 0x30: case 0x31: left = 16; break; case 0x4A: left = (cn ? cn : 256) * 8; addr = im; if (!unseen) holes = false; break; case 0x50: case 0x51: left = (im ? im : 65536) * 16; break; default: bad++; bad_op = 0x30000 | op; }
        }
    }
    static u32 esize(u32 op) { static const u8 W[16] = {4, 2, 1, 0, 8, 4, 2, 0, 12, 6, 3, 0, 16, 8, 4, 2}; return W[op & 15]; }
    void one(const u8* p)      /* one element of an UNPACK goes to its place */
    {
        u32 d[4]; const bool un = im >> 14 & 1; auto h = [&](int i) { u16 v; memcpy(&v, p + 2 * i, 2); return un ? (u32)v : (u32)(s32)(s16)v; }; auto w = [&](int i) { u32 v; memcpy(&v, p + 4 * i, 4); return v; }; auto b = [&](int i) { return un ? (u32)p[i] : (u32)(s32)(int8_t)p[i]; };
        switch (op & 15) { case 0: d[0] = d[1] = d[2] = d[3] = w(0); break; case 1: d[0] = d[1] = d[2] = d[3] = h(0); break; case 2: d[0] = d[1] = d[2] = d[3] = b(0); break; case 4: d[0] = d[2] = w(0); d[1] = d[3] = w(1); break; case 5: d[0] = d[2] = h(0); d[1] = d[3] = h(1); break; case 6: d[0] = d[2] = b(0); d[1] = d[3] = b(1); break; case 8: d[0] = w(0); d[1] = w(1); d[2] = w(2); d[3] = 0; break; case 9: d[0] = h(0); d[1] = h(1); d[2] = h(2); d[3] = 0; break; case 10: d[0] = b(0); d[1] = b(1); d[2] = b(2); d[3] = 0; break; case 12: memcpy(d, p, 16); break; case 13: for (int i = 0; i < 4; i++) d[i] = h(i); break; case 14: for (int i = 0; i < 4; i++) d[i] = b(i); break; default: { u16 v; memcpy(&v, p, 2); d[0] = (v & 31) << 3; d[1] = (v >> 5 & 31) << 3; d[2] = (v >> 10 & 31) << 3; d[3] = (v >> 15) << 7; } }
        put_one(d, true); if (cl_ > wl_) { if (cyc >= wl_) { addr += cl_ - wl_; cyc = 0; } } else if (wl_ > cl_) { if (cyc >= cl_) { const u32 z[4] = {}; while (cyc < wl_ && done) put_one(z, false); cyc = 0; } } else if (cyc >= wl_) cyc = 0;
    }
    void put_one(const u32* d, bool data)
    {
        V& m = mem[addr++ & 1023]; const u32 r = std::min<u32>(cyc, 3); if (!(op & 0x10) && data && !mode) memcpy(&m, d, 16); else for (int i = 0; i < 4; i++) { const u32 k = op & 0x10 ? mask >> (8 * r + 2 * i) & 3 : data ? 0 : 1; if (k == 0) { u32 v = d[i]; if (mode && (op & 15) != 15) { if (mode == 1) v += row[i]; else if (mode == 2) v = row[i] += v; else row[i] = v; } m.f[i] = num(v); } else if (k == 1) m.f[i] = num(row[i]); else if (k == 2) m.f[i] = num(col[r]); } cyc++; done--;
    }
};
}
