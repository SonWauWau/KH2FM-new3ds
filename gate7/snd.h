/* the game's sound: snd.cpp */
#pragma once
#include <stdint.h>
#include <string>
extern bool snd_on; bool snd_module(const std::string& name); bool snd_dma(uint32_t src, uint32_t dst, uint32_t n); bool snd_call(uint32_t sid, uint32_t f, uint32_t from, uint32_t n, uint32_t to, uint32_t m); uint32_t snd_alloc(uint32_t n); void snd_free(uint32_t p); std::string host_snd(const char* name);
void snd_time(void); uint32_t snd_told(void); bool snd_open(void); int32_t snd_behind(void); void snd_mix(int16_t* out, uint32_t n, uint32_t keep); void snd_exact(int16_t* out, uint32_t n); void snd_speaker(bool on); extern float snd_ratio; extern uint32_t snd_lost, snd_starved, snd_skipped, snd_voices, snd_most, snd_spliced, snd_held, snd_turned;
