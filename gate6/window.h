/* is one of the game's message windows open? The game keeps its small objects in one pool (0x18c7440), every block has: next, last, size, pool. A window's text object has a known type and its text pointer (+14)
 * box 350a70, speech bubble 350b70, second bubble 350c50.  ram = the game's 32 MB. Gives the address of the text, 0 without a window */
#pragma once
#include <stdint.h>
static inline uint32_t window_text(const uint8_t* ram, int* blocks = nullptr)
{
    auto w = [&](uint32_t a) { return *(const uint32_t*)(ram + a); }; const uint32_t pool = 0x18c7440, end = w(pool + 8); uint32_t a = w(pool + 4), t = 0; int n = 0; if (w(pool) != 0x33cc18 || end > 0x1FFFFF0 || end < pool) return 0;
    while (a >= pool && a + 0x2C < end && !(a & 15) && n < 4000) { n++; const uint32_t v = w(a + 16); if ((v == 0x350a70 || v == 0x350b70 || v == 0x350c50) && w(a + 12) == pool && w(a + 0x24)) t = w(a + 0x24); const uint32_t x = w(a); if (x <= a) break; a = x; }
    if (blocks) *blocks = n; return t;
}
