/* PS2Recomp's output, unchanged, with a stand-in runtime. dispatchGuestBranch, eeCheckpointDue and the function table do the work of
 * ps2_runtime.cpp and EeScheduler.cpp (commit d21b8ac) for the normal case; timers are one comparison. VAR: name of this build. */
#include "ps2_runtime_macros.h"
#include "ee_ops.h"
#include "bench.h"
#include <atomic>
#include <stdlib.h>
#ifdef FIX_FTOI                                    /* PC check only: PS2Recomp's one known fault in these functions, float to integer when too big */
static __m128i ftoi_sat(__m128 v)
{
    float f[4]; int32_t r[4]; memcpy(f, &v, 16);
    for (int i = 0; i < 4; i++) { uint32_t b; memcpy(&b, &f[i], 4); r[i] = (b & 0x7FFFFFFFu) >= 0x4F000000u ? (b >> 31 ? INT32_MIN : INT32_MAX) : (int32_t)f[i]; }
    __m128i o; memcpy(&o, r, 16); return o;
}
#define _mm_cvttps_epi32(v) ftoi_sat(v)
#endif
#include "orig33.inc"
namespace {
R5900Context cpu; uint8_t fake[16];
PS2Runtime* const rt = (PS2Runtime*)fake;
typedef void (*Fn)(uint8_t*, R5900Context*, PS2Runtime*);
struct Reg { uint32_t start; Fn fn; };
const Reg regs[] = {
#include "orig33.tab"
};
const uint32_t BASE = 0x100000, END = 0x330000;
Fn* table; uint32_t slots;
struct { uint32_t pcs[64]; uint32_t next; bool wrapped; } hist;
volatile uint64_t deadline_ = 0; uint64_t cycle, iop, slice = 1ull << 60; std::atomic<bool> pending, stop; std::atomic<uint64_t> deadline;
__attribute__((noinline)) bool due(uint32_t n)
{
    cycle += n; iop += n;
    if (deadline_ != 0 && cycle >= deadline_) pending = true;
    if (iop >= 2048u) iop = 0;
    if (pending.load(std::memory_order_acquire) || stop.load(std::memory_order_acquire)) return true;
    const uint64_t d = deadline.load(std::memory_order_acquire);
    if (d != 0 && cycle >= d) return true;
    return !(cycle < slice);
}
bool slot(uint32_t a, uint32_t& s) { if ((a & 3u) || !slots) return false; if (a < BASE || a >= END) return false; s = (a - BASE) >> 2; return s < slots; }
}
bool PS2Runtime::eeCheckpointDue(uint32_t c) noexcept { return due(c); }
bool PS2Runtime::hasFunction(uint32_t a) const { uint32_t s; return slot(a, s) && table[s]; }
PS2Runtime::RecompiledFunction PS2Runtime::lookupFunction(uint32_t a)
{
    hist.pcs[hist.next] = a; hist.next = (hist.next + 1u) % 64u; if (!hist.next) hist.wrapped = true;
    uint32_t s; if (slot(a, s) && table[s]) return table[s];
    abort();
}
bool PS2Runtime::isStopRequested() const { return stop.load(std::memory_order_acquire); }
bool PS2Runtime::dispatchGuestBranch(uint8_t* rdram, R5900Context* ctx, uint32_t target, uint32_t, uint32_t ret, GuestBranchKind kind, const char*)
{
    ctx->pc = target; const bool call = kind == GuestBranchKind::DirectCall || kind == GuestBranchKind::IndirectCall;
    if (due(8)) return false;
    if (!call) { if (!hasFunction(target)) abort(); ctx->pc = target; return false; }
    if (!hasFunction(target)) abort();
    Fn f = lookupFunction(target); const uint32_t entry = ctx->pc; f(rdram, ctx, this);
    if (isStopRequested() || ctx->pc == 0u) return false;
    if (ctx->pc == entry) ctx->pc = ret;
    return ctx->pc == ret;
}
static void run(uint32_t addr, const Args* a)
{
    if (!table) { cpu.vu0_vf[0] = _mm_setr_ps(0, 0, 0, 1); slots = (END - BASE) / 4; table = (Fn*)calloc(slots, sizeof(Fn)); for (const Reg& r : regs) table[(r.start - BASE) / 4] = r.fn; }
    for (int i = 0; i < 5; i++) SET_GPR_S32((&cpu), 4 + i, a->i[i]);
    for (int i = 0; i < 7; i++) cpu.f[12 + i] = a->f[i];
    SET_GPR_S32((&cpu), 29, 0x1f00000); SET_GPR_S32((&cpu), 31, 0x100008); cpu.pc = addr;
    table[(addr - BASE) / 4](ram, &cpu, rt);
    if (cpu.pc != 0x100008) abort();
}
static void empty(const Args* a)
{
    for (int i = 0; i < 5; i++) SET_GPR_S32((&cpu), 4 + i, a->i[i]);
    for (int i = 0; i < 7; i++) cpu.f[12 + i] = a->f[i];
    SET_GPR_S32((&cpu), 29, 0x1f00000); SET_GPR_S32((&cpu), 31, 0x100008); cpu.pc = 0x100008;
    asm volatile("" ::: "memory");
    if (cpu.pc != 0x100008) abort();
}
static uint32_t reti(void) { return GPR_U32((&cpu), 2); } static float retf(void) { return cpu.f[0]; }
extern const Variant VAR = {VARNAME, run, reti, retf, empty, 0};
#ifndef __3DS__
R5900Context* orig_ctx(void) { cpu.vu0_vf[0] = _mm_setr_ps(0, 0, 0, 1); return &cpu; }
#endif
