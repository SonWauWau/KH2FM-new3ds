/* Hardware registers. Nothing is drawn: a DMA channel that is started is done a little later and says so. Only the scratchpad's two channels really copy */
#include <string>
#include <algorithm>
#include <vector>
#include <array>
#include <map>
#include "os.h"
static u8 spr_[0x18000] __attribute__((aligned(64))), io_[0x20000] __attribute__((aligned(64))), gs_[0x4000] __attribute__((aligned(64))), vu_[0x20000] __attribute__((aligned(64)));
#ifdef GM_CHECKED
static u8 *const spr = spr_ + 0x8000;
#else
#define spr RAM      /* the fast form reaches the scratchpad as the first 16 KB (GM_HOST in lean_rt.h): it must be the same memory here */
#endif
static u8 *const io = io_ + 0x8000, *const gs = gs_, *const vu = vu_ + 0x8000; static std::map<u32, int> seen;
#define IO32(a) (*(gm_u32*)(io + ((a) & 0xFFFF)))
void gm_hw_from(uint32_t a, void* from) { static std::map<void*, int> n; if (!n[from]++) note("ordinary access to hardware %x from %p", a, from); }      /* only with GM_WATCHHW */
uint8_t* gm_host(uint32_t a)
{
    if (a - 0x70000000u < 0x4000u) return spr + (a - 0x70000000u); if ((a & 0x1E000000u) == 0 && a >> 28 != 7) return RAM + (a & 0x1FFFFFFu);
#ifdef GM_WATCHHW
    if (a >> 28 == 1 || a >> 28 == 0xB) gm_hw_from(a, __builtin_return_address(0));
#endif
    if (a >> 16 == 0x1000 || a >> 16 == 0xB000) return io + (a & 0xFFFF); if (a >> 16 == 0x1200) return gs + (a & 0x1FFF); if (a >> 16 == 0x1100) return vu + (a & 0xFFFF);
    return (uint8_t*)0x8000;
}
bool st_on = false; static u8* mem(u32 a) { return a & 0x80000000u ? spr + (a & 0x3FFF) : a >> 28 == 7 ? spr + (a & 0x3FFF) : RAM + (a & 0x1FFFFFF); }
static const u32 CH[10] = {0x8000, 0x9000, 0xA000, 0xB000, 0xB400, 0xC000, 0xC400, 0xC800, 0xD000, 0xD400}; static bool busy[10]; static u64 ends[10];
static void spr_copy(int c)
{
    const u32 b = CH[c], chcr = IO32(b), mode = chcr >> 2 & 3; u32 qwc = IO32(b + 0x20) & 0xFFFF, madr = IO32(b + 0x10), sadr = IO32(b + 0x80) & 0x3FF0, tadr = IO32(b + 0x30);
    auto copy = [&](u32 a, u32 n) { for (u32 i = 0; i < n; i++) { u8 *s = spr + (sadr & 0x3FFF), *m = RAM + (a & 0x1FFFFF0); if (c == 8) memcpy(m, s, 16); else memcpy(s, m, 16); a += 16; sadr += 16; } };
    if (mode == 0) copy(madr, qwc);
    else if (mode == 1 && c == 9) { copy(madr, qwc); for (int k = 0; k < 100000; k++) { const u32* t = (const u32*)mem(tadr); const u32 n = t[0] & 0xFFFF, id = t[0] >> 28 & 7, ad = t[1]; if (id == 0) { copy(ad, n); break; } if (id == 1) { copy(tadr + 16, n); tadr += 16 + n * 16; } else if (id == 2) { copy(tadr + 16, n); tadr = ad; } else if (id == 3 || id == 4) { copy(ad, n); tadr += 16; } else if (id == 7) { copy(tadr + 16, n); break; } else die("scratchpad DMA: tag %d", id); } }
    else die("scratchpad DMA: mode %d", mode);
    IO32(b + 0x20) = 0; IO32(b + 0x80) = sadr & 0x3FF0;
}
static void done(int c) { busy[c] = false; IO32(CH[c]) &= ~0x100u; IO32(CH[c] + 0x20) = 0; IO32(0xE010) |= 1u << c; *(gm_u32*)(gs + 0x1000) |= 3; dma_interrupt(c); if (c == 1 || c == 2) interrupt(0); IO32(0xE010) &= ~(1u << c); }
#ifndef __3DS__
/* GFX="from to [from to ...]": writes everything that is sent to the vector unit (channel 1), the graphics chip (2) and the first vector unit (0) in these pictures to build/gate4/gfx.bin.
 * Always with "0 40": some settings of the chip are made only once, at the start.
 * One transfer: "GFX1", picture, channel, control, address, count, tag address, 0; then pieces: address, tag (4 words, 0 without), count, data; the last piece has count 0xFFFFFFFF */
#include <execinfo.h>
/* BT=picture: who sends the lists of this picture (addresses for addr2line -f -e build/gate4/kh2pc) */
static void who(u32 r) { static const long bt = getenv("BT") ? atol(getenv("BT")) : -1; if (frames != bt) return; void* b[24]; const int n = backtrace(b, 24); printf("BT %x %x:", r, IO32(r + 0x30)); for (int i = 2; i < n; i++) printf(" %p", b[i]); printf("\n"); }
struct Image { u32 madr[2]; std::vector<u8> d[2]; long picture; }; static std::map<std::array<u64, 3>, std::pair<u64, Image>> images; static u64 image_nr;      /* copies outside the wanted pictures: only the latest per place in the chip, written before the next wanted picture */
static FILE* gfx_file(void) { static FILE* f = fopen(getenv("GFXOUT") ? getenv("GFXOUT") : (std::string(getenv("HOME")) + "/kh2-3ds/build/gate4/gfx.bin").c_str(), "wb"); return f; }
static void gfx_record(int c, bool image = false)
{
    static std::vector<std::pair<long, long>> want; static bool first = true; if (first) { first = false; if (const char* e = getenv("GFX")) { long a, b; int l; while (sscanf(e, " %ld %ld%n", &a, &b, &l) == 2) { want.push_back({a, b}); e += l; } } } who(CH[c]); if (c > 2 || want.empty()) return; bool in = false; for (auto& w : want) in |= frames >= w.first && frames <= w.second;
    FILE* f = gfx_file();
    if (!in) { if (!image) return; const u32 a = IO32(CH[c] + 0x10), n = (IO32(CH[c] + 0x20) & 0xFFFF) * 16; static Image cur; static std::array<u64, 3> key; const u8* s = mem(a); if (n == 96 && *(const u64*)(s + 8) == 0xE) { const u64* p = (const u64*)s; key = {p[2], p[4], p[6]}; cur = Image(); cur.madr[0] = a; cur.d[0].assign(s, s + n); return; } cur.madr[1] = a; cur.d[1].assign(s, s + n); cur.picture = frames; images[key] = {image_nr++, cur}; return; }
    if (!images.empty()) { std::vector<const std::pair<u64, Image>*> o; for (auto& [k, v] : images) o.push_back(&v); std::sort(o.begin(), o.end(), [](auto* x, auto* y) { return x->first < y->first; });
        for (auto* i : o) for (int k = 0; k < 2; k++) { const Image& m = i->second; const u32 q = m.d[k].size() / 16, hd[8] = {0x31584647, (u32)m.picture, 2, 0x101, m.madr[k], q, 0, 0}, pc[6] = {m.madr[k], 0, 0, 0, 0, q}, en[6] = {0, 0, 0, 0, 0, ~0u}; fwrite(hd, 4, 8, f); fwrite(pc, 4, 6, f); fwrite(m.d[k].data(), 1, m.d[k].size(), f); fwrite(en, 4, 6, f); } images.clear(); }
     const u32 r = CH[c], chcr = IO32(r); u32 tadr = IO32(r + 0x30), stack[2] = {IO32(r + 0x40), IO32(r + 0x50)}; int sp = chcr >> 4 & 3; const u32 hd[8] = {0x31584647, (u32)frames, (u32)c, chcr, IO32(r + 0x10), IO32(r + 0x20), tadr, 0}; fwrite(hd, 4, 8, f);
    auto piece = [&](u32 ad, const u32* tag, u32 n) { static const u32 z[4] = {}; fwrite(&ad, 4, 1, f); fwrite(tag ? tag : z, 4, 4, f); fwrite(&n, 4, 1, f); if (n != ~0u) for (u32 i = 0; i < n; i++) fwrite(mem((ad & 0x80000000u) | ((ad & 0x7FFFFFFF) + 16 * i)), 16, 1, f); };
    if (IO32(r + 0x20) & 0xFFFF) piece(IO32(r + 0x10), NULL, IO32(r + 0x20) & 0xFFFF);
    if ((chcr >> 2 & 3) == 1) for (int k = 0; ; k++) {
        if (k > 1000000) die("drawing list without an end"); const u32* t = (const u32*)mem(tadr); const u32 n = t[0] & 0xFFFF, id = t[0] >> 28 & 7, ad = t[1]; const bool irq = t[0] >> 31 && chcr & 0x80; bool end = false;
        switch (id) { case 0: piece(ad, t, n); end = true; break; case 1: piece(tadr + 16, t, n); tadr += 16 + n * 16; break; case 2: piece(tadr + 16, t, n); tadr = ad; break; case 3: case 4: piece(ad, t, n); tadr += 16; break;
            case 5: piece(tadr + 16, t, n); if (sp < 2) stack[sp++] = tadr + 16 + n * 16; tadr = ad; break; case 6: piece(tadr + 16, t, n); if (sp) tadr = stack[--sp]; else end = true; break; case 7: piece(tadr + 16, t, n); end = true; break; }
        if (end || irq) break;
    }
    piece(0, NULL, ~0u); fflush(f);
}
/* the game keeps the finished picture in its memory (sceGsExecStoreImage). In the recording: channel 15, format, address, width | height << 16, place in the chip */
static void gfx_keep_record(u32 to, u32 bp, u32 psm, u32 w, u32 h) { const char* e = getenv("GFX"); if (!e) return; bool in = false; long a, b; int l; while (sscanf(e, " %ld %ld%n", &a, &b, &l) == 2) { in |= frames >= a && frames <= b; e += l; } if (!in) return; FILE* f = gfx_file(); const u32 hd[14] = {0x31584647, (u32)frames, 15, psm, to, w | h << 16, bp, 0, 0, 0, 0, 0, 0, ~0u}; fwrite(hd, 4, 14, f); fflush(f); }
#else
static void gfx_record(int, bool = false) {}
static void gfx_keep_record(u32, u32, u32, u32, u32) {}
#endif
/* who wants to see the drawing lists the moment the game sends them: channel 1 (vector unit) and 2 (graphics chip). control, address, count, tag address as in the registers */
void (*gfx_hook)(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr) = nullptr; const u8* gfx_mem(u32 a) { return mem(a); }
/* The answers about the sun are written down, so that the PC can play a walk of the 3DS again with the same ones: SUN=file. SUN=1: never hidden. Short, because the owner's card is slow: "hidden" is not written;
 * free in all points: first picture + 0x80000000, last picture; partly: picture, 8 words with a bit for each point. At most one question for each picture */
void (*gfx_sun)(int x, int y, int w, int h, u32 z, u32* seen) = nullptr; std::vector<u32> sun_log; u32 sun_questions = 0; enum { SUN_MOST = 32768 };
void sun_question(int x, int y, int w, int h, u32 z, u32* seen)
{
    memset(seen, 0, 32); const u32 n = w * h, f = (u32)frames; if (n > 256 || !n) return; sun_questions++;
#ifndef __3DS__
    static const bool tell = getenv("SUNLOG"); if (tell) printf("SUN picture %ld: %d x %d at %d,%d, z %x\n", frames, w, h, x, y, z); static const char* e = getenv("SUN"); if (e && !strcmp(e, "1")) { memset(seen, 255, 32); return; }
    static std::vector<u32> give; static size_t at = 0; static bool first = true; if (first) { first = false; if (e) if (FILE* i = fopen(e, "rb")) { u32 v; while (fread(&v, 4, 1, i) == 1) give.push_back(v); fclose(i); } }
    while (at < give.size() && (give[at] >> 31 ? give[at + 1] < f : give[at] < f)) at += give[at] >> 31 ? 2 : 9; if (at < give.size()) { if (give[at] >> 31) { if ((give[at] & 0x7FFFFFFF) <= f) memset(seen, 255, 32); } else if (give[at] == f) memcpy(seen, &give[at + 1], 32); } return;
#endif
    if (!gfx_sun) return; if (!sun_log.capacity()) sun_log.reserve(SUN_MOST); static bool run = false; if (sun_log.size() + 9 > SUN_MOST) return;      /* the list is full: hidden from now on */
    gfx_sun(x, y, w, h, z, seen); u32 k = 0; for (int i = 0; i < 8; i++) k += __builtin_popcount(seen[i]); if (!k) { run = false; return; } if (k == n) { if (run) sun_log.back() = f; else { sun_log.push_back(f | 0x80000000u); sun_log.push_back(f); } run = true; return; } run = false; sun_log.push_back(f); sun_log.insert(sun_log.end(), seen, seen + 8);
}
/* the hook also gets 12 = a piece of sceGsExecLoadImage (as 2) and 15 = the game keeps the picture: format, address, width | height << 16, place in the chip */
void gfx_keep(u32 to, u32 bp, u32 psm, u32 w, u32 h) { gfx_keep_record(to, bp, psm, w, h); if (gfx_hook) gfx_hook(15, psm, to, w | h << 16, bp); }
static void gfx_start(int c) { gfx_record(c); { static const bool tell = getenv("SUNLOG"); if (tell && c < 3) printf("SUNDMA picture %ld channel %d tag %x count %x\n", frames, c, IO32(CH[c] + 0x30), IO32(CH[c] + 0x20)); } if (gfx_hook && (c == 1 || c == 2)) { const u32 r = CH[c]; gfx_hook(c, IO32(r), IO32(r + 0x10), IO32(r + 0x20), IO32(r + 0x30)); } }
void dma_poll(void)
{
    u32 any = 0;
#pragma GCC unroll 10
    for (int c = 0; c < 10; c++) any |= IO32(CH[c]) & (busy[c] ? 0 : 0x100); if (!any) return;      /* nearly always */
    for (int c = 0; c < 10; c++) if (!busy[c] && IO32(CH[c]) & 0x100) { busy[c] = true; if (c >= 8) { spr_copy(c); done(c); } else { gfx_start(c); ends[c] = now + 20000; at(ends[c], [c] { if (busy[c]) done(c); }); } }
}
/* The game lets the chip put a picture into another order once (0x1664C0, the small map): 4 or 8 bits in, read back as 32 bits, from then on it is sent as 32 bits. Here the same is computed: the chip's memory is laid out in pages, blocks and points, see gs_tables.h */
namespace swap { typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#include "../gate6/gs_tables.h"
}
static struct Sent { u32 to, width, psm, w, h, src; } sent[4] = {};      /* the last pictures that went into the chip, the newest first */
bool gfx_reorder(u32 to, u32 bp, u32 psm, u32 w, u32 h)
{
    to &= 0x1FFFFFF; const Sent* s = nullptr; for (int i = 0; i < 4; i++) if (sent[i].to == bp && sent[i].src == to && (sent[i].psm == 0x13 || sent[i].psm == 0x14)) { s = &sent[i]; break; } if (!s || psm || !s->w) return false;
    const bool four = s->psm == 0x14; u32 H = s->h; if (s != sent && s[-1].to == bp && s[-1].psm == s->psm && s[-1].src == to + s->w * s->h / (four ? 2 : 1)) H += s[-1].h; if (s->w * H / (four ? 2 : 1) != w * h * 4) return false;      /* a large one comes in two halves */
    const u32 bw = four ? 32 : 16, pw = four ? 4 : 8, ph = four ? 8 : 4, across = std::max<u32>(1, s->width / 2), row = s->w / (four ? 2 : 1), across2 = std::max<u32>(1, (w + 63) / 64); const swap::u8* B = four ? swap::B_4 : swap::B_8; u8* m = (u8*)mem(to);
    std::vector<u8> chip((std::max(across * ((H + ph * 16 - 1) / (ph * 16)), across2 * ((h + 31) / 32))) * 8192, 0);
    for (u32 y = 0; y < H; y++) for (u32 x = 0; x < s->w; x++) { const u32 bx = x / bw, by = y / 16, b = (by / ph * across + bx / pw) * 32 + B[by % ph * pw + bx % pw]; if (four) { const u32 k = swap::P_4[y % 16 * 32 + x % 32]; chip[b * 256 + (k >> 1)] |= (m[y * row + (x >> 1)] >> (4 * (x & 1)) & 15) << (4 * (k & 1)); } else chip[b * 256 + swap::P_8[y % 16 * 16 + x % 16]] = m[y * row + x]; }
    for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { const u32 bx = x / 8, by = y / 8, b = (by / 4 * across2 + bx / 8) * 32 + swap::B_32[by % 4 * 8 + bx % 8]; memcpy(m + (y * w + x) * 4, &chip[b * 256 + 4 * swap::P_32[y % 8 * 8 + x % 8]], 4); } return true;
}
/* sceGsExecLoadImage: the packet, then the picture itself. Both leave at once, the state of the channel stays as it was. Recorded at every picture: the game copies letters and windows only while it loads */
void gfx_image(u32 packet, u32 source)
{
    const u32 r = CH[2], old[3] = {IO32(r), IO32(r + 0x10), IO32(r + 0x20)}; auto at_ = [](u32 a) { return a >> 28 == 7 ? (a & 0xFFFFFFF) | 0x80000000u : a & 0xFFFFFFF; };
    { const u8* p = (const u8*)mem(at_(packet)); u64 b, z; memcpy(&b, p + 0x10, 8); memcpy(&z, p + 0x30, 8); for (int i = 3; i; i--) sent[i] = sent[i - 1]; sent[0] = {(u32)(b >> 32 & 0x3FFF), (u32)(b >> 48 & 63), (u32)(b >> 56 & 63), (u32)(z & 0xFFF), (u32)(z >> 32 & 0xFFF), at_(source) & 0x1FFFFFF}; }
    IO32(r) = 0x101; IO32(r + 0x10) = at_(packet); IO32(r + 0x20) = 6; gfx_record(2, true); if (gfx_hook) gfx_hook(12, 0x101, at_(packet), 6, 0); IO32(r + 0x10) = at_(source); IO32(r + 0x20) = *(u32*)mem(at_(packet) + 0x50) & 0x7FFF; gfx_record(2, true); if (gfx_hook) gfx_hook(12, 0x101, at_(source), IO32(r + 0x20), 0); IO32(r) = old[0]; IO32(r + 0x10) = old[1]; IO32(r + 0x20) = old[2];
}
/* sceDmaSend waits on the PS2 until the channel is free. Here the clock does not wait, but the list must not get lost: at every picture the game sends three right after each other (copy the last picture, settings, clear) */
void dma_send(u32 h) { for (int c = 0; c < 8; c++) if ((h & 0xFFFF) == CH[c] && busy[c]) gfx_start(c); dma_poll(); }
/* The game waits for a transfer by reading its register again and again. There is no graphics chip to wait for: the clock goes on to the end of the transfer at once */
static void dma_wait(u32 a) { for (int c = 0; c < 8; c++) if (busy[c] && (a & 0xFFFF) == CH[c] && !dma_on(c) && !((c == 1 || c == 2) && int_on(0))) { if (now < ends[c]) now = ends[c]; done(c); } }
static u64 timer0[4]; static int timer_of(u32 a) { return a >> 16 == 0x1000 && (a & 0xFFFF) < 0x2000 ? (a & 0xFFFF) >> 11 : -1; }
static u32 rate(int t) { static const u32 r[4] = {2, 32, 512, LINE}; return r[IO32(t * 0x800 + 0x10) & 3]; }
static u32 gen[4]; static u32 counter(int t) { return (now - timer0[t]) / rate(t); }
static void timer_plan(int t)      /* the next compare (0x100) or overflow (0x200) interrupt of a running timer (0x80) */
{
    const u32 g = ++gen[t], m = IO32(t * 0x800 + 0x10); if (!(m & 0x80) || !(m & 0x300)) return; const u32 c = counter(t) & 0xFFFF, k = IO32(t * 0x800 + 0x20) & 0xFFFF; u32 best = 0; int bit = 0;
    if (m & 0x100) { best = (k > c ? k - c : k + 0x10000 - c); bit = 0x400; } if (m & 0x200 && (!bit || 0x10000 - c < best)) { best = 0x10000 - c; bit = 0x800; }
    at(now + (u64)best * rate(t), [t, g, bit] { if (gen[t] != g) return; IO32(t * 0x800 + 0x10) |= bit; if (bit == 0x400 && IO32(t * 0x800 + 0x10) & 0x40) timer0[t] = now; interrupt(9 + t); if (gen[t] == g) timer_plan(t); });
}
static void once(const char* what, u32 a) { static u32 last[2]; const int w = *what == 'w'; if (last[w] == a) return; last[w] = a; if (!seen[a | w]++) note("hardware %s %x", what, a); }
std::map<u32, long> st_r, st_w; void hw_counts(long per) { for (auto* m : {&st_r, &st_w}) for (auto& [k, c] : *m) if (c > per) printf("  hardware %s %08x: %.1f for one picture\n", m == &st_r ? "read " : "write", k, (double)c / per); st_r.clear(); st_w.clear(); }
uint64_t gm_slow_read(LCtx*, uint32_t a, unsigned n)
{
    if (st_on) st_r[a]++;
    const int t = timer_of(a); if (t >= 0 && (a & 0x7FF) == 0) return (u16)counter(t);
    if (a >> 16 == 0x1200) { once("read", a); if ((a & 0x1FFF) == 0x1000) return 0x551B400Bu | (u64)(frames & 1) << 13; }
    if (a >> 16 == 0x1000 && t < 0) { dma_poll(); dma_wait(a); if ((a & 0xFFFF) != 0xF000 && (a & 0xFFFF) != 0xE010) once("read", a); if ((a & 0xFFFF) == 0x3020) return 0; }
    u64 v = 0; memcpy(&v, gm_host(a), n); return v;
}
void gm_slow_write(LCtx*, uint32_t a, uint64_t v, unsigned n)
{
    if (st_on) st_w[a]++;
    const int t = timer_of(a); if (t >= 0) { const u32 r = a & 0x7FF; if (r == 0) timer0[t] = now - (v & 0xFFFF) * rate(t); else if (r == 0x10) { const u32 o = IO32(a), c = counter(t); IO32(a) = (v & 0x3FF) | (o & 0xC00 & ~(u32)v); timer0[t] = now - (u64)(c & 0xFFFF) * rate(t); } else IO32(a) = (u32)v; timer_plan(t); return; }
    if (a >> 16 == 0x1000 || a >> 16 == 0x1200) once("write", a);
    if (a == 0x1000E010 || a == 0x1000F000 || a == 0x12001000) return;      /* writing takes bits away */
    memcpy(gm_host(a), &v, n); dma_poll();
}
void hw_init(void) { *(gm_u64*)(gs + 0x1000) = 0x551B4003u; }
