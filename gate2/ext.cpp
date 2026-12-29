/* What the test functions must never reach. In a file of its own: the compiler must not know that these end the program. */
#include "lean_rt.h"
#include <stdlib.h>
uint8_t PS2Runtime::Load8(uint8_t*, R5900Context*, uint32_t) { abort(); } uint16_t PS2Runtime::Load16(uint8_t*, R5900Context*, uint32_t) { abort(); }
uint32_t PS2Runtime::Load32(uint8_t*, R5900Context*, uint32_t) { abort(); } uint64_t PS2Runtime::Load64(uint8_t*, R5900Context*, uint32_t) { abort(); }
__m128i PS2Runtime::Load128(uint8_t*, R5900Context*, uint32_t) { abort(); }
void PS2Runtime::Store8(uint8_t*, R5900Context*, uint32_t, uint8_t) { abort(); } void PS2Runtime::Store16(uint8_t*, R5900Context*, uint32_t, uint16_t) { abort(); }
void PS2Runtime::Store32(uint8_t*, R5900Context*, uint32_t, uint32_t) { abort(); } void PS2Runtime::Store64(uint8_t*, R5900Context*, uint32_t, uint64_t) { abort(); }
void PS2Runtime::Store128(uint8_t*, R5900Context*, uint32_t, __m128i) { abort(); }
void PS2Runtime::handleBreak(uint8_t*, R5900Context*) { abort(); }
void PS2Runtime::SignalException(R5900Context*, PS2Exception) { abort(); }
uint64_t gm_slow_read(LCtx*, uint32_t, unsigned) { abort(); }
void gm_slow_write(LCtx*, uint32_t, uint64_t, unsigned) { abort(); }
void gm_overflow(LCtx*, uint32_t) { abort(); }
void gm_noreturn(LCtx*) { abort(); }
void gm_break(uint32_t) { abort(); }
void gm_lost(uint32_t) { abort(); }
#ifndef __3DS__
int yield_every = 1 << 30, yields; int32_t gm_yield(int32_t) { yields++; return yield_every; }      /* a safe point */
#endif
extern "C" int32_t gm_yield_c(int32_t) { return 1 << 30; }
void gm_opaque(LCtx*) { abort(); }
extern uint8_t* ram; static uint8_t scratch[0x4000 + 0x10000] __attribute__((aligned(64)));
uint8_t* gm_host(uint32_t a)
{
    if (a - 0x70000000u < 0x4000u) return scratch + 0x8000 + (a - 0x70000000u);
    if ((a & 0x1E000000u) == 0 && a >> 28 != 7) return ram + (a & 0x1FFFFFFu);      /* 0x2..., 0x3...: uncached; 0x8..., 0xA...: the kernel's view */
    return (uint8_t*)0x8000;                       /* nothing there: an access stops the program */
}
/* the C side of gate2/keep.s */
extern "C" uint8_t* gm_host_c(uint32_t a) { return gm_host(a); }
extern "C" void gm_float_c(float* r, unsigned op)     /* r: a, b (0-3: one number; 8-12: four, then c) */
{
    if (op < 8) { r[0] = op == 0 ? ps2_fadd_slow(r[0], r[1]) : op == 1 ? ps2_fsub_slow(r[0], r[1]) : op == 2 ? ps2_fmul_slow(r[0], r[1]) : ps2_fdiv_slow(r[0], r[1]); return; }
    for (int i = 0; i < 4; i++)
    {
        const float a = r[i], b = r[4 + i], c = r[8 + i], m = op >= 10 ? ps2_fmul_slow(a, b) : 0.0f;
        r[i] = op == 8 ? ps2_fadd_slow(a, b) : op == 9 ? ps2_fsub_slow(a, b) : op == 10 ? m : op == 11 ? ps2_fadd_slow(c, m) : ps2_fsub_slow(c, m);
    }
}
