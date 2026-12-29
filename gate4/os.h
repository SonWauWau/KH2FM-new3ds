/* Gate 4: what stands around the translated game on the PC. One host thread; time is counted in the PS2's processor cycles, so every run is the same */
#pragma once
#define GM_FIXED
#include "lean_rt.h"
#include "table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <string>
#include <vector>
#include <map>
#include <functional>
struct OsSite { int kind; void (*f)(void); const char* s; };      /* a place in the game's code that calls the PS2's kernel or Sony's library: which one is worked out the first time */
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32;
static u8* const RAM = (u8*)GM_RAM; static LCtx* const C = (LCtx*)GM_CTX;
#define M8(a) (*(RAM + ((u32)(a) & 0x1FFFFFF)))
#define M16(a) (*(gm_u16*)(RAM + ((u32)(a) & 0x1FFFFFF)))
#define M32(a) (*(gm_u32*)(RAM + ((u32)(a) & 0x1FFFFFF)))
#define MF(a) (*(gm_f32*)(RAM + ((u32)(a) & 0x1FFFFFF)))
#define A0 ((u32)C->g[4])
#define A1 ((u32)C->g[5])
#define A2 ((u32)C->g[6])
#define A3 ((u32)C->g[7])
#define A4 ((u32)C->g[8])
#define A5 ((u32)C->g[9])
#define A6 ((u32)C->g[10])
#define A7 ((u32)C->g[11])
#define STACKARG(n) M32((u32)C->g[29] + 8 * (n))       /* arguments 9, 10, ...: n = 0, 1 */
static inline void ret(s32 v) { C->g[2] = (u64)(int64_t)v; }
enum { CLOCK = 294912000, FRAME = 4920115, LINE = 18742 };      /* cycles in a second, a picture (59.94 Hz) and a line */
/* kernel.cpp */
extern u64 now; extern int verbose; extern long frames;
void die(const char* f, ...) __attribute__((format(printf, 1, 2), noreturn)); void note(const char* f, ...) __attribute__((format(printf, 1, 2)));
u32 call(u32 fn, u32 a0 = 0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0);      /* the game's function from here, as an interrupt does it */
void at(u64 when, std::function<void()> f);                              /* something that happens later (as an interrupt: must not wait) */
void interrupt(int cause); void dma_interrupt(int channel); bool dma_on(int channel); bool int_on(int cause);
bool sema_signal(int id); void wait_until(std::function<bool()> ready); void os_syscall(int n);
std::string text(u32 a); const char* where(u32 a);
/* lib.cpp */
struct Pad { u16 buttons; u8 rx, ry, lx, ly; }; extern void (*pad_hook)(Pad&);      /* the controller, once a picture; 1 = pressed. 0001 SELECT 0008 START 0010 up 0020 right 0040 down 0080 left 0100 L2 0200 R2 0400 L1 0800 R1 1000 triangle 2000 circle 4000 cross 8000 square */
struct Rec { u32 frame; u16 buttons; u8 rx, ry, lx, ly; u16 zero; };      /* a recording: one of these for every change */
extern bool os_idle; float os_phase(void); extern std::vector<u16> disc_log, disc_plan;
#ifdef __3DS__
void host_disc_start(u32 lsn, u32 n, u8* to); bool host_disc_ready(void); bool host_disc_finish(void);      /* the disc works beside the game */
#endif
void (*lib_find(const char* name))(void); bool lib_call(const char* name); void lib_init(const char* iso); void lib_frame(void); extern void (*disc_hook)(u32 lsn, u32 n);
#ifdef __3DS__      /* gate5/host.cpp */
void host_out(const char* line); [[noreturn]] void host_end(bool good); u8* host_stack(u32 size); void host_picture(long frame); bool host_disc(u32 lsn, u32 off, u32 n, u8* to); std::string host_file(const char* name);
void game_run(long pictures);
#endif
/* a number for every 4 KB of the 32 MB: the same on the PC and on the 3DS if the game did the same */
static inline void page_hashes(u32* o) { for (u32 p = 0; p < 8192; p++) { const gm_u32* w = (const gm_u32*)(RAM + p * 4096); u32 h = 2166136261u; for (int i = 0; i < 1024; i += 4) { h = (h ^ w[i]) * 16777619u; h = (h ^ w[i + 1]) * 16777619u; h = (h ^ w[i + 2]) * 16777619u; h = (h ^ w[i + 3]) * 16777619u; } o[p] = h; } }
/* hw.cpp */
void hw_init(void); void dma_poll(void); void dma_send(u32 channel); void gfx_image(u32 packet, u32 source); void gfx_keep(u32 to, u32 bp, u32 psm, u32 w, u32 h); bool gfx_reorder(u32 to, u32 bp, u32 psm, u32 w, u32 h); extern void (*gfx_hook)(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr);
/* is the sun hidden? For a small rectangle of the picture (at most 32 x 8): which points are farther away than z (one bit each, line by line). Set by the side that draws; without it the answer is hidden */
extern void (*gfx_sun)(int x, int y, int w, int h, u32 z, u32* seen); void sun_question(int x, int y, int w, int h, u32 z, u32* seen); extern std::vector<u32> sun_log; extern u32 sun_questions; const u8* gfx_mem(u32 a);
