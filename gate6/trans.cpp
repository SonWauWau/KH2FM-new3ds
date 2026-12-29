/* kh2trans GFX RAM PICTURE OUT.ppm PACK...: translates the list of a picture and draws the result with a plain software renderer (only what the 3DS would get). TEXT=1: the draws as text */
#include <algorithm>
#include "lists.h"
#include <cmath>
#include <map>
#include <cstdlib>
using namespace lists;
static std::vector<u8> ram; static const u8* mem(u32 a) { a &= 0x1FFFFFFF; return a + 64 <= ram.size() ? ram.data() + a : nullptr; }
static std::vector<u8> read(const char* n) { std::vector<u8> v; if (FILE* f = fopen(n, "rb")) { fseek(f, 0, SEEK_END); v.resize(ftell(f)); rewind(f); if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear(); fclose(f); } return v; }
struct Image { int w, h; std::vector<u8> d; };
static void etc1(u64 b, u8* o, int stride)       /* 4 x 4 points; the 3DS keeps the block as one little endian number */
{
    static const int T[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}}; const bool diff = b >> 33 & 1, flip = b >> 32 & 1; int c[2][3];
    for (int k = 0; k < 3; k++) { const int s = 56 - 8 * k; if (diff) { const int a = b >> (s + 3) & 31; int e = b >> s & 7; if (e > 3) e -= 8; const int q = a + e; c[0][k] = a << 3 | a >> 2; c[1][k] = (q << 3 | (q & 31) >> 2) & 255; } else { const int a = b >> (s + 4) & 15, e = b >> s & 15; c[0][k] = a * 17; c[1][k] = e * 17; } }
    const int t[2] = {(int)(b >> 37 & 7), (int)(b >> 34 & 7)}; for (int x = 0; x < 4; x++) for (int y = 0; y < 4; y++) { const int i = x * 4 + y, h = flip ? y >= 2 : x >= 2, m = T[t[h]][b >> i & 1] * (b >> (16 + i) & 1 ? -1 : 1); u8* p = o + y * stride + x * 4; for (int k = 0; k < 3; k++) p[k] = std::clamp(c[h][k] + m, 0, 255); }
}
static Image decode(const Tex& t, const u8* d)
{
    Image im{t.w, t.h, std::vector<u8>(t.w * t.h * 4, 255)}; const int st = t.w * 4;
    for (int ty = 0; ty < t.h; ty += 8) for (int tx = 0; tx < t.w; tx += 8)
        if (t.format == 12 || t.format == 13) for (int k = 0; k < 4; k++) { u8* o = &im.d[(ty + (k >> 1) * 4) * st + (tx + (k & 1) * 4) * 4]; u64 a = ~0ull, b; if (t.format == 13) { memcpy(&a, d, 8); d += 8; } memcpy(&b, d, 8); d += 8; etc1(b, o, st); for (int x = 0; x < 4; x++) for (int y = 0; y < 4; y++) o[y * st + x * 4 + 3] = (a >> (4 * (x * 4 + y)) & 15) * 17; }
        else for (int k = 0; k < 64; k++) { const int x = (k & 1) | (k >> 1 & 2) | (k >> 2 & 4), y = (k >> 1 & 1) | (k >> 2 & 2) | (k >> 3 & 4); u8* o = &im.d[(ty + y) * st + (tx + x) * 4]; if (t.format == 0) { o[0] = d[3]; o[1] = d[2]; o[2] = d[1]; o[3] = d[0]; d += 4; } else if (t.format == 4) { const u16 v = d[0] | d[1] << 8; d += 2; for (int q = 0; q < 4; q++) o[q] = (v >> (12 - 4 * q) & 15) * 17; } else { fprintf(stderr, "texture format %d\n", t.format); exit(1); } }
    return im;
}
static int W = 512, H = 416; static float zb[416][512]; static float fb[416][512][3];      /* SMALL=1: 320 x 240, every point where the 3DS takes it */
struct V { float x, y, z, w, u, v, c[4], f; };
static int drawn = 0, tested = 0; static FILE* geo = nullptr;
static V mix(const V& a, const V& b, float k) { V r; const float* p = &a.x; const float* q = &b.x; float* o = &r.x; for (int i = 0; i < 11; i++) o[i] = p[i] + (q[i] - p[i]) * k; return r; }
static float bias = 0; static void tri(const V* t, const std::vector<Image>& lv, const Tex& tx, const State& s, int cull)
{
    /* everything nearer than the front plane is cut off */
    V a[4]; int n = 0; const float N = 8; for (int i = 0; i < 3; i++) { const V &p = t[i], &q = t[(i + 1) % 3]; if (p.w >= N) a[n++] = p; if ((p.w >= N) != (q.w >= N)) a[n++] = mix(p, q, (N - p.w) / (q.w - p.w)); }
    const float ox = (s.xyoffset & 0xFFFF) / 16.f, oy = (s.xyoffset >> 32 & 0xFFFF) / 16.f; const u32 at = s.test & 1 ? s.test >> 1 & 7 : 1, ref = s.test >> 4 & 0xFF, zt = s.test >> 17 & 3, al = s.alpha & 0xFF; const bool zw = !(s.zbuf >> 32 & 1); const float fc[3] = {(float)(s.fogcol & 255), (float)(s.fogcol >> 8 & 255), (float)(s.fogcol >> 16 & 255)};
    for (int k = 1; k + 1 < n; k++)
    {
        const V* p[3] = {&a[0], &a[k], &a[k + 1]}; double X[3], Y[3], iw[3]; for (int i = 0; i < 3; i++) { iw[i] = 1 / p[i]->w; X[i] = std::floor(p[i]->x * iw[i] * 16) / 16 - ox; Y[i] = std::floor(p[i]->y * iw[i] * 16) / 16 - oy; if (W != 512) { X[i] = (p[i]->x * iw[i] - ox + .5) * W / 512 - .5; Y[i] = (p[i]->y * iw[i] - oy + .5) * H / 416 - .5; } }
        const double A = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); tested++; if (A == 0 || (cull && A > 0)) continue; drawn++;
        if (geo && n == 3) { const int g[8] = {(int)((X[0] + ox) * 16), (int)((Y[0] + oy) * 16), (int)((X[1] + ox) * 16), (int)((Y[1] + oy) * 16), (int)((X[2] + ox) * 16), (int)((Y[2] + oy) * 16), 0, 0xD8}; fwrite(g, 4, 8, geo); }
        const int x0 = std::max(0, (int)std::ceil(std::min({X[0], X[1], X[2]}))), x1 = std::min(W - 1, (int)std::floor(std::max({X[0], X[1], X[2]}))), y0 = std::max(0, (int)std::ceil(std::min({Y[0], Y[1], Y[2]}))), y1 = std::min(H - 1, (int)std::floor(std::max({Y[0], Y[1], Y[2]})));
        auto edge = [&](int i, int j, double x, double y) { const double e = ((X[j] - X[i]) * (y - Y[i]) - (Y[j] - Y[i]) * (x - X[i])) / A; if (e > 0) return e; if (e < 0) return -1.; const double dx = (X[j] - X[i]) * (A > 0 ? 1 : -1), dy = (Y[j] - Y[i]) * (A > 0 ? 1 : -1); return dy < 0 || (dy == 0 && dx > 0) ? 0. : -1.; };
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
        {
            const double w0 = edge(1, 2, x, y), w1 = edge(2, 0, x, y), w2 = edge(0, 1, x, y); if (w0 < 0 || w1 < 0 || w2 < 0) continue; const float z = w0 * p[0]->z * iw[0] + w1 * p[1]->z * iw[1] + w2 * p[2]->z * iw[2]; if (zt == 2 ? z < zb[y][x] : zt == 3 ? z <= zb[y][x] : zt == 0) continue;
            const double q0 = w0 * iw[0], q1 = w1 * iw[1], q2 = w2 * iw[2], q = 1 / (q0 + q1 + q2); auto I = [&](float V::*m) { return (float)((q0 * (p[0]->*m) + q1 * (p[1]->*m) + q2 * (p[2]->*m)) * q); }; auto L = [&](int c) { return (float)(w0 * p[0]->c[c] + w1 * p[1]->c[c] + w2 * p[2]->c[c]); };
            int l = 0; if (W != 512 && lv.size() > 1) {      /* the size as the 3DS takes it: by the largest step from one point to the next */
                auto at_ = [&](double X_, double Y_, double& a, double& b) { const double v0 = ((X[2] - X[1]) * (Y_ - Y[1]) - (Y[2] - Y[1]) * (X_ - X[1])) / A * iw[0], v1 = ((X[0] - X[2]) * (Y_ - Y[2]) - (Y[0] - Y[2]) * (X_ - X[2])) / A * iw[1], v2 = ((X[1] - X[0]) * (Y_ - Y[0]) - (Y[1] - Y[0]) * (X_ - X[0])) / A * iw[2], v = 1 / (v0 + v1 + v2); a = (v0 * p[0]->u + v1 * p[1]->u + v2 * p[2]->u) * v * lv[0].w; b = (v0 * p[0]->v + v1 * p[1]->v + v2 * p[2]->v) * v * lv[0].h; };
                double a0, b0, a1, b1, a2, b2; at_(x, y, a0, b0); at_(x + 1, y, a1, b1); at_(x, y + 1, a2, b2); const double m = std::max({std::fabs(a1 - a0), std::fabs(b1 - b0), std::fabs(a2 - a0), std::fabs(b2 - b0)}); l = std::clamp((int)std::ceil(std::log2(std::max(m, 1e-9)) + bias + .5) - 1, 0, (int)lv.size() - 1); }
            const Image& im = lv[l]; const float U = I(&V::u) * im.w - .5f, Q = (1 - I(&V::v)) * im.h - .5f; const int iu = std::floor(U), iv = std::floor(Q); const float fu = U - iu, fv = Q - iv; float T[4] = {}; for (int b = 0; b < 4; b++) { int uu = iu + (b & 1), vv = iv + (b >> 1); uu = tx.ru ? ((uu % im.w) + im.w) % im.w : std::clamp(uu, 0, im.w - 1); vv = tx.rv ? ((vv % im.h) + im.h) % im.h : std::clamp(vv, 0, im.h - 1); const float g = (b & 1 ? fu : 1 - fu) * (b >> 1 ? fv : 1 - fv); for (int c = 0; c < 4; c++) T[c] += g * im.d[(vv * im.w + uu) * 4 + c]; }
            const float As = T[3] * 128 / 255 * L(3) / 128; if (at == 6 ? !(As > ref) : at == 3 ? !(As <= ref) : at == 5 ? !(As >= ref) : at == 0) continue; const float F = (w0 * p[0]->f + w1 * p[1]->f + w2 * p[2]->f) / 255; float* D = fb[y][x];
            for (int c = 0; c < 3; c++) { float C = std::min(255.f, T[c] * L(c) / 128); C = C * F + fc[c] * (1 - F); const float k_ = std::min(As, 255.f) / 128; D[c] = std::clamp(al == 0x44 ? (C - D[c]) * k_ + D[c] : al == 0x48 ? C * k_ + D[c] : al == 0x42 ? D[c] - C * k_ : C, 0.f, 255.f); }
            if (zw) zb[y][x] = z;
        }
    }
}
static std::vector<Image> levels(const Tex& tx, const u8* d)      /* all sizes of the texture as they are in the pack */
{
    std::vector<Image> o; static const u8 bpp[] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8}; Tex t = tx; for (int l = 0; l <= tx.levels; l++) { t.w = tx.w >> l; t.h = tx.h >> l; o.push_back(decode(t, d)); d += (u32)t.w * t.h * bpp[tx.format] / 8; } return o;
}
int main(int ac, char** av)
{
    if (getenv("SMALL")) W = 320, H = 240; if (ac < 6) return printf("kh2trans GFX RAM PICTURE OUT.ppm PACK...\n"), 1; const std::vector<u8> g = read(av[1]); ram = read(av[2]); const u32 want = atoi(av[3]); std::vector<Model*> M; Translator tr(mem);
    for (int i = 5; i < ac; i++) { Model* m = new Model; if (!m->open(av[i])) return printf("cannot read %s\n", av[i]), 1; m->name = av[i]; m->name = m->name.substr(m->name.rfind('/') + 1); m->name.resize(m->name.size() - 3); M.push_back(m); tr.add(m); }
    size_t o = 0; Picture pic; bool found = false;
    while (o < g.size() && !found) { u32 h[8]; memcpy(h, &g[o], 32); o += 32; const bool it = h[1] == want && h[2] == 1; auto next = [&](Piece& p) { u32 q[6]; memcpy(q, &g[o], 24); o += 24; if (q[5] == ~0u) return false; p.addr = q[0] & 0x1FFFFFFF; memcpy(p.tag, q + 1, 16); p.qwc = q[5]; p.data = &g[o]; o += 16 * (size_t)q[5]; return true; }; if (it) { tr.run_list(next, pic); found = true; } else { Piece p; while (next(p)) if (h[2] == 2 && h[1] <= want) tr.direct(p.data, p.qwc); } }
    if (!found) return printf("picture %u is not in the file\n", want), 1;
    printf("picture %u: %zu camera blocks, %zu states, %u parts, %zu draws, %u pieces unknown, %u bones missing, %u parts for other buffers, %u parts that receive a shadow (left out)\n", want, pic.blocks.size(), pic.states.size(), pic.parts, pic.calls.size(), pic.unknown, pic.missing_bones, pic.skipped_target, pic.shadow);
    if (const char* e = getenv("PLANT")) { const int k = atoi(e); if (k == 1) { for (auto& b : pic.blocks) for (int i = 0; i < 4; i++) b.m[i * 4] += b.m[i * 4 + 3] * 2; puts("PLANTED: camera 2 points to the side"); } if (k == 2) { std::map<u32, int> once; for (auto& c : pic.calls) if (c.m->kind == 3 && !once[c.bones]++) pic.bone[(c.bones + c.m->draw[c.draw].bone[4]) * 16 + 13] += 3; puts("PLANTED: one bone of every character moved by 3"); } if (k == 3) { pic.calls.erase(pic.calls.begin() + pic.calls.size() / 2); puts("PLANTED: one draw missing"); } }
    { std::map<u32, int> k; for (u32 a : pic.unknown_at) k[a >> 12]++; for (auto& [a, n] : k) printf("  unknown at %x000: %d\n", a, n); }
    for (auto& s : pic.states) printf("  state: test %llx blend %llx depth %llx frame %llx fog colour %llx offset %llx\n", (unsigned long long)s.test, (unsigned long long)s.alpha, (unsigned long long)s.zbuf, (unsigned long long)s.frame, (unsigned long long)s.fogcol, (unsigned long long)s.xyoffset);
    std::map<std::string, std::pair<int, int>> sum; for (auto& c : pic.calls) { auto& s = sum[c.m->name + " camera " + std::to_string(c.block) + " state " + std::to_string(c.state)]; s.first++; s.second += c.count / 3; if (getenv("TEXT")) printf("  %s draw %d first %u count %u shift %d %d\n", c.m->name.c_str(), c.draw, c.first, c.count, c.du, c.dv); } for (auto& [k, v] : sum) printf("  %-40s %4d draws %6d triangles\n", k.c_str(), v.first, v.second);
    geo = fopen((std::string(av[4]) + ".tri").c_str(), "wb");
    std::map<const Tex*, std::vector<Image>> ims; if (getenv("BIAS")) bias = atof(getenv("BIAS")); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) zb[y][x] = 0;
    static const bool flip = getenv("FLIP"); std::vector<V> vs;
    for (auto& c : pic.calls)
    {
        const Model& m = *c.m; const Draw& d = m.draw[c.draw]; const Tex& tx = m.tex[d.tex]; if (!ims.count(&tx)) ims[&tx] = levels(tx, m.td + tx.at); const Block& b = pic.blocks[c.block]; const Vertex* v = (const Vertex*)(m.vb + d.vb); vs.resize(d.nv);
        for (u32 i = 0; i < d.nv; i++)
        {
            float p[3], q[3]; for (int k = 0; k < 3; k++) p[k] = v[i].p[k] * d.grid[3] + d.grid[k]; if (m.kind == 3 && m.bones) { const float* B = &pic.bone[(c.bones + d.bone[v[i].p[3]]) * 16]; for (int k = 0; k < 3; k++) q[k] = p[0] * B[k] + p[1] * B[4 + k] + p[2] * B[8 + k] + B[12 + k]; } else memcpy(q, p, 12);
            V& r = vs[i]; float* t = &r.x; for (int k = 0; k < 4; k++) t[k] = q[0] * b.m[k] + q[1] * b.m[4 + k] + q[2] * b.m[8 + k] + b.m[12 + k]; r.u = (v[i].u[0] + c.du) * d.uv[0] + d.uv[2]; r.v = (v[i].u[1] + c.dv) * d.uv[1] + d.uv[3]; for (int k = 0; k < 4; k++) r.c[k] = std::min(255.f, v[i].c[k] * (float)b.tint[k] / 128); r.f = std::clamp(b.fog[0] * r.w + b.fog[1], b.fog[2], b.fog[3]);
        }
        const std::vector<Image>& im0 = ims[&tx]; for (u32 i = c.first; i + 2 < c.first + c.count; i += 3) { V t[3] = {vs[m.ib[i]], vs[m.ib[i + 1]], vs[m.ib[i + 2]]}; if (flip) std::swap(t[1], t[2]); tri(t, im0, tx, pic.states[c.state], d.cull); }
    }
    printf("%d triangles, %d after leaving out the backs\n", tested, drawn); if (FILE* f = fopen(av[4], "wb")) { fprintf(f, "P6\n%d %d\n255\n", W, H); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) fputc((int)(fb[y][x][c] + .5f), f); fclose(f); } return 0;
}
