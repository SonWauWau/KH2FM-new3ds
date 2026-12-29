/* Every form of instruction the game uses, alone, in the emulator Play! against my own description of the processor (tools/ops_ref.h, written from memory: here is the second opinion on it).
 * kh2ops build/play/ops.txt [runs]: the list has "name word" per line (ops.sh) */
#include "../../tools/ops_ref.h"
#include "core.h"
#include <fenv.h>
#include <xmmintrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <array>
#include <map>
#include <string>
#include <vector>
u8 mem[1 << 16]; Wr wa[8], wb[8]; int na, nb; static u32 rs = 7; static u32 rnd() { return (rs = rs * 1664525u + 1013904223u) >> 8; } static bool plain;
static u32 flt() { u32 k = rnd() % 16; if (k == 0) return 0; if (k == 1) return 0x3F800000u; return (rnd() & 1) << 31 | (plain ? 117 + rnd() % 22 : 97 + rnd() % 60) << 23 | rnd() & 0x7FFFFF; }
static u32 num() { const u32 k = rnd() % 8; return k == 0 ? 0 : k == 1 ? rnd() % 20 : k == 2 ? -(rnd() % 20) : k == 3 ? 0x7FFFFFFF + rnd() % 3 : k == 4 ? flt() : rnd() << 12 ^ rnd(); }
static u32 none(u32) { return 0; } static void nothing(u32, u32) {}
static bool same(u32 a, u32 b) { if ((a & 0x7FFFFFFF) == 0x7FFFFFFF) a -= 0x800000; if ((b & 0x7FFFFFFF) == 0x7FFFFFFF) b -= 0x800000; return a == b; }      /* the largest number: 7FFFFFFF on the PS2, 7F7FFFFF in the emulator and in our code */
int main(int c, char** v)
{
    std::vector<std::pair<std::string, u32>> L; FILE* f = fopen(v[1], "r"); char n[100]; u32 w; while (fscanf(f, "%99s %x", n, &w) == 2) L.push_back({n, w}); const int runs = c > 2 ? atoi(v[2]) : 300;
    u8* ram = (u8*)mmap((void*)0x68000000, 0x2000000 + 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0); core_init(ram, none, nothing); fesetround(FE_TOWARDZERO); _mm_setcsr(_mm_getcsr() | 0xE040);
    enum { CODE = 0x100000, DATA = 0x800000 }; u32* R = (u32*)ram;
    for (size_t i = 0; i < L.size(); i++) { u32* p = R + (CODE + i * 32) / 4; p[0] = L[i].second; p[1] = 0; p[2] = 0x4A0003BF; p[3] = 0x485A9000; p[4] = 0x485B8800; p[5] = 0; p[6] = 12; p[7] = 0; }      /* vwaitq, cfc2 $26 clip flags, cfc2 $27 mac flags, stop */
    std::map<std::string, std::array<long, 4>> C; std::map<std::string, std::string> ex;
    for (size_t i = 0; i < L.size(); i++) for (int run = 0; run < runs; run++) {
        const u32 w = L[i].second; const int op = w >> 26, a_ = w >> 21 & 31, b_ = w >> 16 & 31, d_ = w >> 11 & 31; auto& K = C[L[i].first]; plain = run & 1; rs = i * 7919 + run * 104729 + 1; rnd(); Ref r{}; CoreRegs k{};
        for (int j = 1; j < 32; j++) for (int q = 0; q < 4; q++) r.r[j].w[q] = num(); if (rnd() % 3) for (int j = 1; j < 32; j++) r.r[j].d[0] = (s64)r.r[j].s[0];
        for (int j = 0; j < 32; j++) { r.f[j] = op == 17 && a_ == 20 ? num() : flt(); for (int q = 0; q < 4; q++) r.vf[j][q] = op == 18 && (w & 63) >= 60 && ((w >> 4 & 0x7C) | (w & 3)) >> 2 == 4 ? num() : flt(); } r.vf[0][0] = r.vf[0][1] = r.vf[0][2] = 0; r.vf[0][3] = 0x3F800000;
        for (u32& x : r.va) x = flt(); r.acc = flt(); r.q = flt(); r.cc = rnd() & 1; r.sa = (rnd() & 15) * 8; r.hi.d[0] = (s64)(s32)num(); r.hi.d[1] = (s64)(s32)num(); r.lo.d[0] = (s64)(s32)num(); r.lo.d[1] = (s64)(s32)num(); if (run % 3 == 0) for (int j = 0; j < 4; j++) r.hi.w[j] = num(), r.lo.w[j] = num();      /* halves that do not belong together: only so pmfhl.sh shows the emulator's mistake */
        r.clip = rnd(); r.rr = 0x3F800000 | rnd() & 0x7FFFFF;
        const bool ls = op >= 26 && op != 28 && op != 29; const u32 im = (s32)(s16)w; if (ls && a_) { const int al_ = op == 30 || op == 31 || op == 54 || op == 62 ? 16 : op == 55 || op == 63 ? 8 : op == 35 || op == 39 || op == 43 || op == 49 || op == 57 ? 4 : op == 33 || op == 37 || op == 41 ? 2 : 1; r.r[a_].d[0] = DATA + 0x100 + rnd() % 0xFE00 / al_ * al_ - im; }
        for (u32 j = 0; j < sizeof(mem); j += 4) if (ls && (j & 0xFFF0) == ((r.r[a_].w[0] + im) & 0xFFF0) || !run) { const u32 x = num(); memcpy(mem + j, &x, 4); } memcpy(ram + DATA, mem, sizeof(mem));
        k.pc = CODE + i * 32; for (int j = 0; j < 32; j++) { k.r[j][0] = r.r[j].d[0]; k.r[j][1] = r.r[j].d[1]; k.f[j] = r.f[j]; memcpy(k.vf[j], r.vf[j], 16); } k.hi = r.hi.d[0]; k.hi1 = r.hi.d[1]; k.lo = r.lo.d[0]; k.lo1 = r.lo.d[1]; k.sa = r.sa; k.fa = r.acc; k.cc = r.cc; memcpy(k.acc, r.va, 16); k.q = r.q; k.rr = r.rr; k.clip = r.clip;
        na = 0; if (ls && !a_ || !ref(r, w) || r.trap) { K[3]++; continue; } core_set(k); u32 at; if (core_run(100000, &at) != 1 || at != CODE + i * 32 + 24) { K[2]++; continue; } core_get(k); K[0]++;
        char m[200] = ""; auto say = [&](const char* what, int n, unsigned long long is, unsigned long long want) { if (!*m) sprintf(m, "%08x: %s%d emulator %llx, mine %llx", w, what, n, is, want); };
        for (int j = 1; j < 32; j++) if (j != 26 && j != 27) { if (k.r[j][0] != r.r[j].d[0]) say("$", j, k.r[j][0], r.r[j].d[0]); if (k.r[j][1] != r.r[j].d[1]) say("upper half of $", j, k.r[j][1], r.r[j].d[1]); }
        for (int j = 0; j < 32; j++) { if (!same(k.f[j], r.f[j])) say("f", j, k.f[j], r.f[j]); for (int q = 0; q < 4; q++) if (!same(k.vf[j][q], r.vf[j][q])) say("vf*10+lane ", j * 10 + q, k.vf[j][q], r.vf[j][q]); } for (int q = 0; q < 4; q++) if (!same(k.acc[q], r.va[q])) say("acc", q, k.acc[q], r.va[q]);
        if (!same(k.fa, r.acc)) say("facc", 0, k.fa, r.acc); if (!same(k.q, r.q)) say("q", 0, k.q, r.q); if (k.cc != r.cc) say("condition", 0, k.cc, r.cc); if (k.hi != r.hi.d[0]) say("hi", 0, k.hi, r.hi.d[0]); if (k.lo != r.lo.d[0]) say("lo", 0, k.lo, r.lo.d[0]); if (k.hi1 != r.hi.d[1]) say("hi", 1, k.hi1, r.hi.d[1]); if (k.lo1 != r.lo.d[1]) say("lo", 1, k.lo1, r.lo.d[1]);
        if (k.sa != r.sa) say("sa", 0, k.sa, r.sa); if ((k.rr & 0x7FFFFF) != (r.rr & 0x7FFFFF)) say("random", 0, k.rr, r.rr); if (op == 18 && (w & 0x7FF) == 0x1FF && (((u32)k.r[26][0] ^ r.clip) & 0x3F)) say("clip", 0, k.r[26][0], r.clip);
        for (int j = 0; j < na; j++) for (u32 b = 0; b < wa[j].n; b++) mem[(wa[j].a + b) & 0xFFFF] = (u8)(wa[j].v[b >> 3] >> 8 * (b & 7)); if (na && memcmp(mem, ram + DATA, sizeof(mem))) say("memory", 0, 0, 0);
        if (*m) { K[1]++; if (ex[L[i].first].empty()) ex[L[i].first] = m; }
    }
    int forms = 0, clean = 0; for (auto& [n, K] : C) if (K[0]) { forms++; if (!K[1]) clean++; else printf("%-14s %6ld of %6ld differ   %s\n", n.c_str(), K[1], K[0], ex[n].c_str()); }
    printf("%d forms compared, %d without any difference; not compared:", forms, clean); for (auto& [n, K] : C) if (!K[0]) printf(" %s", n.c_str()); puts(""); return 0;
}
