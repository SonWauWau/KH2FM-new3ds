/* The game's sound on the 3DS, 32728 samples a second (the rate of its sound chip; snd_mix makes them): a thread on core 1 makes it (snd_mix), the DSP plays it; without the DSP's own program on the SD card (3ds/dspfirm.cdc) the simple sound hardware (CSND) does */
#include <3ds.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "audio.h"
#include "snd.h"
enum { PART = 256, PARTS = 7, KEEP = 3072, LOOP = 8192 }; static s16* mem; static ndspWaveBuf wb[PARTS]; static LightEvent e_free; static volatile bool on = false; static volatile bool asleep = false; const char* audio_way = "none"; u64 audio_busy = 0; u32 audio_limit = 0; u32 audio_parts = 0, audio_dsp = 0;      /* audio_dsp: bit 0 = its memory is ours; the rest: why it did not start */ static FILE* rec; u32 audio_gaps = 0;      /* how often the loudspeaker ran dry: that crackles */
volatile bool audio_pause = false;      /* the lid is closed: silence, and the music waits */
/* HOME button and the end of the app: the thread plays what it has given to the DSP, then stands still (audio_held) until it may go on, or ends */
static volatile bool hold = false, leave = false, held = false; static Thread th = nullptr, th2 = nullptr; static int inits = 0;
/* Two threads, one on core 1 and one on core 2; only the owner works, and only the owner gives the work away. While core 1 belongs to an app, the chip's commands seem to wait there (stage.cpp, beat_test) */
bool audio_two = false; static volatile int owner = 1; u32 audio_moves = 0, audio_at[3]; static float load_ = 0; static u64 moved_at = 0;
static void where(int me)      /* once for every part: how much of a core the sound needs, over about a second; not more than one move in three seconds */
{
    audio_at[me]++; static u64 t0 = 0, b0 = 0; static int n = 0; if (++n < 16) return; n = 0; const u64 t = svcGetSystemTick(); if (t0) load_ += ((float)(audio_busy - b0) / (t - t0) - load_) * .2f; t0 = t; b0 = audio_busy; if (!th2 || t - moved_at < 3ull * SYSCLOCK_ARM11) return;
    const int to = me == 2 ? load_ > .33f ? 1 : 2 : load_ < .24f ? 2 : 1; if (to == me) return; moved_at = t; audio_moves++; audio_limit = to == 1 ? 80 : 5; APT_SetAppCpuTimeLimit(audio_limit); owner = to;
}
static void make(s16* to) { if (audio_pause) { memset(to, 0, PART * 4); return; } const u64 t = svcGetSystemTick(); for (int i = 0; i < PART; i += 256) snd_mix(to + 2 * i, 256, KEEP); audio_busy += svcGetSystemTick() - t; audio_parts++; if (rec) { fwrite(to, 4, PART, rec); if (audio_parts > 32728 * 240 / PART) { fclose(rec); rec = nullptr; } } }
static void by_dsp(void* a) { const int me = (int)a; bool ran = false; for (;;) { bool any = false; if (owner != me) { if (leave) return; ran = false; svcSleepThread(3000000); continue; } if (hold) { bool busy = false; for (auto& w : wb) busy |= w.status == NDSP_WBUF_QUEUED || w.status == NDSP_WBUF_PLAYING; if (!busy) { held = true; if (leave) return; } ran = false; svcSleepThread(5000000); continue; } { int done = 0; for (auto& w : wb) done += w.status == NDSP_WBUF_DONE; if (done == PARTS && ran) audio_gaps++; ran = true; } snd_speaker(!osIsHeadsetConnected()); for (auto& w : wb) if (w.status == NDSP_WBUF_DONE || w.status == NDSP_WBUF_FREE) { make(w.data_pcm16); DSP_FlushDataCache(w.data_pcm16, PART * 4); ndspChnWaveBufAdd(0, &w); any = true; where(me); if (owner != me) break; } if (!any) LightEvent_WaitTimeout(&e_free, 20000000); } }
/* CSND: two rings that play on and on; its clock is the processor's / 4 / 2048 = 32728 samples a second, so the place can be worked out */
static void by_csnd(void*)
{
    s16 *L = mem, *R = mem + LOOP; static s16 b[PART * 2]; again: const u64 t0 = svcGetSystemTick(); u64 made = 0;
    csndPlaySound(8, SOUND_REPEAT | SOUND_FORMAT_16BIT, 32728, 1.0f, -1.0f, L, L, LOOP * 2); csndPlaySound(9, SOUND_REPEAT | SOUND_FORMAT_16BIT, 32728, 1.0f, 1.0f, R, R, LOOP * 2);
    for (;;) { if (hold) { CSND_SetPlayState(8, 0); CSND_SetPlayState(9, 0); csndExecCmds(true); while (hold) { held = true; if (leave) return; svcSleepThread(5000000); } memset(mem, 0, LOOP * 4); GSPGPU_FlushDataCache(mem, LOOP * 4); goto again; } const u64 at = (svcGetSystemTick() - t0) / (4 * 2048); if (made < at) made = at / PART * PART + PART; if (made - at > PART * 6) { svcSleepThread(4000000); continue; } make(b); const u32 o = made % LOOP; for (int i = 0; i < PART; i++) L[o + i] = b[2 * i], R[o + i] = b[2 * i + 1]; GSPGPU_FlushDataCache(L + o, PART * 2); GSPGPU_FlushDataCache(R + o, PART * 2); made += PART; }
}
static bool dsp_ours(void) { MemInfo mi = {}; PageInfo pi = {}; return R_SUCCEEDED(svcQueryMemory(&mi, &pi, 0x1FF50000)) && mi.state != MEMSTATE_FREE && (mi.perm & MEMPERM_WRITE); }
/* The start sound: 16 bits, two channels, on channel 1 of the DSP; the game's sound has channel 0. The DSP is only started once (libctru counts), so audio_start later goes on with it. Anything missing: no sound, nothing else */
static ndspWaveBuf hello; static bool hello_on = false;
int audio_hello_state(void) { return !hello_on ? -1 : hello.status == NDSP_WBUF_DONE; }
void audio_hello(const char* file)
{
    FILE* f = fopen(file, "rb"); if (!f) return; fseek(f, 0, SEEK_END); const long n = ftell(f) & ~3L; rewind(f); s16* p = n > 0 && n < 1 << 20 ? (s16*)linearAlloc(n) : nullptr; const bool all = p && fread(p, 1, n, f) == (size_t)n; fclose(f);
    if (!all || !dsp_ours() || R_FAILED(ndspInit())) { if (p) linearFree(p); return; } inits++;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspSetClippingMode(NDSP_CLIP_NORMAL); ndspChnReset(1); ndspChnSetInterp(1, NDSP_INTERP_NONE); ndspChnSetRate(1, NDSP_SAMPLE_RATE); ndspChnSetFormat(1, NDSP_FORMAT_STEREO_PCM16); float mix[12] = {1, 1}; ndspChnSetMix(1, mix); memset(&hello, 0, sizeof(hello)); hello.data_pcm16 = p; hello.nsamples = n / 4; DSP_FlushDataCache(p, n); ndspChnWaveBufAdd(1, &hello); hello_on = true;
}
bool audio_start(void* (*memory)(u32), bool record)
{
    snd_on = true; if (!(mem = (s16*)memory(std::max<u32>(PART * PARTS * 4, LOOP * 4))) || !snd_open()) { snd_on = false; audio_way = "no memory"; return false; } memset(mem, 0, std::max<u32>(PART * PARTS * 4, LOOP * 4)); LightEvent_Init(&e_free, RESET_ONESHOT); if (record) rec = fopen("sdmc:/kh2/sound.raw", "wb");
    APT_SetAppCpuTimeLimit(80); APT_GetAppCpuTimeLimit(&audio_limit); if (audio_limit < 30) APT_SetAppCpuTimeLimit(30), APT_GetAppCpuTimeLimit(&audio_limit); void (*f)(void*) = nullptr;
    const bool may = dsp_ours(); audio_dsp = may ? 1 : 0;      /* may the app write into the DSP's memory (gate7/build.sh)? ndspInit does not ask, it crashes */
    if (Result r = -1; (may || record) && R_SUCCEEDED(r = ndspInit())) { inits++; ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspSetClippingMode(NDSP_CLIP_NORMAL);      /* libctru starts with the "soft" way, which bends everything loud; ours never goes over */ ndspChnReset(0); ndspChnSetInterp(0, NDSP_INTERP_NONE); ndspChnSetRate(0, NDSP_SAMPLE_RATE); ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16); float mix[12] = {1, 1}; ndspChnSetMix(0, mix); for (int i = 0; i < PARTS; i++) { memset(&wb[i], 0, sizeof(wb[i])); wb[i].data_pcm16 = mem + i * PART * 2; wb[i].nsamples = PART; } ndspSetCallback([](void*) { LightEvent_Signal(&e_free); }, nullptr); audio_way = "DSP"; f = by_dsp; }
    else if (audio_dsp |= (u32)r & ~1u; R_SUCCEEDED(csndInit())) { audio_way = "CSND"; f = by_csnd; } else { audio_way = "no way to play it"; return false; }
    if (audio_two && f == by_dsp) th2 = threadCreate(f, (void*)2, 32 << 10, 0x19, 2, false); if (!(th = threadCreate(f, (void*)1, 32 << 10, 0x19, 1, false))) { if (th2) { owner = 2; return true; } if (!(th = threadCreate(f, (void*)1, 32 << 10, 0x19, 2, false))) { audio_way = "no thread"; return false; } } return true;
}
void audio_hold(void) { if (hello_on && hello.status != NDSP_WBUF_DONE) ndspChnWaveBufClear(1); if (!th && !th2) return; held = false; hold = true; for (int i = 0; i < 200 && !held; i++) svcSleepThread(5000000); }
void audio_go_on(void) { if (!th && !th2) return; APT_SetAppCpuTimeLimit(audio_limit); held = false; hold = false; LightEvent_Signal(&e_free); }
bool audio_stop(void)      /* the thread ends, then the DSP is given back: a DSP that plays on from memory that is gone, or a thread that wakes up without its memory, takes the whole console down */
{
    if (th || th2) { leave = true; audio_hold(); for (Thread* x : {&th, &th2}) if (*x) { if (R_FAILED(threadJoin(*x, 2000000000ull)) || !held) return false; threadFree(*x); *x = nullptr; } if (!strcmp(audio_way, "CSND")) csndExit(); } if (rec) fclose(rec), rec = nullptr; for (; inits; inits--) ndspExit(); return true;
}
