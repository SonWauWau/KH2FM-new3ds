/* PS2Recomp's text calls these when a number is beyond the range of the PC's floats (exponent 255 is an ordinary exponent on the PS2). Here they also say that it happened: the emulator only
 * cuts such numbers off at the PC's largest one, so a difference after that says nothing. These replace the ones inside build/mass/o*.o (weak symbols there) */
#define ps2_fadd_slow o_fadd_slow
#define ps2_fsub_slow o_fsub_slow
#define ps2_fmul_slow o_fmul_slow
#define ps2_fdiv_slow o_fdiv_slow
#define ps2_fsqrt_slow o_fsqrt_slow
#define ps2_frsqrt_slow o_frsqrt_slow
#include "ps2_runtime_macros.h"
#undef ps2_fadd_slow
#undef ps2_fsub_slow
#undef ps2_fmul_slow
#undef ps2_fdiv_slow
#undef ps2_fsqrt_slow
#undef ps2_frsqrt_slow
int mass_far, mass_cmp; static float look(float a, float b, float r) { for (float x : {a, b, r}) if ((std::bit_cast<uint32_t>(x) & 0x7F800000) == 0x7F800000) mass_far++; return r; }
float ps2_fadd_slow(float a, float b) { return look(a, b, o_fadd_slow(a, b)); }
float ps2_fsub_slow(float a, float b) { return look(a, b, o_fsub_slow(a, b)); }
float ps2_fmul_slow(float a, float b) { return look(a, b, o_fmul_slow(a, b)); }
float ps2_fdiv_slow(float a, float b) { return look(a, b, o_fdiv_slow(a, b)); }
float ps2_fsqrt_slow(float a) { return look(a, 0, o_fsqrt_slow(a)); }
float ps2_frsqrt_slow(float a, float b) { return look(a, b, o_frsqrt_slow(a, b)); }
