/* Packets for the PS2's graphics chip, taken apart: sink.reg(register, value) for every write, sink.image(data, count of 16 bytes) for pictures that are copied into the chip's memory. A packet may arrive in pieces */
#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
namespace gs {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
struct Path { u32 image = 0, loops = 0, nr = 0, k = 0, fl = 0; u64 regs = 0; u32 q = 0x3F800000; };
template <class S> struct Reader
{
    S& s; Path own; bool empty_too = false;      /* only for comparing: the emulator Play! writes the shape of an empty packet, the real chip ignores it */
    Reader(S& x) : s(x) {}
    void packet(const u8* p, u32 qw) { feed(own, p, qw); }
    void feed(Path& t, const u8* p, u32 qw)
    {
        while (qw)
        {
            if (t.image) { const u32 n = std::min(t.image, qw); s.image(p, n); t.image -= n; qw -= n; p += n * 16; continue; }
            u64 a, b; memcpy(&a, p, 8); memcpy(&b, p + 8, 8); p += 16; qw--;
            if (!t.loops) { const u32 n = a & 0x7FFF; t.fl = a >> 58 & 3; t.nr = (a >> 60 & 15) ? (u32)(a >> 60 & 15) : 16; t.regs = b; t.k = 0; if (!n) { if (empty_too && t.fl == 0 && a >> 46 & 1) s.reg(0, a >> 47 & 0x7FF); continue; } if (t.fl >= 2) { t.image = n; continue; } if (t.fl == 0 && a >> 46 & 1) s.reg(0, a >> 47 & 0x7FF); t.loops = n; t.q = 0x3F800000; if constexpr (requires { s.strip(p, 1u, true); }) if (t.fl == 0) { const u32 done = many(t, p, qw); p += done * 16; qw -= done; } continue; }
            if (t.fl == 1) { for (int i = 0; i < 2 && t.loops; i++) { const u32 r = t.regs >> (4 * t.k) & 15; if (r != 15) s.reg(r, i ? b : a); step(t); } continue; }
            const u32 r = t.regs >> (4 * t.k) & 15; step(t);
            switch (r) {
                case 14: s.reg(b & 0x7F, a); break; case 15: break; case 0: s.reg(0, a & 0x7FF); break;
                case 1: s.reg(1, (a & 255) | (a >> 32 & 255) << 8 | (b & 255) << 16 | (b >> 32 & 255) << 24 | (u64)t.q << 32); break; case 2: t.q = (u32)b; s.reg(2, a); break; case 3: s.reg(3, (a & 0x3FFF) | (a >> 32 & 0x3FFF) << 16); break;
                case 4: s.reg(b >> 47 & 1 ? 12 : 4, (a & 0xFFFF) | (a >> 32 & 0xFFFF) << 16 | (b >> 4 & 0xFFFFFF) << 32 | (b >> 36 & 255) << 56); break; case 5: s.reg(b >> 47 & 1 ? 13 : 5, (a & 0xFFFF) | (a >> 32 & 0xFFFF) << 16 | (b & 0xFFFFFFFF) << 32); break;
                case 10: s.reg(10, (b >> 36 & 255) << 56); break; default: s.reg(r, a); }
        }
    }
    /* corners of a strip in the usual order (texture, colour, place; or colour, place), a whole packet at once if the sink wants that. Gives back how many 16 bytes were used */
    u32 many(Path& t, const u8* p, u32 qw)
    {
        u32 per; const u64 m = t.nr == 16 ? ~0ull : (1ull << 4 * t.nr) - 1, g = t.regs & m; if (!(t.nr % 3) && g == (0x412412412412412ull & m)) per = 3; else if (!(t.nr & 1) && g == (0x4141414141414141ull & m)) per = 2; else return 0;
        const u32 each = t.nr / per, loops = std::min(t.loops, qw / t.nr), n = loops * each; if (n < 3 || !s.strip(p, n, per == 3)) return 0; if (per == 3) memcpy(&t.q, p + (n - 1) * 48 + 8, 4); t.loops -= loops; return loops * t.nr;
    }
    static void step(Path& t) { if (++t.k == t.nr) { t.k = 0; t.loops--; } }
};
}
