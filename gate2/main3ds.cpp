/* Gate 2: how slow is translated code on the New 2DS XL? Every version of the 20 test functions is checked against the PC's results, then
 * timed twice: hot (its code is in the 16 KB instruction cache) and cold (the cache is filled with other code before every call).
 * The fastest pass counts; the cost of the empty test loop is taken off. Results: screen and sdmc:/kh2gate2/result.txt */
#include <3ds.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "common.h"
#include "lean_rt.h"
#include "pcsums.inc"                              /* static const uint32_t pcsum[]: from build_pc.sh */
extern const Variant orig_Os, orig_O2, lean_small, lean_fast, lean_nochk, lean_size;
extern "C" void evict_code(void);
u32 __ctru_linear_heap_size = 4u << 20, __ctru_heap_size = 8u << 20;      /* the rest of the address room is for fixed() */
static bool fixed(u32 at, u32 size) { u32 a = 0; return R_SUCCEEDED(svcControlMemory(&a, at, 0, size, MEMOP_ALLOC, (MemPerm)(MEMPERM_READ | MEMPERM_WRITE))) && a == at; }
enum { NV = 7 };
static const Variant* const vs[NV] = {0, &orig_Os, &orig_O2, &lean_small, &lean_fast, &lean_size, &lean_nochk};     /* 0: native */
static const char* const vn[NV] = {"native", "PS2Recomp-Os", "PS2Recomp-O2", "lean-small", "lean-fast", "lean-fast-Os", "nocheck"};
static FILE* out;
static void both(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); if (out) { va_start(a, f); vfprintf(out, f, a); va_end(a); } }
static void file(const char* f, ...) { if (!out) return; va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); }
static uint32_t fpscr(void) { uint32_t v; asm volatile("vmrs %0, fpscr" : "=r"(v)); return v; }
static Args args[16];
static void setup(const Kern& K, int v) { bench_seed(5); const uint32_t p = v ? 0 : (uint32_t)ram; for (int k = 0; k < K.count; k++) K.setup(p, k, &args[k]); }
static uint32_t check(const Kern& K, int v)        /* the same sum as pc_test prints */
{
    uint32_t r[16]; ram_reset(); memset(args, 0, sizeof(args)); setup(K, v);
    for (int k = 0; k < K.count; k++) {
        r[k] = 0;
        if (!v) { r[k] = K.native(&args[k]); if (K.ret == RET_PTR && r[k]) r[k] = unptr(r[k]); }
        else { vs[v]->run(K.addr, &args[k]); if (K.ret == RET_FLOAT) { float f = vs[v]->retf(); memcpy(&r[k], &f, 4); } else if (K.ret != RET_NONE) r[k] = vs[v]->reti(); }
    }
    ptr_skip = !strcmp(K.name, "anim"); uint32_t h = ram_sum(v ? 0 : K.ptrs, 0); for (int k = 0; k < K.count; k++) h = (h ^ r[k]) * 16777619u;
    return h;
}
#define LOOP(call) do { const u64 t = svcGetSystemTick(); for (int k = 0; k < n; k++) { if (cold) evict_code(); call; } const u64 d = svcGetSystemTick() - t; if (d < best) best = d; } while (0)
static __attribute__((noinline)) u32 timed(const Kern& K, int v, int cold, int empty)
{
    u64 best = ~0ull; const int n = K.count;
    for (int p = 0; p < K.passes; p++) {
        if (!empty || !p) setup(K, v);
        if (!v || vs[v]->get) { uint32_t (*volatile f)(const Args*) = empty ? nat_empty : v ? vs[v]->get(K.addr) : K.native; uint32_t (*g)(const Args*) = f; LOOP(g(&args[k])); }
        else if (empty) { void (*e)(const Args*) = vs[v]->empty; LOOP(e(&args[k])); }
        else { void (*r)(uint32_t, const Args*) = vs[v]->run; const uint32_t a = K.addr; LOOP(r(a, &args[k])); }
    }
    return (u32)best;
}
static u32 loop_ticks(void) { u32 best = ~0u; for (int i = 0; i < 5; i++) { u32 n = 300000; const u64 t = svcGetSystemTick(); asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(n) :: "cc"); const u32 d = (u32)(svcGetSystemTick() - t); if (d < best) best = d; } return best; }
int main(void)
{
    gfxInitDefault(); consoleInit(GFX_TOP, NULL);
    mkdir("sdmc:/kh2gate2", 0777); remove("sdmc:/kh2gate2/result_old.txt"); rename("sdmc:/kh2gate2/result.txt", "sdmc:/kh2gate2/result_old.txt"); out = fopen("sdmc:/kh2gate2/result.txt", "w");
    bool n3 = false; APT_CheckNew3DS(&n3); u8 model = 0xFF; cfguInit(); CFGU_GetSystemModel(&model); cfguExit();
    both("KH2 Gate 2 speed test, build " BUILD_ID "\n");
    const uint32_t fp0 = fpscr(); asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000));      /* toward zero, flush denormals */
    osSetSpeedupEnable(false); svcSleepThread(20000000); const u32 slow = loop_ticks(); osSetSpeedupEnable(true); svcSleepThread(20000000); const u32 fast = loop_ticks();
    const double clock = (double)slow / fast;
    both("New 3DS/2DS: %s  model %d  fast clock x%.2f\nfloat mode at start %08lx\n", n3 ? "yes" : "NO", model, clock, (unsigned long)fp0);
    ram = nb = (uint8_t*)GM_RAM;
    if (!fixed(GM_RAM - 0x8000, 0x2010000) || !fixed(GM_CTX, 0x8000)) { both("no memory for 32 MB\n"); goto end; }
    memset(ram, 0, 0x2000000); new ((void*)GM_CTX) LCtx();
    {
        int wrong = 0, done = 0; static u32 cyc[2][NV][32]; double ls[2][NV] = {}, sum[2][NV] = {}, worst[2][NV] = {};
        for (int i = 0; i < nkerns; i++) for (int v = 0; v < NV; v++) if (check(kerns[i], v) != pcsum[i]) { both("WRONG RESULT: %s %s\n", kerns[i].name, vn[v]); wrong++; }
        both("results equal to the PC: %d of %d\n", nkerns * NV - wrong, nkerns * NV);
        file("cycles per call at 804 MHz%s\n", n3 ? "" : " (NOT a New 3DS)");
        for (int c = 0; c < 2; c++) {
            file("\n%s\n%-10s", c ? "cold" : "hot", "function"); for (int v = 0; v < NV; v++) file(" %12s", vn[v]); file("\n");
            for (int i = 0; i < nkerns; i++) {
                file("%-10s", kerns[i].name);
                for (int v = 0; v < NV; v++) {
                    const u32 t = timed(kerns[i], v, c, 0), e = timed(kerns[i], v, c, 1);
                    cyc[c][v][i] = t > e ? (u32)((u64)(t - e) * 30 / kerns[i].count) : 1;                    /* tenths of a cycle; 1 tick = 3 cycles */
                    const double r = (double)cyc[c][v][i] / cyc[c][0][i]; ls[c][v] += log(r); sum[c][v] += cyc[c][v][i]; if (r > worst[c][v]) worst[c][v] = r;
                    file(" %10lu.%lu", (unsigned long)(cyc[c][v][i] / 10), (unsigned long)(cyc[c][v][i] % 10));
                    if (!aptMainLoop()) goto end;
                }
                file("\n"); if (out) fflush(out); printf("\r%s %d%%   ", c ? "cold" : "hot", ++done * 50 / nkerns); gfxFlushBuffers(); gspWaitForVBlank();
            }
        }
        printf("\r"); both("\ntimes slower than native (geometric mean)\n%-13s %6s %6s %7s\n", "", "hot", "cold", "worst");
        for (int v = 1; v < NV; v++) both("%-13s %5.2fx %5.2fx %6.1fx\n", vn[v], exp(ls[0][v] / nkerns), exp(ls[1][v] / nkerns), worst[0][v] > worst[1][v] ? worst[0][v] : worst[1][v]);
        both("\n%s\n", wrong ? "NOT VALID: wrong results above" : !n3 || clock < 2.5 ? "NOT VALID: not at 804 MHz" : "Finished, all results right.");
    }
end:
    if (out) fclose(out);
    printf("Saved in SD:/kh2gate2/result.txt\nPress START to exit.\n");
    while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gspWaitForVBlank(); }
    gfxExit(); return 0;
}
