/* The PS2 processor of the emulator Play! alone, behind a small interface (core.cpp), for func.cpp */
#include <stdint.h>
struct CoreRegs { uint64_t r[32][2], hi, lo, hi1, lo1; uint32_t sa, f[32], fa, cc, vf[32][4], acc[4], q, rr, clip, pc; };
void core_init(uint8_t* ram, uint32_t (*read)(uint32_t), void (*write)(uint32_t, uint32_t));      /* read, write: hardware registers. The scratchpad is the first 16 KB, as in ours */
void core_set(const CoreRegs&); void core_get(CoreRegs&); void core_pc(uint32_t);
int core_run(int cycles, uint32_t* at);      /* until a SYSCALL instruction (1, *at: where), until the cycles are used up (0) or something the test does not know (-1) */
