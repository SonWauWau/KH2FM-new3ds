/* Pictures of a movie (rgb24, 320 x 200, from stdin) and its sound (file, 48000 stereo 16 bit) -> records for the app (stdout): 32000 bytes ETC1 in the order of the 3DS (tiles of 8 x 8, 40 a line), then the sound of the picture as IMA ADPCM. usage: etcenc SOUND.pcm */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <thread>
#include <vector>
#include <atomic>
typedef uint8_t u8; typedef int32_t s32; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16;
enum { W = 320, H = 200, PIC = W * H * 3, ETC = W * H / 2, SOUND = 1602, REC = 33792, BATCH = 128 };
static const s16 MOD[8][4] = {{2, 8, -2, -8}, {5, 17, -5, -17}, {9, 29, -9, -29}, {13, 42, -13, -42}, {18, 60, -18, -60}, {24, 80, -24, -80}, {33, 106, -33, -106}, {47, 183, -47, -183}};
struct Best { s32 err; int table; u8 idx[8]; };
static inline Best fit(const s16 px[3][8], const int b[3], s32 limit)
{
    Best r; r.err = limit; r.table = -1;
    for (int t = 0; t < 8; t++)
    {
        s32 e[4][8]; for (int m = 0; m < 4; m++) { s32* x = e[m]; for (int i = 0; i < 8; i++) x[i] = 0; for (int c = 0; c < 3; c++) { const s16 v = (s16)std::clamp(b[c] + MOD[t][m], 0, 255); static const s32 G[3] = {3, 6, 1}; for (int i = 0; i < 8; i++) { const s32 d = px[c][i] - v; x[i] += d * d * G[c]; } } }
        s32 s = 0; for (int i = 0; i < 8; i++) s += std::min(std::min(e[0][i], e[1][i]), std::min(e[2][i], e[3][i]));
        if (s < r.err) { r.err = s; r.table = t; for (int i = 0; i < 8; i++) { int k = 0; for (int m = 1; m < 4; m++) if (e[m][i] < e[k][i]) k = m; r.idx[i] = k; } }
    }
    return r;
}
static u64 block(const u8* p, int st)
{
    s16 all[3][16]; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) for (int c = 0; c < 3; c++) all[c][x * 4 + y] = p[y * st + x * 3 + c];      /* columns first, as in ETC1 */
    s32 best = 0x7FFFFFFF; u64 out = 0xFFFF0000ull;
    for (int flip = 0; flip < 2; flip++)
    {
        s16 px[2][3][8]; int at[2][8], avg[2][3]; int n[2] = {0, 0}; for (int i = 0; i < 16; i++) { const int s = flip ? (i & 3) >= 2 : i >= 8; at[s][n[s]] = i; for (int c = 0; c < 3; c++) px[s][c][n[s]] = all[c][i]; n[s]++; }
        for (int s = 0; s < 2; s++) for (int c = 0; c < 3; c++) { int v = 0; for (int i = 0; i < 8; i++) v += px[s][c][i]; avg[s][c] = v; }      /* times 8 */
        for (int diff = 1; diff >= 0; diff--)
        {
            const int top = diff ? 31 : 15; Best b[2]; int q[2][3]; s32 sum = 0; bool ok = true;
            for (int s = 0; s < 2 && ok; s++)
            {
                b[s].err = 0x7FFFFFFF; b[s].table = -1; const s32 limit = best - sum;
                for (int k = -1; k <= 1; k++) { int v[3], full[3]; bool fits = true; for (int c = 0; c < 3; c++) { v[c] = std::clamp((avg[s][c] * top + 1020) / 2040 + k, 0, top); full[c] = diff ? v[c] << 3 | v[c] >> 2 : v[c] * 17; if (diff && s) { const int d = v[c] - q[0][c]; if (d < -4 || d > 3) fits = false; } } if (!fits) continue; const Best x = fit(px[s], full, std::min(limit, b[s].err)); if (x.table >= 0) { b[s] = x; memcpy(q[s], v, sizeof(v)); } }
                if (b[s].table < 0) ok = false; else sum += b[s].err;
            }
            if (!ok || sum >= best) continue; best = sum; u32 hi, lo = 0;
            if (diff) hi = q[0][0] << 27 | ((q[1][0] - q[0][0]) & 7) << 24 | q[0][1] << 19 | ((q[1][1] - q[0][1]) & 7) << 16 | q[0][2] << 11 | ((q[1][2] - q[0][2]) & 7) << 8; else hi = q[0][0] << 28 | q[1][0] << 24 | q[0][1] << 20 | q[1][1] << 16 | q[0][2] << 12 | q[1][2] << 8;
            hi |= b[0].table << 5 | b[1].table << 2 | diff << 1 | flip; for (int s = 0; s < 2; s++) for (int i = 0; i < 8; i++) lo |= (b[s].idx[i] & 1) << at[s][i] | (b[s].idx[i] >> 1) << (at[s][i] + 16); out = (u64)hi << 32 | lo;
        }
    }
    return out;
}
static void picture(const u8* p, u8* to) { u64* o = (u64*)to; for (int ty = 0; ty < H; ty += 8) for (int tx = 0; tx < W; tx += 8) for (int k = 0; k < 4; k++) *o++ = block(p + (ty + (k >> 1) * 4) * W * 3 + (tx + (k & 1) * 4) * 3, W * 3); }
static const int STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767}; static const int IX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
struct Ima { int p = 0, i = 0; int code(int v) { const int s = STEP[i]; int d = v - p, c = 0; if (d < 0) c = 8, d = -d; int e = s >> 3; if (d >= s) c |= 4, d -= s, e += s; if (d >= s >> 1) c |= 2, d -= s >> 1, e += s >> 1; if (d >= s >> 2) c |= 1, e += s >> 2; p = std::clamp(c & 8 ? p - e : p + e, -32768, 32767); i = std::clamp(i + IX[c & 7], 0, 88); return c; } };
int main(int, char** a)
{
    std::vector<s16> snd; if (FILE* f = fopen(a[1], "rb")) { fseek(f, 0, SEEK_END); snd.resize(ftell(f) / 2); rewind(f); if (fread(snd.data(), 2, snd.size(), f) != snd.size()) return 1; fclose(f); }
    std::vector<u8> in((size_t)PIC * BATCH), out((size_t)REC * BATCH); Ima ch[2]; long pic = 0; bool end = false;
    while (!end)
    {
        const size_t n = fread(in.data(), 1, in.size(), stdin) / PIC; end = n < BATCH; std::fill(out.begin(), out.end(), 0); std::atomic<size_t> next{0}; std::vector<std::thread> t; for (int i = 0; i < 16; i++) t.emplace_back([&] { size_t k; while ((k = next++) < n) picture(&in[k * PIC], &out[k * REC]); }); for (auto& x : t) x.join();
        for (size_t k = 0; k < n; k++, pic++) { u8* o = &out[k * REC + ETC]; for (int c = 0; c < 2; c++) { const s16 h[2] = {(s16)ch[c].p, (s16)ch[c].i}; memcpy(o + 4 * c, h, 4); } o += 8; const long s0 = pic * 8008 / 5, s1 = (pic + 1) * 8008 / 5; for (long s = s0; s < s1; s++) { const int l = (size_t)s * 2 + 1 < snd.size() ? snd[s * 2] : 0, r = (size_t)s * 2 + 1 < snd.size() ? snd[s * 2 + 1] : 0; const int x = ch[0].code(l), y = ch[1].code(r); *o++ = x | y << 4; } }
        if (fwrite(out.data(), REC, n, stdout) != n) return 1;
    }
    fprintf(stderr, "%ld pictures\n", pic); return 0;
}
