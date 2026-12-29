/* Is a box (8 corners) in the picture? The game's function 0x1466B0, written by hand, the same to the bit: 0 = wholly outside, 1 = wholly inside, 2 = partly. It is asked up to 900 times in a step of a fight with many parts (Twilight Thorn).
   The matrix stays in registers and the six comparisons need no jumps. -1: a number is outside what the 3DS can count with: the translated code does it from the start. gate4/build.py puts this into the game's code; BOXTEST=1 there compares both on every box */
#ifndef KH2_BOXES
#define KH2_BOXES
static inline __attribute__((always_inline)) uint32_t box_side(float f, int32_t w)      /* 1: over w, 2: under -w. As whole numbers in the order of the floats; a negative one is -|f| - 1, so -w is ~w */
{
    const int32_t b = (int32_t)gm_f2b(f), k = b ^ (int32_t)((uint32_t)(b >> 31) >> 1); return (uint32_t)(k > w) | (uint32_t)(k < ~w) << 1;
}
static __attribute__((noinline)) int32_t gm_box(const float* m, const float* p, uint32_t* clip, uint32_t* did)
{
    const float a0 = m[0], a1 = m[1], a2 = m[2], a3 = m[3], b0 = m[4], b1 = m[5], b2 = m[6], b3 = m[7], c0 = m[8], c1 = m[9], c2 = m[10], c3 = m[11], d0 = m[12], d1 = m[13], d2 = m[14], d3 = m[15]; uint32_t all = 63, any = 0, f = *clip, i = 0;
    do {
        const float x = p[0], y = p[1], z = p[2], w = p[3]; p += 4;
        const float X = a0 * x + b0 * y + c0 * z + d0 * w, Y = a1 * x + b1 * y + c1 * z + d1 * w, Z = a2 * x + b2 * y + c2 * z + d2 * w, W = a3 * x + b3 * y + c3 * z + d3 * w;
        if (GM_UNLIKELY(gm_big((X + Y) + (Z + W)))) return -1;
        const int32_t h = (int32_t)(gm_f2b(W) & 0x7FFFFFFFu); const uint32_t s = box_side(X, h) | box_side(Y, h) << 2 | box_side(Z, h) << 4; f = f << 6 | s; all &= s; any |= s; i++;
    } while (i < 8 && (all || !any));
    *clip = f & 0xFFFFFFu; *did = i; return all ? 0 : any ? 2 : 1;
}
#endif
