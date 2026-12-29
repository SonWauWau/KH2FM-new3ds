#define GM_FIXED
#include "lean_rt.h"
#include <stdlib.h>
struct Fun { uint32_t a; int top, pauses; void (*orig)(uint8_t*, R5900Context*, PS2Runtime*); GmFn fast, poison; uint64_t rd[4], need[4], may[4], keep[4]; uint32_t sxin, sxret; };
extern const uint64_t ind_w[4], ind_r[4], opq_w[4], opq_r[4];      /* registers that a call through a register or library code may write and read */
extern const Fun funs[]; extern const int nfuns;
