/* The game's side of gate5/host.cpp, and the C side of gate2/keep.s */
#include "os.h"
#include <new>
void game_ctx(void) { new ((void*)GM_CTX) LCtx(); extern int verbose; verbose = 0; if (FILE* f = fopen("sdmc:/kh2gate5/verbose.txt", "r")) { verbose = 1; fclose(f); } }
void page_hashes_c(u32* o) { page_hashes(o); }
extern "C" uint8_t* gm_host_c(uint32_t a) { return gm_host(a); }
extern "C" void gm_float_c(float* r, unsigned op)     /* as in gate2/ext.cpp */
{
    if (op < 8) { r[0] = op == 0 ? ps2_fadd_slow(r[0], r[1]) : op == 1 ? ps2_fsub_slow(r[0], r[1]) : op == 2 ? ps2_fmul_slow(r[0], r[1]) : ps2_fdiv_slow(r[0], r[1]); return; }
    for (int i = 0; i < 4; i++)
    {
        const float a = r[i], b = r[4 + i], c = r[8 + i], m = op >= 10 ? ps2_fmul_slow(a, b) : 0.0f;
        r[i] = op == 8 ? ps2_fadd_slow(a, b) : op == 9 ? ps2_fsub_slow(a, b) : op == 10 ? m : op == 11 ? ps2_fadd_slow(c, m) : ps2_fsub_slow(c, m);
    }
}
