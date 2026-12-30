/* The whole game's drawing side: stage.cpp runs on core 2, the game on core 0 (game.cpp). From gate6/walk, which stays as it was tested */
#pragma once
#include <3ds.h>
#include <vector>
#define FOLDER "sdmc:/kh2/"
enum { SHOW_FROM = 0, SHOW_TO = 0x7FFFFFF0, RULE_FROM = 0, STEPS = 18000 };      /* pictures of the game: drawn from SHOW_FROM on, the player steers and the times count from RULE_FROM on. STEPS: that many are written down, ten minutes */
struct Check { u32 picture, chain; }; extern std::vector<Check> room_checks; extern u32 room_chain, room_steps, room_missing, room_lists;      /* every 128 drawn pictures: one number over everything so far */
struct Shown { u32 picture, number, flats; float list, build, flat, check, gpu; u16 gap, draws, tris, bad, sixty; };      /* sixty: the player had switched to 60 a second */
/* the times of every step, the last TOOK ones: picture (top bit: 60 is on; the next one: with a picture between), the game in 1/100 ms, refreshes since the step before, ms the game stood still for the card, then in 1/10 ms: translating, windows, commands, the chip */
struct Took { u32 picture; u16 game; u8 gap, blocked, list, flat, draw, gpu; }; enum { TOOK = 100000 }; extern Took* took; extern u32 took_n, room_game, room_blocked;
void room_fetch(u32 lsn); void room_deliver(void);      /* the models of a file: the reader fetches them, the game gets them */
/* what the player chose (lower screen): full: over the whole width of the screen, stretched; sharp: more points while the chip has time; ease: fewer points while it has none; smooth: a picture between every two steps of the game, so 60 a second; eight: 800 points (640 in the PS2's shape), one for every point of the wide screen. cut_w, cut_h: the size of the last picture */
struct Wish { volatile bool full, sharp, ease, smooth, eight; }; extern Wish wish_; extern volatile int cut_w, cut_h; extern volatile float chip_ms; extern u32 cut_steps[10]; extern float beat_ms[4]; extern char bank_text[160], try_text[700]; u32 room_huds(void);      /* how many pictures had their windows drawn sharper than the scene */
extern bool rate_sixty, rate_behind;      /* gate4/lib.cpp */
extern u32 mid_drawn, mid_late, mid_no[4];      /* pictures between two steps: shown; ready too late; left out: no time, a cut or another scene, a menu, copies */
extern volatile u32 room_drawn; extern u64 room_busy; u32 room_refresh(void);      /* pictures shown so far; time core 2 worked; refreshes of the screen */
      /* ms: translating the models' list, making the chip's commands for it, windows and effects (both), the numbers for the comparison (not part of a real game), the chip. bad: unknown pieces, missing bones */
extern std::vector<Shown> shown; extern volatile int room_state;      /* 0 not ready, 1 ready, 2 failed */
extern u64 room_waited;                    /* game side: ticks spent waiting for the drawing, since it was last set to 0 */
extern u64 room_copying;                   /* game side: ticks spent copying what the game sends (part of the game's time) */
void room_movie(const u8* etc1); void room_locks(void); void* room_memory(u32 n);      /* memory for the chips, from every core */
bool room_start(bool emulator, bool numbers);      /* the thread on core 2. numbers: one number over everything drawn, for the comparison with the PC (costs time) */
extern u32 room_evicted, room_fetched, room_failed; extern u64 room_fetching;      /* models thrown out, fetched, that did not fit; ticks for fetching */
bool room_hold(void); void room_go_on(void); bool room_stop(void);      /* HOME button: the drawing stands still, goes on; the end */
void room_end(void);                       /* game side: comes back when the last picture is read */
void room_report(char* to, u32 size);      /* what the general layer did and did not know */
bool room_chip(void); float room_free(void); const char* room_sizes(void); extern u32 room_models, room_kb; extern char room_error[64];
