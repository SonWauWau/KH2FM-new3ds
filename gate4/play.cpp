/* PC only: somebody steers.  REPLAY=file: a recording (os.h Rec), also one from the 3DS.  REC=file: writes one.
 * EXPLORE="SEED FROM": an explorer: runs to the points in GOALS (file with "x z" per line) and to the parts of the room where it was least, jumps, hits, talks, turns the camera; only buttons that the app has (no START, no SELECT) */
#ifndef __3DS__
#include "os.h"
#include <math.h>
#include <algorithm>
#include <random>
#include "../gate6/window.h"
void warp_add(const unsigned* v);
namespace {      /* live.cpp has a "Start", too: without this the linker keeps only one of them, silently */
static std::vector<Rec> replay; static size_t pos = 0; static FILE* rec; static Pad old = {0, 128, 128, 128, 128}; static bool any = false; static long from_ = -1; static std::mt19937 rnd; struct P { float x, z; }; static std::vector<P> goals; static std::map<std::pair<int, int>, int> seen;
static int r(int a, int b) { return a + (int)(rnd() % (u32)(b - a)); }
static float f32(u32 a) { const u32 v = M32(a); float f; memcpy(&f, &v, 4); return f; }
static void explore(Pad& p)
{
    static P goal, last; static long until = 0, moved = 0, press = 0, rest = 0; static float turn = -2.4f, stick = 0, len = 1; static u16 b = 0; static int rx = 128, ry = 128; static bool wild = false, have = false; const u32 pl = M32(0x341708); if (!pl) { have = false; if (frames >= press) { if (b) b = 0, press = frames + r(6, 40); else b = r(0, 5) ? 0x2000 : 0x4000, press = frames + r(3, 8); } p.buttons = b; return; }      /* a conversation or a scene: go on */
    const P me = {f32(pl + 0x70), f32(pl + 0x78)}; const float gx = goal.x - me.x, gz = goal.z - me.z;
    if (frames % 8 == 0) {
        if (have) { const float dx = me.x - last.x, dz = me.z - last.z; if (hypotf(dx, dz) > 25) { moved = frames; if (len > 0) turn = atan2f(dz, dx) - stick; } } last = me; have = true; seen[{(int)floorf(me.x / 300), (int)floorf(me.z / 300)}]++;
        if (frames >= until || hypotf(gx, gz) < 100) {
            if (hypotf(gx, gz) < 100 && r(0, 3)) rest = frames + r(20, 90);
            if (!goals.empty() && r(0, 2)) goal = goals[r(0, goals.size())]; else { int best = 1 << 30; for (int i = 0; i < 40; i++) { const P q = {me.x + r(-2500, 2500), me.z + r(-2500, 2500)}; auto s = seen.find({(int)floorf(q.x / 300), (int)floorf(q.z / 300)}); const int n = s == seen.end() ? 0 : s->second; if (n < best) best = n, goal = q; } }
            until = frames + r(300, 1200); wild = false;
        }
        const bool stuck = frames - moved > 40; if (stuck && frames % 48 == 0) wild = !wild, stick = r(0, 628) / 100.f;
        if (!wild) stick = atan2f(goal.z - me.z, goal.x - me.x) - turn;
        len = frames < rest ? 0 : r(0, 12) ? 1 : r(30, 100) / 100.f;
        if (r(0, 14) == 0) rx = r(0, 2) ? r(0, 256) : 128, ry = r(0, 3) ? 128 : r(0, 256); else if (r(0, 6) == 0) rx = ry = 128;
    }
    if (frames >= press) { static const u16 all[] = {0x4000, 0x4000, 0x4000, 0x2000, 0x2000, 0x1000, 0x1000, 0x1000, 0x8000, 0x8000, 0x0400, 0x0800, 0x0100, 0x0200, 0x0010, 0x0020, 0x0040, 0x0080}; const bool long_ = frames - moved > 240; if (b) b = 0, press = frames + r(6, long_ ? 20 : 150); else b = all[r(0, 18)], press = frames + r(3, 14); }
    p.buttons = b; p.rx = rx; p.ry = ry; p.lx = std::clamp(128 + (int)lroundf(127 * len * cosf(stick)), 0, 255); p.ly = std::clamp(128 - (int)lroundf(127 * len * sinf(stick)), 0, 255);
}
/* SCRIPT=file: one command a line. at PICTURE | wait N | warp WORLD ROOM ENTRANCE MAP FIGHT EVENT (hex) | go X Z [LONGEST] | press BUTTONS [LONG] | mash BUTTONS N (again and again) | play [LONGEST]: until the player can walk (conversations are clicked away) | say TEXT | poke ADDRESS VALUE (hex) BYTES | look X Y N (camera stick) | end */
struct Cmd { std::string op; std::vector<std::string> a; }; static std::vector<Cmd> script; static size_t at_ = 0; static long since_ = -1; static FILE* warpfile;
static u32 player(void) { return M32(0x341708); }
static void run_script(Pad& p)
{
    static long calm = 0; static float turn = -2.4f, stick = 0; static P last; static long moved = 0; static bool wild = false; p = {0, 128, 128, 128, 128};
    for (;;)
    {
        if (at_ >= script.size()) return; const Cmd& c = script[at_]; if (since_ < 0) { since_ = frames; moved = frames; wild = false; calm = 0; if (verbose) printf("SCRIPT %ld %s%s%s%s%s\n", frames, c.op.c_str(), c.a.empty() ? "" : " ", c.a.empty() ? "" : c.a[0].c_str(), c.a.size() < 2 ? "" : " ", c.a.size() < 2 ? "" : c.a[1].c_str()); }
        auto num = [&](size_t i, long d) { return i < c.a.size() ? atol(c.a[i].c_str()) : d; }; auto hex = [&](size_t i) { return i < c.a.size() ? (unsigned)strtoul(c.a[i].c_str(), 0, 16) : 0u; }; const long t = frames - since_; bool next = false;
        if (c.op == "at") next = frames >= num(0, 0); else if (c.op == "wait") next = t >= num(0, 60);
        else if (c.op == "story") { printf("STORY %ld", frames); for (int w = 0; w < 19; w++) for (int i = 0; i < 256; i++) if (M32(0x32D7C0 + w * 32 + i / 32 * 4) >> (i & 31) & 1) printf(" %x", w << 10 | i); printf("; menus"); for (int i = 0; i < 256; i++) if (M32(0x32DEC0 + i / 32 * 4) >> (i & 31) & 1) printf(" %x", i); printf("\n"); next = true; }      /* the story flags that are set */
        else if (c.op == "say") { if (frames & 1) return; printf("SCRIPT says %s, picture %ld\n", c.a.empty() ? "" : c.a[0].c_str(), frames); next = true; }
        else if (c.op == "end") { printf("SCRIPT over, picture %ld\n", frames); fflush(stdout); exit(0); }
        else if (c.op == "warp") { unsigned v[6]; for (int i = 0; i < 6; i++) v[i] = hex(i); warp_add(v); if (warpfile) { fprintf(warpfile, "%ld %x %x %x %x %x %x;\n", frames, v[0], v[1], v[2], v[3], v[4], v[5]); fflush(warpfile); } next = true; }
        else if (c.op == "put") { unsigned v[6] = {0xF2u, (unsigned)num(0, 0), (unsigned)num(1, 0), (unsigned)num(2, 0), 0, 0}; warp_add(v); if (warpfile) { fprintf(warpfile, "%ld %x %x %x %x %x %x;\n", frames, v[0], v[1], v[2], v[3], v[4], v[5]); fflush(warpfile); } next = true; }
        else if (c.op == "flags" || c.op == "call") { unsigned v[6] = {c.op == "call" ? 0xF1u : 0xF0u, hex(0), c.op == "call" ? hex(1) : std::max(hex(0), hex(1)), hex(2), hex(3), hex(4)}; warp_add(v); if (warpfile) { fprintf(warpfile, "%ld %x %x %x %x %x %x;\n", frames, v[0], v[1], v[2], v[3], v[4], v[5]); fflush(warpfile); } next = true; }
        else if (c.op == "poke") { unsigned v[6] = {0xF3u, hex(0), hex(1), (unsigned)num(2, 1), 0, 0}; warp_add(v); if (warpfile) { fprintf(warpfile, "%ld %x %x %x %x %x %x;\n", frames, v[0], v[1], v[2], v[3], v[4], v[5]); fflush(warpfile); } next = true; }
        else if (c.op == "press") { const long n = num(1, 6); if (t < n) p.buttons = hex(0); next = t >= n + 10; }
        else if (c.op == "mash") { if (t % 24 < 6) p.buttons = hex(0); next = t >= num(1, 60); }
        else if (c.op == "look") { p.rx = num(0, 128); p.ry = num(1, 128); next = t >= num(2, 30); }
        else if (c.op == "play") { const bool ok = player() && !window_text(RAM, nullptr); calm = ok ? calm + 1 : 0; if (!ok && t % 24 < 6) p.buttons = 0x2000; next = calm > 60 || t > num(0, 3000); if (next && calm <= 60) printf("SCRIPT %ld play: gave up\n", frames); }
        else if (c.op == "go")
        {
            const P goal = {(float)atof(c.a[0].c_str()), (float)atof(c.a[1].c_str())}; const u32 pl = player(); if (pl) { const P me = {f32(pl + 0x70), f32(pl + 0x78)}; const float d = hypotf(goal.x - me.x, goal.z - me.z);
                if (t % 8 == 0) { if (t) { const float dx = me.x - last.x, dz = me.z - last.z; if (hypotf(dx, dz) > 15) { moved = frames; turn = atan2f(dz, dx) - stick; } } last = me; if (frames - moved > 60 && t % 48 == 0) wild = !wild, stick = r(0, 628) / 100.f; if (!wild) stick = atan2f(goal.z - me.z, goal.x - me.x) - turn; }
                const float len = d < 150 ? .5f : 1; p.lx = std::clamp(128 + (int)lroundf(127 * len * cosf(stick)), 0, 255); p.ly = std::clamp(128 - (int)lroundf(127 * len * sinf(stick)), 0, 255); next = d < num(3, 45); if (next || t > num(2, 1500)) printf("SCRIPT %ld go: %s, at %.0f %.0f, %.0f away\n", frames, next ? "there" : "gave up", me.x, me.z, d); } next |= t > num(2, 1500); if (next) p.lx = p.ly = 128;
        }
        else { printf("SCRIPT: what is %s?\n", c.op.c_str()); exit(1); }
        if (!next) return; at_++; since_ = -1; if (c.op == "press" || c.op == "go" || c.op == "warp" || c.op == "flags" || c.op == "call" || c.op == "put" || c.op == "poke") return;
    }
}
static void hook(Pad& p)
{
    if (!script.empty()) { if (at_ == 0 && since_ < 0 && script[0].op == "at" && frames < atol(script[0].a[0].c_str())) goto end; run_script(p); } else
    if (!replay.empty()) { if (frames < (long)replay[0].frame) goto end; while (pos + 1 < replay.size() && (long)replay[pos + 1].frame <= frames) pos++; const Rec& q = replay[pos]; p = {q.buttons, q.rx, q.ry, q.lx, q.ly}; }
    else if (from_ >= 0 && frames >= from_) explore(p); else goto end;
    if (rec && (!any || memcmp(&p, &old, sizeof(Pad)))) { const Rec q = {(u32)frames, p.buttons, p.rx, p.ry, p.lx, p.ly, 0}; fwrite(&q, sizeof(q), 1, rec); fflush(rec); any = true; old = p; }
end:;
    /* message windows: the rule of gate6/window.h, and does it miss any? "BLOCKED": the stick is pushed, Roxas stays where he is, and no window is open: a wall, or a window of an unknown type */
    static u32 was = 0; static long since = 0, still = 0; static float x, z; static bool told = false; int n = 0; const u32 t = window_text(RAM, &n), pl = M32(0x341708); if (t != was) { if (verbose) printf("WINDOW %ld %x (%d blocks)%s\n", frames, t, n, pl ? "" : ", a scene"); was = t; since = frames; }
    const float nx = pl ? f32(pl + 0x70) : 0, nz = pl ? f32(pl + 0x78) : 0; if (!pl || t || hypotf(nx - x, nz - z) > 5 || abs(p.lx - 128) + abs(p.ly - 128) < 90) still = frames, x = nx, z = nz, told = false; if (frames - still > 90 && !told) { told = true; if (verbose) printf("BLOCKED %ld at %.0f %.0f\n", frames, nx, nz); }
    (void)since;
}
static struct Start { Start() {
    if (const char* e = getenv("REPLAY")) { if (FILE* f = fopen(e, "rb")) { Rec q; while (fread(&q, sizeof(q), 1, f) == 1) replay.push_back(q); fclose(f); } if (replay.empty()) { printf("REPLAY: nothing in %s\n", e); exit(1); } printf("REPLAY: %zu changes from picture %u to %u\n", replay.size(), replay[0].frame, replay.back().frame); }
    if (const char* e = getenv("EXPLORE")) { unsigned s = 0; if (sscanf(e, "%u %ld", &s, &from_) != 2) { printf("EXPLORE=\"SEED FROM\"\n"); exit(1); } rnd.seed(s); if (const char* g = getenv("GOALS")) if (FILE* f = fopen(g, "r")) { P q; while (fscanf(f, "%f %f", &q.x, &q.z) == 2) goals.push_back(q); fclose(f); } }
    if (const char* e = getenv("SCRIPT")) if (FILE* f = fopen(e, "r")) { char l[400]; while (fgets(l, sizeof(l), f)) { Cmd c; for (char* k = strtok(l, " \n"); k && *k != '#'; k = strtok(nullptr, " \n")) if (c.op.empty()) c.op = k; else c.a.push_back(k); if (!c.op.empty()) script.push_back(c); } fclose(f); if (const char* q = getenv("REC")) warpfile = fopen((std::string(q) + ".warp").c_str(), "w"); }
    if (replay.empty() && from_ < 0 && script.empty()) return; if (const char* e = getenv("REC")) rec = fopen(e, "wb"); pad_hook = hook;
} } start;
}
#endif
