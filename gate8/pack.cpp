/* pack.cpp: packs a file the way the game unpacks its files (kh2fs.decompress): written from the end, a key byte marks a repetition (distance 1..255, length 3..258).
   in: many times u32 size + bytes; out: many times u32 size (0 = does not get smaller) + bytes */
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
#include <algorithm>
typedef unsigned char u8; typedef unsigned u32;
static std::vector<u8> pack(const std::vector<u8>& s)
{
    const long n = s.size(); long c[256] = {}; for (u8 x : s) c[x]++; const u8 key = std::min_element(c, c + 256) - c; std::vector<u8> r; r.reserve(n);      /* r: read by the game from its end; built here in reading order */
    r.push_back(key); r.push_back(n); r.push_back(n >> 8); r.push_back(n >> 16); r.push_back(n >> 24);
    auto run = [&](long d, long& dist) { long best = 0; const long most = std::min<long>(258, d + 1); for (long k = 1; k <= 255 && d + k < n; k++) { if (best && (best > d || s[d - best] != s[d - best + k])) continue; long l = 0; while (l < most && s[d - l] == s[d - l + k]) l++; if (l > best) { best = l; dist = k; if (l == most) break; } } return best; };
    for (long d = n - 1; d >= 0;)
    {
        long k = 0, l = run(d, k); if (l > 3 && l < 40 && d) { long k2 = 0; if (run(d - 1, k2) > l + 1) l = 0; }
        if (l > 3) { r.push_back(key); r.push_back(k); r.push_back(l - 3); d -= l; } else { r.push_back(s[d]); if (s[d] == key) r.push_back(0); d--; }
    }
    std::reverse(r.begin(), r.end()); return r;
}
int main() { u32 n; while (fread(&n, 4, 1, stdin) == 1) { std::vector<u8> s(n); if (n && fread(s.data(), 1, n, stdin) != n) return 1; std::vector<u8> r; if (n > 4096) r = pack(s); if (r.size() + 2048 > n) r.clear(); const u32 z = r.size(); fwrite(&z, 4, 1, stdout); fwrite(r.data(), 1, z, stdout); fflush(stdout); } }
