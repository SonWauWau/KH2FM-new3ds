/* runs every text and the reference with the same registers; for tools/ops_test.py */
#include <stdio.h>
#include <stdlib.h>
#include <fenv.h>
#include <map>
#include <string>
#include <vector>
u8 mem[1 << 16]; Wr wa[8], wb[8]; int na, nb; static u64 seed = 1;
static u32 rnd() { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed >> 16; }
static u32 rfloat(int wild) { const u32 k = rnd() % 16; if (k == 0) return rnd() & 0x80000000u; if (k == 1) { static const float s[] = {1, -1, 2, 0.5f, 255, 256, -256, 65536}; u32 b; memcpy(&b, &s[rnd() & 7], 4); return b; }
    if (wild && k < 8) return k < 5 ? rnd() | 0x7F800000u : rnd() & 0x807FFFFFu; return (rnd() & 0x807FFFFFu) | (100 + rnd() % 54) << 23; }
static u64 rint_() { const u32 k = rnd() % 12; static const u64 s[] = {0, 1, ~0ull, 0x7FFFFFFF, 0xFFFFFFFF80000000ull, 2, 0x7FFF7FFF7FFF7FFFull, 0x8000800080008000ull}; if (k < 3) return s[rnd() & 7]; if (k < 6) return (s64)(s32)rnd(); if (k == 6) return rnd() & 0xFF; if (k == 7) return (s64)(s16)rnd(); return (u64)rnd() << 32 | rnd(); }
static bool near_(u32 a, u32 b) { if (a == b) return true; if (((a | b) & 0x7F800000u) == 0) return true; if (((a ^ b) & 0x80000000u) == 0 && (a & 0x7FFFFFFF) >= 0x7F7FFFFF && (b & 0x7FFFFFFF) >= 0x7F7FFFFF) return true; return abs((s32)(a - b)) <= 2; }
int main(int argc, char** argv)
{
    const int runs = atoi(argv[1]); fesetround(FE_TOWARDZERO); _mm_setcsr(_mm_getcsr() | 0xE040);
    struct Res { long n = 0, bad = 0, flags = 0, wild = 0, wildbad = 0; std::string first, firstw; bool no = false; }; std::map<std::string, Res> M; static R5900Context c;
    for (int t = 0; t < ntab; t++) for (int s = 0; s < runs; s++) {
        const E& e = tab[t]; Res& r = M[e.name]; const bool wild = s >= runs * 2 / 3; Ref a, k; memset(&a, 0, sizeof a); memset((void*)&c, 0, sizeof c); for (auto& b : mem) if (s % 16 == 0) b = rnd();
        for (int i = 1; i < 32; i++) for (int j = 0; j < 2; j++) a.r[i].d[j] = rint_(); a.hi.d[0] = rint_(); a.hi.d[1] = rint_(); a.lo.d[0] = rint_(); a.lo.d[1] = rint_(); a.sa = (rnd() & 15) * 8;
        const bool ints = !strncmp(e.name, "vitof", 5) || !strncmp(e.name, "cvt.s", 5); auto fl_ = [&] { return ints ? (u32)rint_() : rfloat(wild); };
        for (int i = 0; i < 32; i++) { a.f[i] = fl_(); for (int j = 0; j < 4; j++) a.vf[i][j] = i ? fl_() : j == 3 ? 0x3F800000u : 0; } a.acc = rfloat(wild); for (int j = 0; j < 4; j++) a.va[j] = rfloat(wild); a.q = rfloat(wild); a.i = rfloat(wild); a.cc = rnd() & 1; a.clip = rnd() & 0xFFFFFF; for (int i = 1; i < 16; i++) a.vi[i] = rnd() & 0xFFFF;
        a.mac = rnd() & 0xFFFF; a.stat = rnd() & 0xFFF; const u32 rr = a.rr = 0x3F800000u | (rnd() & 0x7FFFFF); (void)rr;
        for (int i = 0; i < 32; i++) { memcpy(&c.r[i], &a.r[i], 16); memcpy(&c.f[i], &a.f[i], 4); memcpy(&c.vu0_vf[i], a.vf[i], 16); } for (int i = 0; i < 16; i++) c.vi[i] = a.vi[i];
        c.hi = a.hi.d[0]; c.hi1 = a.hi.d[1]; c.lo = a.lo.d[0]; c.lo1 = a.lo.d[1]; c.sa = a.sa; memcpy(&c.f_acc, &a.acc, 4); memcpy(&c.vu0_acc, a.va, 16); memcpy(&c.vu0_q, &a.q, 4); memcpy(&c.vu0_i, &a.i, 4); c.fcr31 = a.cc << 23; c.vu0_clip_flags = a.clip; c.vu0_mac_flags = a.mac; c.vu0_status = a.stat;
        na = 0; if (!ref(a, e.w)) { r.no = true; r.first = e.where; break; } memcpy(wb, wa, sizeof wa); nb = na; na = 0; trap = false; e.f(0, &c, 0);
        char m[200] = ""; auto say = [&](const char* w, int i, u64 got, u64 want) { if (!*m) snprintf(m, sizeof m, "%s%d is %llx, right is %llx", w, i, (unsigned long long)got, (unsigned long long)want); };
        if (trap != a.trap) say("trap", 0, trap, a.trap);
        else if (!trap) {
            for (int i = 1; i < 32; i++) { u64 x[2]; memcpy(x, &c.r[i], 16); for (int j = 0; j < 2; j++) if (x[j] != a.r[i].d[j]) say(j ? "high half of r" : "r", i, x[j], a.r[i].d[j]); }
            if (c.hi != a.hi.d[0]) say("hi", 0, c.hi, a.hi.d[0]); if (c.hi1 != a.hi.d[1]) say("hi", 1, c.hi1, a.hi.d[1]); if (c.lo != a.lo.d[0]) say("lo", 0, c.lo, a.lo.d[0]); if (c.lo1 != a.lo.d[1]) say("lo", 1, c.lo1, a.lo.d[1]); if ((c.sa ^ a.sa) & 0x7F) say("sa", 0, c.sa, a.sa);
            auto F = [&](const char* w, int i, const void* p, u32 want) { u32 x; memcpy(&x, p, 4); if (!near_(x, want)) say(w, i, x, want); };
            for (int i = 0; i < 32; i++) F("f", i, &c.f[i], a.f[i]); F("acc", 0, &c.f_acc, a.acc); for (int i = 0; i < 128; i++) F("vf (4 to each) ", i, (float*)&c.vu0_vf[0] + i, a.vf[i / 4][i % 4]); for (int i = 0; i < 4; i++) F("vacc", i, (float*)&c.vu0_acc + i, a.va[i]); F("q", 0, &c.vu0_q, a.q); F("i", 0, &c.vu0_i, a.i);
            if ((c.fcr31 >> 23 & 1) != a.cc) say("condition", 0, c.fcr31 >> 23 & 1, a.cc); if (c.vu0_clip_flags != a.clip) say("clip", 0, c.vu0_clip_flags, a.clip); for (int i = 1; i < 16; i++) if (c.vi[i] != a.vi[i]) say("vi", i, c.vi[i], a.vi[i]);
            if (na != nb) say("writes", 0, na, nb); else for (int i = 0; i < na; i++) if (!(wa[i] == wb[i]) && !(wa[i].n == 4 && wa[i].a == wb[i].a && e.name[0] == 's' && e.name[2] == 'c' && near_(wa[i].v[0], wb[i].v[0]))) say("write to ", wa[i].a, wa[i].v[0], wb[i].v[0]);
        }
        if (!trap && ((c.vu0_mac_flags ^ a.mac) & e.fm)) say("MAC flags", 0, c.vu0_mac_flags & e.fm, a.mac & e.fm); if (!trap && ((c.vu0_status ^ a.stat) & e.fs)) say("status", 0, c.vu0_status & e.fs, a.stat & e.fs); (wild ? r.wild : r.n)++; if (*m) { (wild ? r.wildbad : r.bad)++; std::string& f = wild ? r.firstw : r.first; if (f.empty()) f = std::string(e.where) + ": " + m; }
        else if (c.vu0_mac_flags != a.mac || (c.vu0_status & 0xFFF) != a.stat) r.flags++;
    }
    int ok = 0; std::string fs; for (auto& [n, r] : M) if (r.no) printf("NO REFERENCE %s (%s)\n", n.c_str(), r.first.c_str()); else if (r.bad) printf("WRONG %-14s %5.1f%%  %s\n", n.c_str(), 100. * r.bad / r.n, r.first.c_str()); else ok++;
    printf("%d forms right with ordinary numbers\n", ok); for (auto& [n, r] : M) if (!r.no && !r.bad && r.wildbad) printf("extreme numbers only: %-10s %5.1f%%  %s\n", n.c_str(), 100. * r.wildbad / r.wild, r.firstw.c_str());
    for (auto& [n, r] : M) if (r.flags) fs += n + " "; printf("flags of the vector unit not set: %s\n", fs.c_str());
}
