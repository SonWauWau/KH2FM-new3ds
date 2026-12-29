/* The PS2's second processor, for its translated sound program (build/snd/ssl.cpp): registers, its 2 MB, small helpers */
#pragma once
#include <stdint.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
struct R3 { u32 r[32], hi, lo; }; 
#ifdef __3DS__
#define R3IN(a)
#else      /* PC: SNDTRACE=picture: every call of the sound program from there on */
extern int r3_trace; void r3_in(u32 a, R3& c); void r3_out(u32 a, R3& c); struct R3In { u32 a; R3& c; R3In(u32 a_, R3& c_) : a(a_), c(c_) { if (r3_trace) r3_in(a, c); } ~R3In() { if (r3_trace) r3_out(a, c); } };
#define R3IN(a) R3In r3in(a, c);
#endif
struct R3Fn { u32 at; void (*f)(R3&); }; extern const R3Fn r3_table[]; extern const u32 r3_table_n, r3_entry, r3_base, r3_size, r3_gp;
extern u8 iop[]; void r3_bad(u32 a); void r3_call(R3& c, u32 at);
enum { IOPM = 0x1FFFFF };
#ifdef R3CHECK
static inline u32 M(u32 a) { if (a >= 0x200000 || a < 0x100) r3_bad(a); return a & IOPM; }
#else
static inline u32 M(u32 a) { return a & IOPM; }
#endif
static inline u32 r8(u32 a) { return iop[M(a)]; } static inline u32 r16(u32 a) { return *(u16*)(iop + (M(a) & ~1u)); } static inline u32 r32(u32 a) { return *(u32*)(iop + (M(a) & ~3u)); }
static inline void w8(u32 a, u32 v) { iop[M(a)] = v; } static inline void w16(u32 a, u32 v) { *(u16*)(iop + (M(a) & ~1u)) = v; } static inline void w32(u32 a, u32 v) { *(u32*)(iop + (M(a) & ~3u)) = v; }
/* words that do not lie on a 4 byte border, in two halves */
static inline u32 lwl(u32 a, u32 v) { const u32 s = (a & 3) * 8, w = r32(a); return s == 24 ? w : (v & (0xFFFFFFu >> s)) | w << (24 - s); } static inline u32 lwr(u32 a, u32 v) { const u32 s = (a & 3) * 8, w = r32(a); return s ? (v & (0xFFFFFF00u << (24 - s))) | w >> s : w; }
static inline void swl(u32 a, u32 v) { const u32 s = (a & 3) * 8, w = r32(a); w32(a, s == 24 ? v : (w & (0xFFFFFF00u << s)) | v >> (24 - s)); } static inline void swr(u32 a, u32 v) { const u32 s = (a & 3) * 8, w = r32(a); w32(a, s ? (w & (0xFFFFFFu >> (24 - s))) | v << s : v); }
static inline void sdiv(R3& c, u32 a, u32 b) { if (!b) { c.lo = (s32)a < 0 ? 1 : -1; c.hi = a; } else if (a == 0x80000000u && b == ~0u) { c.lo = a; c.hi = 0; } else { c.lo = (s32)a / (s32)b; c.hi = (s32)a % (s32)b; } } static inline void udiv(R3& c, u32 a, u32 b) { if (!b) { c.lo = ~0u; c.hi = a; } else { c.lo = a / b; c.hi = a % b; } }
void broke(u32 at); static inline void unknown(u32 at) { broke(at); }
