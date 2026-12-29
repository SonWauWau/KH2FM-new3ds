/* Gate 5, second part: the drawing of Gate 3 beside the game. draw.cpp runs on core 2, host.cpp (game on core 0) keeps step with it */
#pragma once
#include <3ds.h>
struct Step { float game, io, cpu, gpu; u16 gap, ready, draws; u32 tris; };      /* ms; screen refreshes: gap since the step before began, ready from the step's begin until its picture was ready for the screen */
extern Step* steps[2]; extern volatile int draw_state;      /* 0 not ready, 1 ready, 2 failed */
extern bool draw_miscount; u32 draw_tick(void); bool draw_chip(void); float draw_free(void);      /* pictures so far; waiting for the graphics chip; free graphics memory, MB */
bool draw_start(bool emulator);                              /* the thread on core 2: files, first pictures */
void draw_begin(int scene, int n);                           /* game side, before the first step: comes back when step 0 may begin */
void draw_next(int k, float game, float io);                 /* game side: step k is done; comes back when the next one may begin (after the last: when the scene is over) */
