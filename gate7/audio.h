/* audio.cpp */
#pragma once
#include <3ds.h>
#include <algorithm>
bool audio_start(void* (*memory)(u32), bool record); extern const char* audio_way; extern u64 audio_busy; extern u32 audio_parts, audio_limit, audio_dsp, audio_gaps;      /* audio_limit: how many percent of core 1 the system gives us */
extern volatile bool audio_pause;
