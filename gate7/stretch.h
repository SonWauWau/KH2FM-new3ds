/* From the sound as the game makes it (48000 samples a second of the GAME's clock) to the loudspeaker (OUT = 32728 a second of the REAL clock, what the 3DS's sound chip plays without mixing samples itself).
 * 1. the 3DS's small loudspeakers cannot play low notes, they only rattle: with them, what lies under about 180 Hz is taken away (headphones get everything). Then everything a little quieter (the game's own mix is at its limit in fights), and what is still too loud is turned down ahead of time instead of cut off, and comes back slowly. 2. a filter takes away what 32728 samples cannot hold (over 15 kHz); without it these tones fold down and hiss.
 * 3. the game is not always equally fast. Up to 1 % is taken by the filter's step, slowly (a sixth of a semitone); more by repeating or leaving out pieces of 6 to 50 ms where the sound fits itself best, faded over. The pitch always stays. In a stop the last sound goes on and fades after 0.15 s, instead of a hole */
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <algorithm>
struct Stretch
{
    typedef int16_t s16; typedef int32_t s32; typedef uint32_t u32;
    enum { IN = 128, TAPS = 24, PHASES = 64, RING = 8192, MASK = RING - 1, W = 256, LIMIT = 31000, HOLD = 5000, WAIT = 30 };      /* W: samples in one call and in one fade */
    s16 kernel[PHASES][TAPS]; s16 inL[TAPS + IN], inR[TAPS + IN]; s16 l[RING] = {}, r[RING] = {}; u32 wr = 0, rd = 0, pos = 0;      /* pos: place of the next output sample in in*, 1/65536 */
    s32 late[IN * 2] = {}; s32 late_peak = 0; float gain = 1; bool speaker = false; bool quick = false, second = false; u32 to_ = 0; float low = 0, f1[2] = {}, f2[2] = {}, b0, a1, a2; u32 rest = 0;      /* low: how much of the low notes is taken away now; the filter's memory (second order, Butterworth) */
    float avg = 0, vol = 0; bool begun = false, dry = true; u32 stopped = 0; u32 spliced = 0, held = 0, silent = 0, turned = 0; float ratio = 1;
    Stretch()
    {
        memset(inL, 0, sizeof(inL)); memset(inR, 0, sizeof(inR)); { const double w = 2 * M_PI * 180 / 48000, al = sin(w) / sqrt(2.), n = 1 + al; b0 = (1 + cos(w)) / 2 / n; a1 = -2 * cos(w) / n; a2 = (1 - al) / n; }
        for (int p = 0; p < PHASES; p++)
        {
            double w[TAPS], s = 0; for (int i = 0; i < TAPS; i++) { const double x = i - (TAPS / 2 - 1) - p / (double)PHASES, c = 2 * 14600. / 48000, q = x / (TAPS / 2.); const double k = fabs(q) >= 1 ? 0 : .42 + .5 * cos(M_PI * q) + .08 * cos(2 * M_PI * q); w[i] = (fabs(x) < 1e-9 ? c : sin(M_PI * c * x) / (M_PI * x)) * k; s += w[i]; }
            for (int i = 0; i < TAPS; i++) kernel[p][i] = (s16)lrint(w[i] / s * 32767);
        }
    }
    static s32 cut(s32 x) { return x > 32767 ? 32767 : x < -32768 ? -32768 : x; }
#ifdef __3DS__
    static s32 fir(const s16* a, const s16* b) { s32 s = 0; for (int i = 0; i < TAPS; i += 4) { u32 x, y, u, v; memcpy(&x, a + i, 4); memcpy(&y, b + i, 4); memcpy(&u, a + i + 2, 4); memcpy(&v, b + i + 2, 4); asm("smlad %0, %1, %2, %3" : "=r"(s) : "r"(x), "r"(y), "r"(s)); asm("smlad %0, %1, %2, %3" : "=r"(s) : "r"(u), "r"(v), "r"(s)); } return s; }
#else
    static s32 fir(const s16* a, const s16* b) { s32 s = 0; for (int i = 0; i < TAPS; i++) s += a[i] * b[i]; return s; }
#endif
    /* 128 new samples of the game (left, right, may be larger than 16 bits); step: input samples for one output sample, 1/65536 */
    void feed(const s32* raw, u32 step)
    {
        s32 in[IN * 2]; const float want = speaker ? 1 : 0, dl = (want - low) / IN;
        for (int c = 0; c < 2; c++)
        {
            float x1 = f1[c], x2 = f2[c], m = low; const float loud = .84f;      /* -1.5 dB */
            for (int i = 0; i < IN; i++) { const float x = raw[2 * i + c], y = b0 * x + x1; x1 = -2 * b0 * x - a1 * y + x2; x2 = b0 * x - a2 * y; m += dl; in[2 * i + c] = (s32)((x + (y - x) * m) * loud); }
            f1[c] = fabsf(x1) < 1e-3f ? 0 : x1; f2[c] = fabsf(x2) < 1e-3f ? 0 : x2;      /* no numbers near nothing: they are slow */
        }
        low = want; s32 peak = 0; for (int i = 0; i < IN * 2; i++) peak = std::max(peak, in[i] < 0 ? -in[i] : in[i]);
        const float now_ = late_peak > LIMIT ? (float)LIMIT / late_peak : 1, next = peak > LIMIT ? (float)LIMIT / peak : 1, need = std::min(now_, next); float to; if (need <= gain) to = need, rest = need < 1 ? WAIT : rest; else if (rest) rest--, to = gain; else to = std::min(need, gain + .002f);      /* down at once, 80 ms the same, then slowly back: otherwise it wobbles with the bass */
        turned += to < 1;
        s16 *L = inL + TAPS, *R = inR + TAPS; if (gain >= 1 && to >= 1) for (int i = 0; i < IN; i++) L[i] = cut(late[2 * i]), R[i] = cut(late[2 * i + 1]); else { const float d = (to - gain) / IN; float g = gain; for (int i = 0; i < IN; i++) { g += d; L[i] = cut((s32)(late[2 * i] * g)); R[i] = cut((s32)(late[2 * i + 1] * g)); } }
        gain = to; late_peak = peak; memcpy(late, in, sizeof(late));
        u32 p = pos; while (p >> 16 <= IN) { const s16* k = kernel[p >> 10 & 63]; const u32 o = p >> 16, w = wr++ & MASK; l[w] = cut(fir(inL + o, k) >> 15); r[w] = cut(fir(inR + o, k) >> 15); p += step; } pos = p - (IN << 16);
        memmove(inL, inL + IN, TAPS * 2); memmove(inR, inR + IN, TAPS * 2);
    }
    /* the place d samples before (sign -1) or after (+1) rd that goes on most like the sound at rd */
    template <int N> u32 fits(int sign, u32 lo, u32 hi) const      /* N: compared samples / 4 */
    {
        auto mono = [&](u32 at) { s32 s = 0; for (u32 i = 0; i < 4; i++) s += l[(at + i) & MASK] + r[(at + i) & MASK]; return s >> 6; }; s16 t[N], c[N + 512]; for (u32 i = 0; i < N; i++) t[i] = mono(rd + i * 4);
        const u32 n = std::min<u32>((hi - lo) / 4, 511), first = sign < 0 ? rd - lo - n * 4 : rd + lo; for (u32 i = 0; i < N + n; i++) c[i] = mono(first + i * 4); s32 e = 1; for (u32 i = 0; i < N; i++) e += (c[i] * c[i]) >> 6;      /* s and e have room for 128 of these numbers (each under 2 ^ 13) */
        float best = -1e30f; u32 at = 0; for (u32 k = 0; k <= n; k++) { s32 s = 0; for (u32 i = 0; i < N; i++) s += t[i] * c[k + i]; const float v = (float)s * fabsf((float)s) / e; if (v > best) best = v, at = k; if (k < n) e += ((c[k + N] * c[k + N]) >> 6) - ((c[k] * c[k]) >> 6); if (e < 1) e = 1; }
        const u32 near = first + at * 4; float b2 = -1e30f; u32 res = near; for (int f = -3; f <= 3; f++) { float s = 0, q = 1; for (u32 i = 0; i < N * 4; i += 2) { const float a = (float)(l[(rd + i) & MASK] + r[(rd + i) & MASK]), b = (float)(l[(near + f + i) & MASK] + r[(near + f + i) & MASK]); s += a * b; q += b * b; } const float v = s * fabsf(s) / q; if (v > b2) b2 = v, res = near + f; }
        return res;
    }
    /* W samples for the loudspeaker. more(step): brings 128 samples of the game (feed), false: the game is not that far. behind: samples (of the output) that the game has ahead of what was fed; keep: what should lie ready on average */
    template <class F> void out(s16* o, s32 behind, u32 keep, F more)
    {
        const float K = keep; float ready = behind + (float)(s32)(wr - rd); if (!begun) begun = true, avg = K; avg += (ready - avg) * (W / 6500.f); avg = std::min(avg, K * 4);
        if (dry) { if (ready < K * .75f) { memset(o, 0, W * 4); return; } dry = false; avg = ready; stopped = 0; }
        { const float goal_ = 1 + std::clamp((avg - K) / K * .04f, -.01f, .01f); ratio += std::clamp(goal_ - ratio, -.0004f, .0004f); } const u32 step = (u32)(65536 * (48000 / 32728.498) * ratio); bool got = false; auto want = [&](u32 n) { while ((s32)(wr - rd) < (s32)n) { if (!more(step)) return false; got = true; } return true; };
        const bool there = want(2 * W + 8); u32 other = rd; bool fade = false; const u32 LONG = 2 * W;      /* a fade takes 16 ms (two calls) where enough lies ready, else 8 */
        if (second) { other = to_; fade = true; }
        else         if (!there) { if ((s32)(wr - rd) < 2 * W) { other = fits<W / 4>(-1, 400, 1600); fade = true; quick = true; held++; avg += (float)(rd - other); } }      /* the next call would find nothing: go back now */
        else if (avg < K * .6f || ready < 3 * W) { other = fits<W / 2>(-1, 400, 1600); fade = true; quick = false; spliced++; avg += (float)(rd - other); }
        else if (avg > K * 1.6f && want(1200 + LONG + 16)) { other = fits<W / 2>(1, 300, 1200); fade = true; quick = false; spliced++; avg -= (float)(other - rd); }
        stopped = got || behind >= 90 ? 0 : stopped + W; const float goal = stopped > HOLD ? 0 : 1, dv = goal > vol ? 1.f / W : -1.f / HOLD;
        for (u32 i = 0; i < W; i++)
        {
            s32 a = l[(rd + i) & MASK], b = r[(rd + i) & MASK]; if (fade) { const s32 k = quick ? i : (i >> 1) + (second ? W / 2 : 0); a += ((l[(other + i) & MASK] - a) * k) >> 8; b += ((r[(other + i) & MASK] - b) * k) >> 8; }
            if (vol != goal) { vol = goal > vol ? std::min(1.f, vol + dv) : std::max(0.f, vol + dv); } if (vol < 1) a = (s32)(a * vol), b = (s32)(b * vol); o[2 * i] = a; o[2 * i + 1] = b;
        }
        if (fade && !quick && !second) { second = true; to_ = other + W; rd += W; } else { second = false; rd = other + W; } if (vol <= 0 && goal == 0) dry = true, silent++;
    }
    void leave(u32 keep) { rd = wr; begun = false; second = false; vol = 0; avg = keep; }      /* the game was let run ahead (after a stop): start again quietly */
};
