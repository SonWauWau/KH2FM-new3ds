/* PC: our vector unit (vu1.h) against the one of the emulator Play!: every register write to the graphics chip of recorded pictures, 3D and effects, in order.
 * usage: vutest GFX.bin GSLOG   (GSLOG=file build/play/kh2gfx GFX.bin OUT writes it) */
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <chrono>
#include "vu1.h"
#include "gif.h"
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;
struct W { u8 r; u64 v; u32 pic, src; }; static std::vector<W> mine; static u32 pic_, src_;
struct Sink { void reg(u32 r, u64 v) { mine.push_back({(u8)r, v, pic_, src_}); } void image(const u8*, u32 n) { mine.push_back({0xFF, n * 16, pic_, src_}); } }; typedef gs::Reader<Sink> R;
int main(int c, char** v)
{
    FILE* f = fopen(v[1], "rb"); if (!f || c < 3) return 2; Sink sink; R r1(sink), r3(sink); r1.empty_too = r3.empty_too = true; static vu::Unit<R> vu(r1); u32 h[8]; std::vector<u8> d; u32 nl = 0; double spent = 0; std::map<u32, u64> per;
    /* path 2 (direct) has its own stream state in the unit: the same reader is right, packets never overlap */
    while (fread(h, 4, 8, f) == 8) { pic_ = h[1]; src_ = h[2]; d.clear(); for (;;) { u32 p[6]; if (fread(p, 4, 6, f) != 6) return 1; if (p[5] == ~0u) break; if (h[2] == 1 && h[3] & 0x40) d.insert(d.end(), (u8*)(p + 3), (u8*)(p + 5)); const size_t o = d.size(); d.resize(o + 16 * p[5]); if (p[5] && fread(&d[o], 16, p[5], f) != p[5]) return 1; }
        if (h[2] == 1) { const u64 s0 = vu.steps; const auto t = std::chrono::steady_clock::now(); vu.feed(d.data(), d.size()); spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); per[pic_] += vu.steps - s0; nl++; } else if (h[2] == 2) r3.feed(r3.own, d.data(), d.size() / 16); }
    fclose(f); printf("%u lists, %llu vector unit steps, %.1f ns each; bad %u (%x), branch right after its number changed: %u\n", nl, (unsigned long long)vu.steps, spent * 1e9 / std::max<u64>(1, vu.steps), vu.bad, vu.bad_op, vu.hazard); for (auto& [p, n] : per) if (p > 100) printf("  picture %u: %llu steps\n", p, (unsigned long long)n);
    /* the emulator's writes */
    f = fopen(v[2], "rb"); if (!f) return 2; struct E { u8 r; u64 x; }; std::vector<E> his; u64 img = 0, myimg = 0; for (;;) { int r = fgetc(f); if (r == EOF) break; u64 x = 0; if (r == 0xFF) { u32 k; if (fread(&k, 4, 1, f) != 1) break; fseek(f, k, SEEK_CUR); img += k; continue; } if (fread(&x, 8, 1, f) != 1) break; if (r == 0x7F || r == 15) continue; his.push_back({(u8)r, x}); } fclose(f);
    { std::vector<W> k; for (auto& m : mine) { if (m.r == 0xFF) { myimg += m.v; continue; } if (m.r != 15) k.push_back(m); } mine.swap(k); }
    size_t i = 0, bad = 0, n = 0, close = 0; std::map<int, std::pair<u64, u64>> by;
    for (auto& e : his) { const int r = e.r; const u64 x = e.x; if (i >= mine.size()) { printf("ours ends early, at %zu\n", n); bad++; break; } const W& m = mine[i++]; n++; auto& b = by[r]; b.first++;
        bool same = m.r == r && m.v == x; if (!same && m.r == r) { if (r == 2) { float a[2], e[2]; memcpy(a, &m.v, 8); memcpy(e, &x, 8); same = std::fabs(a[0] - e[0]) <= 2e-5f * (std::fabs(e[0]) + 1e-6f) && std::fabs(a[1] - e[1]) <= 2e-5f * (std::fabs(e[1]) + 1e-6f); } else if (r == 1) { float a, e; const u32 p = m.v >> 32, q = x >> 32; memcpy(&a, &p, 4); memcpy(&e, &q, 4); same = (u32)m.v == (u32)x && (std::fabs(a - e) <= 2e-5f * std::fabs(e) || p == q); } else if (r == 4 || r == 12 || r == 5 || r == 13) { const int dx = std::abs((int)(m.v & 0xFFFF) - (int)(x & 0xFFFF)), dy = std::abs((int)(m.v >> 16 & 0xFFFF) - (int)(x >> 16 & 0xFFFF)); const long long dz = std::llabs((long long)(m.v >> 32 & 0xFFFFFF) - (long long)(x >> 32 & 0xFFFFFF)); same = dx <= 1 && dy <= 1 && dz <= 8; } if (same) close++; }
        if (!same) { b.second++; if (bad++ < 12) printf("differs: write %zu picture %u channel %u: ours %x %016llx, emulator %x %016llx\n", n, m.pic, m.src, m.r, (unsigned long long)m.v, r, (unsigned long long)x); if (m.r != r && bad > 200) { printf("out of step\n"); break; } } }
    printf("picture bytes: ours %llu, emulator %llu\n", (unsigned long long)myimg, (unsigned long long)img); printf("%zu writes compared, %zu ours left over; %zu differ, %zu only in the last digit\n", n, mine.size() - i, bad, close); for (auto& [r, b] : by) if (b.second) printf("  register %x: %llu of %llu\n", r, (unsigned long long)b.second, (unsigned long long)b.first); return bad != 0;
}
