/* Another language beside the disc: a file with the changed files of the game (german.bin, made by gate8/german.py), and its list (german.idx). It begins with the game's index (KH2.IDX), changed: the files of the other language have places
   behind the end of the disc, from sector `base` on. Nothing on the disc changes; without the list the game is the original */
#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>
#include <array>
#include <algorithm>
struct Lang
{
    uint32_t base = 0, idx = 0, isz = 0; std::vector<std::array<uint32_t, 2>> moved;      /* moved: first sector now, first sector of the same file on the disc */
    bool load(const char* name)
    {
        FILE* f = fopen(name, "rb"); if (!f) return false; uint32_t h[5]; bool ok = fread(h, 4, 5, f) == 5 && h[0] == 0x4C32484B && h[4] < 20000; if (ok) { moved.resize(h[4]); ok = fread(moved.data(), 8, h[4], f) == h[4]; } fclose(f);
        if (ok) base = h[1], idx = h[2], isz = h[3]; else moved.clear(); return ok;
    }
    /* n bytes from byte `at` on: how many of them lie together, and if they are in the language file (mine: from byte `place` on) */
    uint64_t part(uint64_t at, uint64_t n, bool& mine, uint64_t& place) const
    {
        mine = false; place = at; if (!base) return n; const uint64_t a = idx * 2048ull, b = a + isz * 2048ull, v = base * 2048ull;
        if (at >= v) { mine = true; place = at - v; return n; } if (at >= a && at < b) { mine = true; place = at - a; return std::min(n, b - at); }
        return std::min(n, (at < a ? a : v) - at);
    }
    /* where the disc has the file that begins in this sector: the converted models are listed by that */
    uint32_t home(uint32_t lsn) const { if (!base || lsn < base) return lsn; auto i = std::lower_bound(moved.begin(), moved.end(), lsn, [](const std::array<uint32_t, 2>& m, uint32_t v) { return m[0] < v; }); return i != moved.end() && (*i)[0] == lsn ? (*i)[1] : lsn; }
};
extern Lang lang;
