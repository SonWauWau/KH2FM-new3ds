/* The game's functions one by one, on the same random registers and memory: PS2Recomp's text with my corrections (what tools/mass_test.py compares our code with, word for word) against the
 * emulator Play!, which runs the original machine code from the disc. Reason: the wide test cannot see a mistake that both texts share. A difference does not say who is wrong.
 * func [seeds]; ONLY=address,address; MOD=ovl_shop: that overlay. Built and started by func.sh */
#define main mass_main
#include "../../gate2/mass_test.cpp"
#undef main
#include "core.h"
#include <fenv.h>
#include <string>
#include <unordered_map>
struct Trap { char kind; u32 at, x, lo, hi; std::string name; }; static std::vector<Trap> traps; static std::unordered_map<u32, u32> where; enum { TRAPS = 0x20000 }; static bool TAME;
static size_t cur; static const char* hwbad; static u32 hwat;
/* hardware: the emulator reads and writes in pieces of 32 bits. It must do the same accesses in the same order as the other side did (hws[0]) */
static const Hw* entry(u32 a, bool write) { hwat = a; if (cur >= hws[0].size()) { hwbad = "one hardware access too many"; return 0; } const Hw& e = hws[0][cur]; const u32 n = e.n & 0xFF; if (a < e.a || a >= e.a + n || (e.n >> 8 & 1) != write) { hwbad = "another hardware access"; return 0; } if (a + 4 >= e.a + n) cur++; return &e; }
static u32 hwread(u32 a) { const Hw* e = entry(a, false); return e ? (u32)(e->v >> 8 * (a - e->a)) : 0; }
static void hwwrite(u32 a, u32 v) { const Hw* e = entry(a, true); if (!e) return; const u32 n = e->n & 0xFF, m = n >= 4 ? ~0u : (1u << 8 * n) - 1; if (((u32)(e->v >> 8 * (a - e->a)) ^ v) & m) hwbad = "another value to the hardware"; }
static void to_core(const R5900Context& c, CoreRegs& k)
{
    memcpy(k.r, c.r, sizeof(k.r)); k.hi = c.hi; k.lo = c.lo; k.hi1 = c.hi1; k.lo1 = c.lo1; k.sa = c.sa; memcpy(k.f, c.f, 128); k.fa = gm_f2b(c.f_acc); k.cc = c.fcr31 >> 23 & 1; memcpy(k.vf, c.vu0_vf, 512); memcpy(k.acc, &c.vu0_acc, 16); k.q = gm_f2b(c.vu0_q); k.rr = 0x3F800000u | mix(1, 2) & 0x7FFFFF; k.clip = 0; k.pc = c.pc;
}
static void core_stand_in(CoreRegs& k, u32 target, bool lib)
{
    const int n = note(1, target, lib); Given& G = given[1][n]; const u64* W = lib ? opq_w : ind_w;
    for (int i = 0; i < 32; i++) { G.g[i] = k.r[i][0]; G.h[i] = k.r[i][1]; memcpy(&G.f[i], &k.f[i], 4); if (i && is(W, i)) k.r[i][0] = newg(n, i, 0); if (i && is(W, 32 + i)) k.r[i][1] = newg(n, i, 1); if (is(W, 64 + i)) k.f[i] = gm_f2b(newf(n, i)); }
}
/* 0: came back; otherwise what happened */
static const char* play(u32 a, CoreRegs& k)
{
    core_set(k); cur = 0; hwbad = 0; static char msg[80];
    for (;;) {
        u32 at = 0; const int r = core_run(600000000, &at); if (r == 0) return "does not end"; if (r < 0) return "stops with an exception"; if (at == 0x100008) { core_get(k); return 0; }
        u32 i = (at - TRAPS) / 4; if (auto w = where.find(at); w != where.end()) i = w->second; if (i >= traps.size()) { sprintf(msg, "runs into a system call at %x", at); return msg; } const Trap& t = traps[i]; core_get(k); u32 ra = (u32)k.r[31][0]; static bool tr = getenv("TRACE"); if (tr) printf("  stop %c at %x %s, returns to %x, sp %x, v0 %x a0 %x a1 %x a2 %x\n", t.kind, t.at, t.name.c_str(), ra, (u32)k.r[29][0], (u32)k.r[2][0], (u32)k.r[4][0], (u32)k.r[5][0], (u32)k.r[6][0]);
        switch (t.kind) {
        case 'L': core_stand_in(k, named(t.name.c_str()), true); k.pc = ra; break;
        case 'S': core_stand_in(k, named("runtime->handleSyscall"), true); k.pc = t.at + 4; break;
        case 'J': core_stand_in(k, t.x, false); k.pc = t.at + 8; break;
        case 'T': core_stand_in(k, t.x, false); k.pc = ra; break;
        case 'C': core_stand_in(k, (u32)k.r[t.x][0], false); k.pc = t.at + 8; break;
        case 'R': { const u32 to = (u32)k.r[t.x][0]; if (to >= t.lo && to < t.hi) k.pc = to; else { core_stand_in(k, to, false); k.pc = ra; } } break;
        }
        core_set(k);      /* (sets the processor anew: the condition flags of the vector unit are not kept over a call, no program can want that) */
    }
}
extern int mass_far, mass_cmp; struct PSum { long cmps, far_, roots, ran, runs, skipped, badruns, badroots, others, farbad; };
static void pworker(int id, int n, int seeds, PSum& S)
{
    core_init(ram, hwread, hwwrite); Pages P, Q; long lines = 0; char name[16]; static const char* only = getenv("ONLY"); fesetround(FE_TOWARDZERO); _mm_setcsr(csr);
    for (int x = id; x < nfuns; x += n) {
        const Fun& F = funs[x]; if (!F.top || F.a == 0x100008 || only && !strstr(only, (sprintf(name, "%x", F.a), name))) continue; int done = 0, bad = 0, said = 0; S.roots++;
        #define TELL(...) do { if (said++ < 3 && (only || lines++ < 4000)) { printf("%s%x seed %d: ", isfar ? "FAR " : mass_cmp0 ? "CMP " : "", F.a, s); printf(__VA_ARGS__); puts(""); } } while (0)
        for (int s = 0; s < seeds; s++) {
            const int so = (x + s) % SOUPS; rs = x * 7919 + s * 104729 + 1; for (int i = 0; i < 5; i++) rnd(); registers(F); salt = rs;
            hws[0].clear(); vrr = 0x3F800000u | mix(1, 2) & 0x7FFFFF; ngiven[0] = 0; old.on = false; unmark(); map(so); o = o0; mass_far = mass_cmp = 0; if (guarded(30, [&] { F.orig(ram, &o, 0); }) || o.pc != 0x100008 || unset) { S.skipped++; continue; }
            changed(P); bool code = false; for (auto& p : P) if (p.first >= 0x20 && p.first < 0x37A) code = p.first < 0x31A || code; { static u32 top = 0; if (!top) { top = 1; for (int q = 0; q < nfuns; q++) if (funs[q].a >= 0x1F18000 && funs[q].a / 4096 > top) top = funs[q].a / 4096; } for (auto& p : P) if (p.first >= 0x1F18 && p.first <= top) code = true; } if (code) { S.skipped++; continue; }      /* wrote over the program */
            S.runs++; done++; const bool isfar = mass_far; const int mass_cmp0 = mass_cmp; S.far_ += isfar; S.cmps += mass_cmp > 0; int b0 = bad; ngiven[1] = 0; map(so); CoreRegs k, w; to_core(o0, k); k.vf[0][0] = k.vf[0][1] = k.vf[0][2] = 0; k.vf[0][3] = 0x3F800000; const char* e = 0; if (guarded(20000, [&] { e = play(F.a, k); })) e = "wild access"; _mm_setcsr(csr);
            if (e && only) { changed(Q); map(so); int c = 0; for (auto& pg : Q) { auto it = P.find(pg.first); const u32* b = it != P.end() ? it->second.data() : (const u32*)(ram + pg.first * 4096); for (int v = 0; v < 1024; v++) if (pg.second[v] != b[v] && c++ < 40) printf("   AT THAT MOMENT %x: %08x, the other side in the end %08x\n", pg.first * 4096 + v * 4, pg.second[v], b[v]); } }
            if (e) { TELL("%s", e); if (isfar) S.farbad++; else { bad++; S.badruns++; } map(so); continue; }
            changed(Q); map(so); if (hwbad) { bad++; TELL("%s at %x (number %zu of %zu)", hwbad, hwat, cur, hws[0].size()); } else if (cur != hws[0].size()) { bad++; TELL("%zu hardware accesses, expected %zu", cur, hws[0].size()); }
            if (ngiven[0] != ngiven[1]) { bad++; TELL("%d calls, expected %d", ngiven[1], ngiven[0]); }
            for (int c = 0; c < ngiven[0] && c < ngiven[1] && bad == b0; c++) {
                const Given &a = given[0][c], &b = given[1][c]; const u64* R = a.lib ? opq_r : ind_r; if (a.target != b.target) { bad++; TELL("call %d goes to %x, expected %x", c, b.target, a.target); break; }
                for (int i = 1; i < 32; i++) { if (is(R, i) && a.g[i] != b.g[i]) { bad++; TELL("call %d (to %x) gets register %d %016llx, expected %016llx", c, a.target, i, (long long)b.g[i], (long long)a.g[i]); } if (is(R, 32 + i) && a.h[i] != b.h[i]) { bad++; TELL("call %d gets high half of %d %016llx, expected %016llx", c, i, (long long)b.h[i], (long long)a.h[i]); } }
                for (int i = 0; i < 32; i++) if (is(R, 64 + i) && gm_f2b(a.f[i]) != gm_f2b(b.f[i])) { bad++; TELL("call %d gets f%d %08x, expected %08x", c, i, gm_f2b(b.f[i]), gm_f2b(a.f[i])); }
            }
            const u32 sp = (u32)half(o0, 29, 0);
            for (int j = 0; j < 2 && bad == b0; j++) for (auto& pg : j ? Q : P) {
                auto& other = j ? P : Q; auto it = other.find(pg.first); if (j && it != other.end()) continue; const u32* a = pg.second.data(); const u32* b = it != other.end() ? it->second.data() : (const u32*)(ram + pg.first * 4096);
                for (int v = 0; v < 1024; v++) if (a[v] != b[v]) { const u32 at = pg.first * 4096 + v * 4; if (at >= STACK && at < sp) continue; if (bad - b0 < 3) TELL("memory %x is %08x, expected %08x", at, j ? a[v] : b[v], j ? b[v] : a[v]); bad++; }
            }
            to_core(o, w); if (bad == b0) for (int i = 1; i < 32; i++) {
                if (k.r[i][0] != w.r[i][0]) { if (is(F.need, i)) { bad++; TELL("register %d is %016llx, expected %016llx", i, (long long)k.r[i][0], (long long)w.r[i][0]); } else S.others++; }
                if (k.r[i][1] != w.r[i][1]) { if (is(F.need, 32 + i)) { bad++; TELL("high half of %d is %016llx, expected %016llx", i, (long long)k.r[i][1], (long long)w.r[i][1]); } else S.others++; }
                for (int q = 0; q < 4; q++) if (k.vf[i][q] != w.vf[i][q]) { if (is(F.need, 96 + 4 * i + q)) { bad++; TELL("vf%d.%d is %08x, expected %08x", i, q, k.vf[i][q], w.vf[i][q]); } else S.others++; }
            }
            if (bad == b0) for (int i = 0; i < 32; i++) if (k.f[i] != w.f[i]) { if (is(F.need, 64 + i)) { bad++; TELL("f%d is %08x, expected %08x", i, k.f[i], w.f[i]); } else S.others++; }
            if (bad != b0) { if (isfar) { S.farbad++; bad = b0; } else S.badruns++; }
        }
        if (done) S.ran++; if (bad) { S.badroots++; printf("BAD %x %d runs\n", F.a, bad); }
    }
}
int main(int argc, char** argv)
{
    const int seeds = argc > 1 ? atoi(argv[1]) : 20, W = getenv("ONE") ? 1 : 15; setvbuf(stdout, 0, _IOLBF, 0); BIG = getenv("BIG"); _mm_setcsr(_mm_getcsr() | 0xE040); csr = _mm_getcsr();
    char path[300], l[300]; sprintf(path, "%s/kh2-3ds/build/play/traps.txt", getenv("HOME")); FILE* f = fopen(path, "r"); if (!f) return 3;
    while (fgets(l, sizeof(l), f)) { Trap t{}; char nm[200] = ""; t.kind = l[0]; if (t.kind == 'L') sscanf(l + 2, "%x %199[^\n]", &t.at, nm); else if (t.kind == 'J' || t.kind == 'T') sscanf(l + 2, "%x %x", &t.at, &t.x); else if (t.kind == 'S') sscanf(l + 2, "%x", &t.at); else sscanf(l + 2, "%x %d %x %x", &t.at, &t.x, &t.lo, &t.hi); t.name = nm; traps.push_back(t); } fclose(f);
    for (int s = 0; s < SOUPS; s++) {
        soup(s); u32* m = (u32*)((uint8_t*)mmap(0, SIZE + 2 * PAD, PROT_READ | PROT_WRITE, MAP_SHARED, fds[s], 0) + PAD); if (TRAPS + traps.size() * 4 > 0x100000) return 4; if (const char* o = getenv("MOD"); o && strcmp(o, "main")) { sprintf(path, "%s/kh2-3ds/assets/ovl/%s.x", getenv("HOME"), o); FILE* f = fopen(path, "rb"); if (!f || !fread((uint8_t*)m + 0x1F18000, 1, 0xE0000, f)) return 5; fclose(f); } m[0x100008 / 4] = 12;
        for (size_t i = 0; i < traps.size(); i++) { const Trap& t = traps[i]; const u32 to = TRAPS + i * 4; m[to / 4] = 12; m[t.at / 4] = (t.kind == 'J' || t.kind == 'C' ? 3u << 26 : 2u << 26) | to >> 2; if (t.kind == 'L' || t.kind == 'S') { m[t.at / 4] = 12; where[t.at] = i; } }
    }
    PSum* T = (PSum*)mmap(0, W * sizeof(PSum), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); int crashed = 0;
    for (int i = 0; i < W; i++) if (!fork()) { static uint8_t st[1 << 16]; stack_t ss = {st, 0, sizeof(st)}; sigaltstack(&ss, 0); struct sigaction a = {}; a.sa_sigaction = onsig; a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER; for (int s : {SIGSEGV, SIGBUS, SIGABRT, SIGVTALRM, SIGFPE, SIGILL}) sigaction(s, &a, 0); pworker(i, W, seeds, T[i]); fflush(stdout); _exit(0); }
    for (int i = 0; i < W; i++) { int st; wait(&st); if (!WIFEXITED(st) || WEXITSTATUS(st)) crashed++; }
    PSum A{}; for (int i = 0; i < W; i++) for (size_t j = 0; j < sizeof(PSum) / sizeof(long); j++) ((long*)&A)[j] += ((long*)&T[i])[j];
    printf("%ld of the runs use numbers beyond the PC's range, %ld of these are different; %ld compare such a number\n%ld functions, %ld ran; %ld runs compared, %ld not counted; different, of the others: %ld runs in %ld functions; differences in registers nobody reads: %ld; workers that crashed: %d\n", A.far_, A.farbad, A.cmps, A.roots, A.ran, A.runs, A.skipped, A.badruns, A.badroots, A.others, crashed); return A.badruns || crashed;
}
