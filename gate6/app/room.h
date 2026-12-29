/* The game's own drawing lists on the screen: room.cpp runs on core 2, the game on core 0 (host.cpp) */
#pragma once
#include <3ds.h>
#include <vector>
#ifdef STEER      /* walk.cpp: the player steers from RULE_FROM on, without an end */
#define FOLDER "sdmc:/kh2walk/"
enum { SHOW_FROM = 18400, SHOW_TO = 0x7FFFFFF0, RULE_FROM = 18600, STEPS = 54000 };      /* STEPS: that many are written down, half an hour */
struct Check { u32 picture, chain; }; extern std::vector<Check> room_checks; extern u32 room_chain, room_steps, room_missing, room_extra;      /* every 128 steps: one number over all lists so far */
#else
#define FOLDER "sdmc:/kh2room/"
enum { SHOW_FROM = 17600, SHOW_TO = 22400, RULE_FROM = 18400, STEPS = 2408 };
#endif
           /* pictures of the game: drawn from here to there; the times count from RULE_FROM on */
struct Shown { u32 picture, number; float list, build, check, gpu; u16 gap, draws, tris, bad; };      /* ms: translating, making the chip's commands, the comparison with the PC (not part of a real game), the chip. bad: unknown pieces, missing bones */
extern std::vector<Shown> shown; extern volatile int room_state;      /* 0 not ready, 1 ready, 2 failed */
extern u64 room_waited;                    /* game side: ticks spent waiting for the drawing, since it was last set to 0 */
bool room_start(bool emulator);            /* the thread on core 2: reads the models */
void room_end(void);                       /* game side: comes back when the last picture is done */
bool room_chip(void); float room_free(void); extern u32 room_models, room_kb; extern char room_error[64];
