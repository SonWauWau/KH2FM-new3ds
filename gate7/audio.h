/* audio.cpp */
#pragma once
#include <3ds.h>
#include <algorithm>
bool audio_start(void* (*memory)(u32), bool record); extern const char* audio_way; extern u64 audio_busy; extern u32 audio_parts, audio_limit, audio_dsp, audio_gaps, audio_moves, audio_at[3]; extern bool audio_two;      /* audio_two: the sound is made on core 2 as long as it needs little, on core 1 when it needs much; audio_at: parts made on each core */      /* audio_limit: how many percent of core 1 the system gives us */
extern volatile bool audio_pause; void audio_hold(void); void audio_go_on(void); bool audio_stop(void);      /* HOME button: silence and stand still, go on; the end */
void audio_hello(const char* file); int audio_hello_state(void);      /* a short sound when the app starts; -1: none, 0: playing, 1: played to its end */
