/* The same functions as written by tools/lean.py. VAR, GM_LOCALS and GM_NOCHECK choose the build. */
#ifdef GM_FAST
#define GM_FIXED
#endif
#include "lean_rt.h"
#include "bench.h"
#include <stdlib.h>
#define GM_OPAQUE(...) gm_opaque(ctx);
void gm_opaque(LCtx* ctx);
#ifdef GM_FAST
#include GM_FAST
#else
#include "lean33.inc"
#endif
#ifdef GM_FIXED
#define cpu (*(LCtx*)GM_CTX)
#include "lean33fast.tab"
GmFn gm_lookup_call(uint32_t pc) { for (auto& r : regs) if (r.start == pc) return r.fn; abort(); }
static uint32_t (*get(uint32_t a))(const Args*) { for (auto& t : tops) if (t.a == a) return t.w; abort(); }
static void run(uint32_t addr, const Args* a)
{
    cpu.budget = 1 << 30; const uint32_t r = get(addr)(a); for (auto& t : tops) if (t.a == addr) { if (t.ret == 1) cpu.g[2] = (uint64_t)(int64_t)(int32_t)r; if (t.ret == 2) cpu.f_[0] = gm_b2f(r); }
}
static uint32_t reti(void) { return (uint32_t)cpu.g[2]; } static float retf(void) { return cpu.f_[0]; }
#ifdef GM_VIACTX      /* measuring only: arguments and results through the context in memory, as this test did it before the functions had them in host registers */
static void args(const Args* a)
{
    for (int i = 0; i < 5; i++) cpu.g[4 + i] = (uint64_t)(int64_t)(int32_t)a->i[i];
    for (int i = 0; i < 7; i++) cpu.f_[12 + i] = a->f[i];
    cpu.g[29] = 0x1f00000; cpu.g[31] = 0x100008; cpu.npc = 0x100008; cpu.budget = 1 << 30;
}
static void run2(uint32_t addr, const Args* a) { static uint32_t last; static GmFn fn; if (addr != last) { last = addr; fn = gm_lookup_call(addr); } args(a); fn(); }
static void empty(const Args* a) { args(a); asm volatile("" ::: "memory"); if (cpu.npc != 0x100008) abort(); }
extern const Variant VAR = {VARNAME, run2, reti, retf, empty, 0};
#else
extern const Variant VAR = {VARNAME, run, reti, retf, 0, get};
#endif
#ifndef __3DS__
LCtx* CTXNAME(void) { return &cpu; }
extern int yield_every, yields;
int RESNAME(uint32_t addr, const Args* a, int cycles)
{
    yield_every = cycles; yields = 0; cpu.budget = cycles; const uint32_t r = get(addr)(a); for (auto& t : tops) if (t.a == addr) { if (t.ret == 1) cpu.g[2] = (uint64_t)(int64_t)(int32_t)r; if (t.ret == 2) cpu.f_[0] = gm_b2f(r); }
    return yields + 1;
}
#endif
#else
static LCtx cpu;
struct Reg { uint32_t start; GmFn fn; };
static const Reg regs[] = {
#include "lean33.tab"
};
GmFn gm_lookup(uint32_t pc, uint32_t* resume)      /* pc inside a function: go on there */
{
    const Reg* b = 0; for (const Reg& r : regs) if (r.start <= pc && (!b || r.start > b->start)) b = &r;
    *resume = b->start == pc ? 0 : pc; return b->fn;
}
GmFn gm_lookup_call(uint32_t pc, uint32_t* resume) { return gm_lookup(pc, resume); }
static GmFn fn_of; static uint32_t fn_addr;
static inline void args(const Args* a)
{
    for (int i = 0; i < 5; i++) cpu.g[4 + i] = (uint64_t)(int64_t)(int32_t)a->i[i];
    for (int i = 0; i < 7; i++) cpu.f_[12 + i] = a->f[i];
    cpu.g[29] = 0x1f00000; cpu.g[31] = 0x100008; cpu.npc = 0x100008; cpu.budget = 1 << 30;
}
static void run(uint32_t addr, const Args* a)
{
    if (addr != fn_addr) { uint32_t r; fn_of = gm_lookup(addr, &r); fn_addr = addr; }
    args(a); cpu.npc = fn_of(ram, &cpu, 0); if (cpu.npc != 0x100008) abort();
}
static void empty(const Args* a) { args(a); asm volatile("" ::: "memory"); if (cpu.npc != 0x100008) abort(); }
static uint32_t reti(void) { return (uint32_t)cpu.g[2]; } static float retf(void) { return cpu.f_[0]; }
extern const Variant VAR = {VARNAME, run, reti, retf, empty, 0};
#ifndef __3DS__
LCtx* CTXNAME(void) { return &cpu; }
int RESNAME(uint32_t addr, const Args* a, int cycles)   /* a safe point that stops every few cycles: leave, look the address up, go on */
{
    args(a); cpu.npc = addr; int n = 0;
    while (cpu.npc != 0x100008) { uint32_t r; cpu.budget = cycles; GmFn f = gm_lookup(cpu.npc, &r); cpu.npc = f(ram, &cpu, r); n++; }
    return n;
}
#endif
#endif
