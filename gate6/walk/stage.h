/* The steered app's drawing side: stage.cpp runs on core 2, the game on core 0 (walk.cpp). ../app/room.h is the one of step 7 and stays as it was tested */
#pragma once
#include <3ds.h>
#include <vector>
#define FOLDER "sdmc:/kh2walk/"
enum { SHOW_FROM = 18400, SHOW_TO = 0x7FFFFFF0, RULE_FROM = 18600, STEPS = 72000 };      /* pictures of the game: drawn from SHOW_FROM on, the player steers and the times count from RULE_FROM on. STEPS: that many are written down, half an hour */
struct Check { u32 picture, chain; }; extern std::vector<Check> room_checks; extern u32 room_chain, room_steps, room_missing, room_lists;      /* every 128 drawn pictures: one number over everything so far */
struct Shown { u32 picture, number, flats; float list, build, flat, check, gpu; u16 gap, draws, tris, bad, sixty; };      /* sixty: the player had switched to 60 a second */
extern bool rate_sixty, rate_behind;      /* gate4/lib.cpp */
extern volatile u32 room_drawn; extern u64 room_busy; u32 room_refresh(void);      /* pictures shown so far; time core 2 worked; refreshes of the screen */
      /* ms: translating the models' list, making the chip's commands for it, windows and effects (both), the numbers for the comparison (not part of a real game), the chip. bad: unknown pieces, missing bones */
extern std::vector<Shown> shown; extern volatile int room_state;      /* 0 not ready, 1 ready, 2 failed */
extern u64 room_waited;                    /* game side: ticks spent waiting for the drawing, since it was last set to 0 */
extern u64 room_copying;                   /* game side: ticks spent copying what the game sends (part of the game's time) */
bool room_start(bool emulator);            /* the thread on core 2: reads the models */
void room_end(void);                       /* game side: comes back when the last picture is read */
void room_report(char* to, u32 size);      /* what the general layer did and did not know */
bool room_chip(void); float room_free(void); extern u32 room_models, room_kb; extern char room_error[64];
