#define GM_FIXED
#include "lean_rt.h"
/* what the test does not have is replaced by a stand-in, see mass_test.cpp */
void mass_call(LCtx* ctx, uint32_t target); void mass_opaque(LCtx* ctx, const char* name);
#undef GM_ICALLX
#define GM_ICALLX(target, ind) mass_call(ctx, target)
#define GM_OPAQUE(...) mass_opaque(ctx, #__VA_ARGS__);
/* planted faults (PLANT): the statement is left out; noted only if it would have changed something */
void mass_hit(void);
#define SKIP_ST(a) do { static LHot x_; x_ = *(LHot*)ctx; a if (memcmp(&x_, (LHot*)ctx, sizeof(LHot))) mass_hit(); *(LHot*)ctx = x_; } while (0);
#define SKIP_LD(v, a) do { auto x_ = v; a if (memcmp(&x_, &v, sizeof(x_))) mass_hit(); v = x_; } while (0);
#define SKIP_BIG(c) ((c) ? (mass_hit(), false) : false)
