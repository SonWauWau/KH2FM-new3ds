#include <array>
#include <map>
#include <set>
/* Sony's library functions that the game calls: disc, controller, memory card, sound processor, picture. Picture and sound only say "done" */
#include "os.h"
#include "../gate7/snd.h"
#include <unordered_map>
void (*disc_hook)(u32 lsn, u32 n) = nullptr;      /* the game reads this from the disc: the drawing side fetches the converted models of the file (gate7/store.h) */
#include "lang.h"
Lang lang; uint32_t gm_latin = 0;      /* gm_latin: the font has our letters (gate4/build.py). 0 the disc as it is, 1 German, 2 English */
static FILE* iso; struct File { u32 lsn, size; }; static std::map<std::string, File> disc; static std::map<std::string, void (*)()> L; static std::map<std::string, long> count; static std::string iso_path;
#ifdef __3DS__
static bool sectors(u32 lsn, u32 n, u8* to) { return host_disc(lsn, 0, n * 2048, to); }
#else
static FILE *sec_log, *lang_file;
static bool bytes(u64 at, u64 n, u8* to) { while (n) { bool mine; u64 place; const u64 k = lang.part(at, n, mine, place); FILE* f = mine ? lang_file : iso; if (fseeko(f, (off_t)place, SEEK_SET) || fread(to, 1, k, f) != k) return false; at += k; to += k; n -= k; } return true; }
static bool sectors(u32 lsn, u32 n, u8* to) { if (sec_log) fprintf(sec_log, "%u %u %ld\n", lsn, n, frames); return bytes((u64)lsn * 2048, (u64)n * 2048, to); }
#endif
static void dir(u32 lsn, u32 n, const std::string& p)
{
    std::vector<u8> b((n + 2047) / 2048 * 2048); if (!sectors(lsn, b.size() / 2048, b.data())) die("the disc cannot be read");
    for (u32 i = 0; i < n;) { const u32 l = b[i]; if (!l) { i = (i / 2048 + 1) * 2048; continue; } const u8* e = &b[i]; u32 at, sz; memcpy(&at, e + 2, 4); memcpy(&sz, e + 10, 4); std::string s((char*)e + 33, e[32]); if (s != std::string(1, '\0') && s != "\1") { if (e[25] & 2) dir(at, sz, p + s + "/"); else disc[p + s.substr(0, s.find(';'))] = {at, sz}; } i += l; }
}
#ifdef __3DS__
static bool disc_part(u32 lsn, u32 off, u32 n, u8* to) { return host_disc(lsn, off, n, to); }
#else
static bool disc_part(u32 lsn, u32 off, u32 n, u8* to) { if (sec_log) fprintf(sec_log, "%u %u %ld\n", lsn + off / 2048, n / 2048 + 2, frames); return bytes((u64)lsn * 2048 + off, n, to); }
#endif
static std::string plain(std::string s) { size_t c = s.find(':'); if (c != s.npos) s = s.substr(c + 1); s = s.substr(0, s.find(';')); for (char& x : s) x = x == '\\' ? '/' : (char)toupper(x); while (!s.empty() && s[0] == '/') s = s.substr(1); return s; }
/* text output: the PS2's calling rules put every argument into 8 bytes */
static std::string format(u32 f, std::function<u64()> next)
{
    std::string o; for (u32 a = f; M8(a); a++) { if (M8(a) != '%') { o += (char)M8(a); continue; } std::string s = "%"; for (a++; M8(a) && strchr("-+ #0123456789.*", M8(a)); a++) if (M8(a) == '*') s += std::to_string((s32)next()); else s += (char)M8(a);
        int l = 0; while (M8(a) && strchr("hlLqjz", M8(a))) { l += M8(a) == 'l' || M8(a) == 'q' || M8(a) == 'L'; a++; } const char c = M8(a); char b[600]; if (c == '%') { o += '%'; continue; } if (!c) break;
        const u64 v = next(); if (strchr("di", c)) snprintf(b, sizeof(b), (s + "ll" + c).c_str(), l ? (long long)v : (long long)(s32)v); else if (strchr("uxXo", c)) snprintf(b, sizeof(b), (s + "ll" + c).c_str(), l ? (unsigned long long)v : (unsigned long long)(u32)v); else if (c == 'p') snprintf(b, sizeof(b), "%x", (u32)v); else if (c == 'c') snprintf(b, sizeof(b), (s + "c").c_str(), (int)v); else if (c == 's') snprintf(b, sizeof(b), (s + "s").c_str(), (u32)v ? text((u32)v).c_str() : "(null)"); else if (strchr("feEgG", c)) { double d; memcpy(&d, &v, 8); snprintf(b, sizeof(b), (s + c).c_str(), d); } else snprintf(b, sizeof(b), "?%c", c); o += b; }
    return o;
}
static std::function<u64()> regs(int n) { return [n]() mutable { const int i = n++; return i < 12 ? C->g[i] : *(gm_u64*)(RAM + (((u32)C->g[29] + 8 * (i - 12)) & 0x1FFFFFF)); }; }
static std::function<u64()> list(u32 p) { return [p]() mutable { const u64 v = *(gm_u64*)(RAM + (p & 0x1FFFFFF)); p += 8; return v; }; }
static void say(const std::string& s) { std::string t = s; while (!t.empty() && t.back() == '\n') t.pop_back(); if (!t.empty()) note("game says: %s", t.c_str()); }
/* the small heap of the C library */
static std::map<u32, u32> used; static u32 heap(u32 n) { n = (n + 31) & ~15u; u32 a = (M32(0x7FF00) + 31) & ~15u; for (auto& [p, l] : used) { if (p - a >= n) break; a = p + l; } if (a + n > M32(0x7FF04)) { note("C heap is full: %x", n); return 0; } used[a] = n; return a; }
/* the sound processor's side: servers are known by their number */
enum { SOUNDTABLE = 0x10000 }; static std::map<u32, u32> server; static u32 iop_top = 0x100000;
/* WARP="22420 2 7 0 5f 1 ff; ...": at this picture into another room, with the game's own function for it: world, room, entrance and the programs for map, fight and events (hex, ffff = as the story has it) */
long st_steps; static struct Warp { long frame; unsigned v[6]; } warps[600]; static int warp_n = 0, warp_at = 0; void warp_add(const unsigned* v) { if (warp_n < 600) { warps[warp_n].frame = frames; memcpy(warps[warp_n].v, v, 24); warp_n++; } } bool warp_done(void) { return warp_at >= warp_n; }
static void warp_load(const char* s) { while (warp_n < 600) { Warp w; int l = 0; if (sscanf(s, " %ld %x %x %x %x %x %x%n", &w.frame, w.v, w.v + 1, w.v + 2, w.v + 3, w.v + 4, w.v + 5, &l) != 7) break; warps[warp_n++] = w; s += l; while (*s == ';' || *s == '\n') s++; } }
static void warp(void)      /* where the game reads the buttons: in its main thread, once a step, between two steps */
{
    st_steps++; if (warp_at >= warp_n || frames < warps[warp_at].frame) return; const Warp& w = warps[warp_at++];
    if (w.v[0] == 0xF0) { const LCtx c = *C; for (u32 f = w.v[1]; f <= w.v[2]; f++) if (f != w.v[3] && f != w.v[4]) call(0x181178, f, 0, 0, 0); *C = c; note("story flags %x to %x", w.v[1], w.v[2]); return; }      /* world f0: raise these story flags (PROGRESS::SetFlag: world << 10 | number) */
    if (w.v[0] == 0xF2) { const u32 pl = M32(0x341708); if (pl) { const float f[4] = {(float)(s32)w.v[1], (float)(s32)w.v[2], (float)(s32)w.v[3], 1}; memcpy(RAM + 0x7FF60, f, 16); M32(0x7FF40) = 0x7FF50; M32(0x7FF44) = 0x7FF60; M32(0x7FF54) = pl; const LCtx c = *C; call(0x171460, 0x7FF40); *C = c; } note("player put to %d %d %d", (s32)w.v[1], (s32)w.v[2], (s32)w.v[3]); return; }      /* world f2: the player stands there (trap_obj_set_pos) */
    if (w.v[0] == 0xF3) { for (u32 i = 0; i < w.v[3] && i < 4; i++) M8(w.v[1] + i) = w.v[2] >> 8 * i; note("memory %x = %x (%u bytes)", w.v[1], w.v[2], w.v[3]); return; }      /* world f3: write into the game's memory: address, value, bytes */
    if (w.v[0] == 0xF1) { const LCtx c = *C; const u32 r = call(w.v[1], w.v[2], w.v[3], w.v[4], w.v[5]); *C = c; note("called %x: %x", w.v[1], r); return; } const u32 a = 0x7FF40; for (int i = 0; i < 3; i++) { M8(a + i) = w.v[i]; M16(a + 4 + 2 * i) = w.v[3 + i]; } M8(a + 3) = 0;
    const LCtx c = *C; C->g[8] = 0xC; call(0x104F58, a, 1, 0, 0); *C = c; note("warp to %x/%x, programs %x %x %x", w.v[0], w.v[1], w.v[3], w.v[4], w.v[5]);
}
static Pad pad = {0, 128, 128, 128, 128}; void (*pad_hook)(Pad&) = nullptr;      /* pad_hook: somebody steers (gate4/play.cpp on the PC, the app of gate6 on the 3DS) */
struct Step { long frame; u16 buttons; int lx, ly, len; }; static std::vector<Step> script; static u32 vcall = 0;
struct Open { File f; u32 pos; FILE* h; }; static std::map<int, Open> opened; static int next_fd = 3;
static void once(const char* n) { if (!count[n]++) note("library: %s(%x %x %x %x)", n, A0, A1, A2, A3); }
static s32 cd_read(u32 lsn, u32 n, u32 to) { if (disc_hook) disc_hook(lang.home(lsn), n); if (verbose > 1) note("disc: %u + %u -> %x", lsn, n, to); if (!sectors(lsn, n, RAM + (to & 0x1FFFFFF))) die("disc: sector %u + %u", lsn, n); return 1; }
static bool cd_busy = false; static u32 cd_fn = 0, cd_gp = 0; std::vector<u16> disc_log, disc_plan;
static void cd_done(int why) { cd_busy = false; if (cd_fn) { const u64 g = C->g[28]; C->g[28] = cd_gp; call(cd_fn, why); C->g[28] = g; } }
/* The disc works beside the game, as on the PS2. If the data is not there when the game's clock says so, the clock goes on and it is asked again every quarter of a picture. disc_log: how many quarters each read took longer; disc_plan: the same, to be played again (READS=file on the PC) */
#ifdef __3DS__
/* an app without a reader thread (gate5, gate6): the read is done at once */
static bool plain_ok; __attribute__((weak)) void host_disc_start(u32 lsn, u32 n, u8* to) { if (disc_hook) disc_hook(lang.home(lsn), n); plain_ok = host_disc(lsn, 0, n * 2048, to); } __attribute__((weak)) bool host_disc_ready(void) { return true; } __attribute__((weak)) bool host_disc_finish(void) { return plain_ok; }
static void cd_start(u32 l, u32 n, u32 to) { host_disc_start(l, n, RAM + (to & 0x1FFFFFF)); }
#else
static void cd_start(u32, u32, u32) {}
#endif
static void cd_poll(u32 l, u32 n, u32 to, u32 late)
{
    const size_t k = disc_log.size(); bool there = true; if (k < disc_plan.size()) there = late >= disc_plan[k];
#ifdef __3DS__
    else there = late >= 2400 || host_disc_ready();
#endif
    if (!there) { at(now + FRAME / 4, [=] { cd_poll(l, n, to, late + 1); }); return; } disc_log.push_back((u16)late);
#ifdef __3DS__
    if (!host_disc_finish()) die("disc: sector %u + %u", l, n);
#else
    cd_read(l, n, to);
#endif
    cd_done(1);
}
#define F(n, ...) L[#n] = [] { __VA_ARGS__ };
void lib_init(const char* p)
{
#ifdef __3DS__
    u8 b[2048]; warp_load(host_file("warp.txt").c_str()); const std::string keys = host_file("keys.txt"); const char* k = keys.c_str(); Step t; unsigned x; int l; while (sscanf(k, " %ld %x %d %d %d%n", &t.frame, &x, &t.lx, &t.ly, &t.len, &l) == 5) { t.buttons = x; script.push_back(t); k += l; }
#else
    iso_path = p ? p : std::string(getenv("HOME")) + "/KDH2 new 3ds port/KH2FM_clean.iso.iso"; if (!(iso = fopen(iso_path.c_str(), "rb"))) die("the disc is missing: %s", iso_path.c_str());
    if (const char* s = getenv("LANGUAGE")) { const std::string l = std::string(getenv("HOME")) + "/kh2-3ds/build/game/" + s; if (!lang.load((l + ".idx").c_str()) || !(lang_file = fopen((l + ".bin").c_str(), "rb"))) die("no language %s", s); gm_latin = !strcmp(s, "english") ? 2 : 1; note("language: %s, %zu files", s, lang.moved.size()); }      /* LANGUAGE=german: with the files of build/game/german.* */
    if (const char* s = getenv("SECTORS")) sec_log = fopen(s, "w"), setvbuf(sec_log, NULL, _IOLBF, 0);      /* SECTORS=file: which sectors of the disc a run needs, for gate5/pack.py */
    u8 b[2048];
#endif
    sectors(16, 1, b); { u32 at, sz; memcpy(&at, b + 158, 4); memcpy(&sz, b + 166, 4); dir(at, sz, ""); } for (auto& [n, f] : disc) note("disc: %-22s sector %8u, %10u bytes", n.c_str(), f.lsn, f.size);
#ifndef __3DS__
    if (const char* s = getenv("WARP")) warp_load(s); if (const char* s = getenv("KEYS")) if (FILE* f = fopen(s, "r")) { char l[200]; while (fgets(l, sizeof(l), f)) { Step t; unsigned x; if (sscanf(l, "%ld %x %d %d %d", &t.frame, &x, &t.lx, &t.ly, &t.len) == 5) { t.buttons = x; script.push_back(t); } } fclose(f); }
#endif
    /* memory and text */
    F(malloc_r, ret(heap(A1));) F(free_r, used.erase(A1);) F(calloc_r, const u32 n = A1 * A2, a = heap(n); if (a) memset(RAM + a, 0, n); ret(a);)
    F(sprintf, const std::string s = format(A1, regs(6)); memcpy(RAM + (A0 & 0x1FFFFFF), s.c_str(), s.size() + 1); ret(s.size());) F(printf, const std::string s = format(A0, regs(5)); say(s); ret(s.size());) F(vfprintf, const std::string s = format(A1, list(A2)); if (M16(A0 + 12) & 0x200) { const u32 to = M32(A0), n = std::min<u32>(s.size(), M32(A0 + 8)); memcpy(RAM + (to & 0x1FFFFFF), s.data(), n); M32(A0) = to + n; } else say(s); ret(s.size());)      /* a "file" with 0x200 is a text in memory (vsprintf) */
    F(write, say(std::string((char*)RAM + (A1 & 0x1FFFFFF), A2)); ret(A2);) F(read, ret(0);)
    /* the kernel's additions */
    F(InitThread, ret(0);) F(InitAlarm, ret(0);) F(InitTLB, ret(0);)
    F(StartThread, os_syscall(0x22);) F(iWakeupThread, os_syscall(-0x34);) F(iRotateThreadReadyQueue, os_syscall(-0x2C);)
    /* the sound processor */
    F(sceSifInitRpc, ret(0);) F(sceSifRebootIop, note("sound processor restarts with %s", text(A0).c_str()); ret(1);) F(sceSifSyncIop, ret(1);) F(sceSifExitCmd, ret(0);) F(sceSifAddCmdHandler, once("sceSifAddCmdHandler"); ret(0);) F(sceSifInitCmd, ret(0);) F(sceSifSendCmd, once("sceSifSendCmd"); ret(1);)
    F(sceSifLoadModule, static int n = 20; note("module %s", text(A0).c_str()); snd_module(text(A0)); ret(n++);) F(sceSifLoadModuleBuffer, static int n = 60; note("module at %x", A0); ret(n++);)
    F(sceSifAllocIopHeap, if (snd_on) return ret(snd_alloc(A0)); const u32 a = iop_top; iop_top += (A0 + 255) & ~255u; if (iop_top > 0x1F0000) die("sound processor: memory is full"); ret(a);) F(sceSifFreeIopHeap, if (snd_on) snd_free(A0); ret(0);) F(sceSifSetDma, static int n = 1; for (u32 i = 0; i < A1; i++) { const u32 p = A0 + i * 16; const u32 src = M32(p); const u32 dst = M32(p + 4); const u32 sz = M32(p + 8); if (snd_dma(src, dst, sz)) continue;
        if (dst >= SOUNDTABLE && dst < SOUNDTABLE + 512 * 64) { if (verbose > 1) note("sound command %x: %x %x %x %x", M32(src), M32(src + 4), M32(src + 8), M32(src + 12), M32(src + 16)); for (u32 o = 0; o < sz; o += 64) at(now + 300000, [=] { M32(src + o) = 0; }); }      /* done: the place in the game's table is free again */
        else if (verbose > 1) note("to the sound processor: %x -> %x, %x bytes", src, dst, sz); } ret(n++);) F(sceSifDmaStat, ret(-1);) F(sceSifCheckStatRpc, ret(0);)
    F(sceSifBindRpc, server[A0] = A1; M32(A0 + 36) = 0x1000; note("sound processor: server %x", A1); ret(0);)
    F(sceSifCallRpc, const u32 s = server[A0], end = A7, par = STACKARG(0), rcv = A5, n = A6; const bool real = snd_call(s, A1, A3, A4, rcv, n); char b[80]; snprintf(b, sizeof(b), "server %x function %x", s, A1); if (!count[b]++ || verbose > 1) note("%s: sends %x bytes (%x %x %x %x), wants %x at %x, end %x %s", b, A4, M32(A3), M32(A3 + 4), M32(A3 + 8), M32(A3 + 12), n, rcv, end, where(end)); if (!real && s == 0x11 && A1 == 0) { M32(rcv) = SOUNDTABLE; M32(rcv + 4) = SOUNDTABLE + 0x10000; } if (end) { const u64 gp = C->g[28]; at(now + 100000, [=] { const u64 g = C->g[28]; C->g[28] = gp; call(end, par); C->g[28] = g; }); } ret(0);)
    /* disc */
    F(sceCdInit, ret(1);) F(sceCdMmode, ret(1);) F(sceCdDiskReady, ret(2);) F(sceCdNcmdDiskReady, ret(2);) F(sceCdSync, if (A0 & 1) return ret(cd_busy); wait_until([] { return !cd_busy; }); ret(0);) F(sceCdSyncS, ret(0);) F(sceCdGetError, ret(0);) F(sceCdBreak, ret(1);) F(sceCdInitEeCB, ret(1);)
    F(sceCdRead, if (cd_busy) return ret(0); cd_busy = true; const u32 l = A0; const u32 n = A1; const u32 to = A2;  cd_start(l, n, to); at(now + 150000 + (u64)n * 25000, [=] { cd_poll(l, n, to, 0); }); ret(1);) F(sceCdCallback, const u32 o = cd_fn; cd_fn = A0; cd_gp = (u32)C->g[28]; note("disc callback: %s", where(cd_fn)); ret(o);) F(sceCdLayerSearchFile, const std::string n = plain(text(A1)); auto f = disc.find(n); note("disc: %s in layer %d: %s", n.c_str(), A2, f == disc.end() ? "not there" : "yes"); if (f == disc.end()) return ret(0); M32(A0) = f->second.lsn; M32(A0 + 4) = f->second.size; ret(1);)
    F(sceFsReset, ret(0);) F(sceFsSemInit, ret(0);) F(sceFsInit, ret(0);)
    F(sceOpen, const std::string s = text(A0), n = plain(s); auto f = disc.find(n); note("open %s: %s", s.c_str(), f == disc.end() ? "not there" : "yes"); if (f == disc.end()) return ret(-1); opened[next_fd] = {f->second, 0, NULL}; ret(next_fd++);) F(sceClose, opened.erase(A0); ret(0);)
    F(sceLseek, auto o = opened.find(A0); if (o == opened.end()) return ret(-1); o->second.pos = A2 == 0 ? A1 : A2 == 1 ? o->second.pos + A1 : o->second.f.size + A1; ret(o->second.pos);)
    F(sceRead, auto o = opened.find(A0); if (o == opened.end()) return ret(-1); u32 n = std::min(A2, o->second.f.size - o->second.pos); if (disc_hook) disc_hook(o->second.f.lsn + o->second.pos / 2048, n / 2048); if (!disc_part(o->second.f.lsn, o->second.pos, n, RAM + (A1 & 0x1FFFFFF))) die("read"); o->second.pos += n; ret(n);)
    /* controller */
    F(scePad2Init, ret(1);) F(scePad2CreateSocket, note("controller: socket for port %d", M32(A0 + 4)); ret(M32(A0 + 4) ? 1 : 0);) F(scePad2GetState, ret(A0 == 0 ? 1 : 0);) F(scePad2GetButtonProfile, if (A0) return ret(0); memset(RAM + (A1 & 0x1FFFFFF), 0xFF, 4); ret(4);)
    F(scePad2Read, if (A0) return ret(0); warp(); u8* d = RAM + (A1 & 0x1FFFFFF); memset(d, 0, 18); const u16 k = ~pad.buttons; d[0] = k; d[1] = k >> 8; d[2] = pad.rx; d[3] = pad.ry; d[4] = pad.lx; d[5] = pad.ly; ret(18);) F(sceVibSetActParam, ret(1);) F(sceVibGetProfile, if (A0) return ret(0); M8(A1) = 3; ret(1);)
    /* picture: nothing is drawn */
    F(sceGsResetGraph, once("sceGsResetGraph"); ret(0);) F(sceGsResetPath, ret(0);) F(sceGsSetDefDispEnv, once("sceGsSetDefDispEnv"); ret(0);) F(sceGsPutDispEnv, ret(0);) F(sceGsSyncPath, ret(0);) 
    /* the packet that announces a picture for the graphics chip, and sending both: as the library in the game does it (0x2f28b8, 0x2f2be0) */
    F(sceGsSetDefLoadImage, const u32 m = A3 & 0xFFFF, x = (u32)C->g[8] & 0xFFFF, y = (u32)C->g[9] & 0xFFFF; const int w = (int16_t)C->g[10], h = (int16_t)C->g[11]; int n = 0;
        switch (m) { case 0: case 0x30: n = w * h >> 2; break; case 1: case 0x31: n = w * h * 3 >> 4; break; case 2: case 0xA: case 0x32: case 0x3A: n = w * h >> 3; break; case 0x13: case 0x1B: n = w * h >> 4; break; case 0x14: case 0x24: case 0x2C: n = w * h >> 5; break; }
        if (n > 0x7FFF) { note("picture too large for the graphics chip: %d x %d", w, h); return ret(0); } u64* p = (u64*)gm_host(A0); const u64 v[12] = {4 | 1ull << 60, 0xE, (u64)(A1 & 0xFFFF) << 32 | (u64)(A2 & 0xFFFF) << 48 | (u64)m << 56, 0x50, (u64)x << 32 | (u64)y << 48, 0x51, (u64)(u16)w | (u64)(u16)h << 32, 0x52, 0, 0x53, (u64)(n & 0x7FFF) | 0x8000 | 1ull << 59, 0};
        memcpy(p, v, sizeof(v)); ret(6);) static std::map<u32, std::array<u32, 6>> readback;
    F(sceGsSetDefStoreImage, readback[A0] = {A3 & 0xFFFF, (u32)C->g[10] & 0xFFFF, (u32)C->g[11] & 0xFFFF, A1 & 0xFFFF, (u32)C->g[8] & 0xFFFF, (u32)C->g[9] & 0xFFFF}; static std::set<u64> seen; const u32 w = (u32)C->g[10], h = (u32)C->g[11]; if (seen.insert((u64)A1 << 40 ^ (u64)A3 << 32 ^ w << 16 ^ h).second) note("picture %ld: the game reads back %d x %d at %d,%d from %x width %d format %x (called from %s)", frames, w, h, (u32)C->g[8], (u32)C->g[9], A1, A2, A3, where((u32)C->g[31])); ret(0);) F(sceGsExecLoadImage, gfx_image(A0, A1); ret(0);) 
    /* Reading back from the graphics chip. The one use while playing (0x1faea8): the depth around the sun; nearer (larger) than the sun = something is in front of it. The game compares each value with the sun's own (in the caller's memory, 0x28 before the packet, times 16) and only counts: so every point is answered with nearest or farthest */
    F(sceGsExecStoreImage, auto r = readback.find(A0); if (r != readback.end() && (r->second[0] & 0x30) == 0x30) { const auto& q = r->second; const u32 m = q[0], n = m == 0x30 ? 4 : m == 0x31 ? 3 : 2; u32 seen[8], z; memcpy(&z, gm_host(A0 - 0x28), 4); sun_question(q[4], q[5], q[1], q[2], z >> 4, seen); u8* o = (u8*)gm_host(A1); for (u32 i = 0; i < q[1] * q[2]; i++) memset(o + i * n, i < 256 && seen[i >> 5] >> (i & 31) & 1 ? 0 : 0xFF, n); } else if (r != readback.end() && !gfx_reorder(A1, r->second[3], r->second[0], r->second[1], r->second[2])) gfx_keep(A1 & 0x1FFFFFF, r->second[3], r->second[0], r->second[1], r->second[2]); ret(0);)
    F(sceGsSyncV, const long f = frames; wait_until([f] { return frames != f; }); ret(frames & 1);) F(sceGsSyncVCallback, const u32 o = vcall; vcall = A0; note("picture callback: %s", where(vcall)); ret(o);) F(sceVpu0Reset, ret(0);)
    static const u32 CH[10] = {0x10008000, 0x10009000, 0x1000A000, 0x1000B000, 0x1000B400, 0x1000C000, 0x1000C400, 0x1000C800, 0x1000D000, 0x1000D400};
    F(sceDmaReset, ret(0);) F(sceDmaGetChan, ret(CH[A0 % 10]);) F(sceDmaSync, ret(0);) F(sceDmaSend, u8* h = gm_host(A0); *(u32*)(h + 0x30) = A1; *(u32*)(h) |= 0x104; dma_send(A0); ret(0);)
}
bool card_call(const std::string& n);
void lib_counts(void) { for (auto& [n, c] : count) if (c > 200) printf("  %s %ld\n", n.c_str(), c); }
long st_lib; void (*lib_find(const char* n))(void) { auto f = L.find(n); return f == L.end() ? NULL : f->second; }
bool lib_call(const char* n) { st_lib++; auto f = L.find(n); if (f == L.end()) return card_call(n); count[n]++; f->second(); return true; }
/* Steps a second. The game itself says how many refreshes it waits between two steps besides the one it always takes (0x349E1C; its normal value 0x35EB54): 1 = 30 a second, 0 = 60, as in its pause menu. It measures how long a step
 * took and moves everything by that (0x349E10), so 60 is not faster, only smoother. rate_sixty: the player wants 60; rate_behind: this step may take two refreshes, because the console is late */
bool rate_sixty = false, rate_behind = false;
/* rate_log: what was set for each step, in runs: value (bit 0 = this step takes two refreshes, bit 1 = 60 is on) in the low 2 bits, how many steps above. The app writes it down (play.bin), so the PC can play a session with 60 again step by step.
 * rate_plan: the same, to be played; or for old recordings only how many refreshes a step took on average (rate_mean: from this picture on) */
std::vector<u32> rate_log, rate_plan; std::vector<std::pair<long, float>> rate_mean;
#ifndef __3DS__
static struct RatePlan { RatePlan() { if (const char* n = getenv("RATES")) { FILE* f = fopen(n, "rb"); u32 v; while (f && fread(&v, 4, 1, f) == 1) rate_plan.push_back(v); if (f) fclose(f); } if (const char* n = getenv("READS")) { FILE* f = fopen(n, "rb"); u16 v; while (f && fread(&v, 2, 1, f) == 1) disc_plan.push_back(v); if (f) fclose(f); } if (const char* n = getenv("RHYTHM")) { FILE* f = fopen(n, "r"); long p; float q; while (f && fscanf(f, "%ld %f", &p, &q) == 2) rate_mean.push_back({p, q}); if (f) fclose(f); } } } rate_plan_;
#endif
static void rate(void)
{
#ifndef __3DS__
    static const long at = getenv("SIXTY") ? atol(getenv("SIXTY")) : -1; rate_sixty = at >= 0 && frames >= at; static const long mix = getenv("SIXTYMIX") ? atol(getenv("SIXTYMIX")) : 0; if (mix) rate_behind = frames % mix == 0;
#endif
    if (!rate_plan.empty()) { static size_t i = 0; static u32 n = 0; while (i < rate_plan.size() && n >= rate_plan[i] >> 2) i++, n = 0; if (i < rate_plan.size()) { rate_behind = rate_plan[i] & 1; rate_sixty = rate_plan[i] >> 1 & 1; n++; } }
    else if (!rate_mean.empty()) { static size_t i = 0; static float due = 0; while (i + 1 < rate_mean.size() && rate_mean[i + 1].first <= frames) i++; if (frames >= rate_mean[i].first) { rate_sixty = true; due += rate_mean[i].second - 1; rate_behind = due >= .5f; if (rate_behind) due -= 1; } }
    { const u32 v = (rate_sixty && rate_behind) | (u32)rate_sixty << 1; if (rate_log.empty() || (rate_log.back() & 3) != v) { if (rate_log.size() < 60000) rate_log.push_back(v); } if (rate_log.size() < 60000) rate_log.back() += 4; }
    static bool was = false; if (!rate_sixty && !was) return; u32 &now_ = *(u32*)gm_host(0x349E1C), &normal = *(u32*)gm_host(0x35EB54); if (now_ > 1 || normal > 1) return;      /* something else: hands off */
    if (rate_sixty) { normal = 0; now_ = rate_behind; } else normal = now_ = 1; was = rate_sixty;
}
void movie_frame(void); void lib_frame(void)
{
    movie_frame();
    rate();
    pad = {0, 128, 128, 128, 128}; for (auto& s : script) if (frames >= s.frame && frames < s.frame + s.len) { pad.buttons |= s.buttons; if (s.lx != 128 || s.ly != 128) { pad.lx = s.lx; pad.ly = s.ly; } }
    if (pad_hook) pad_hook(pad);
    if (vcall) call(vcall, frames);
}

void watch_throw(u32) { die("a C++ exception"); }
void watch_file(u32 a) { static std::string last; const std::string n = text(a); if (n != last && verbose) note("file %s", n.c_str()); last = n; }

/* the movie player: gate7/movie.cpp */
