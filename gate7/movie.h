/* the game's movies: movie.cpp; the files movies.idx and movies.bin come from gate7/movie.py */
#pragma once
#include <stdint.h>
extern bool (*movie_get)(uint64_t at, uint8_t* to, uint32_t n); extern void (*movie_show)(const uint8_t* etc1);      /* reads from movies.bin; shows a picture of 320 x 200 (0: none any more) */
bool movie_list(const char* index); uint32_t movie_call(uint32_t cmd, uint32_t arg); void movie_frame(void); void movie_mix(int16_t* out, uint32_t n, uint32_t at); void movie_mix(int32_t* out, uint32_t n, uint32_t at); extern uint32_t movie_shown, movie_bad;
