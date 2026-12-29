/* The game's sound on the 3DS, 32728 samples a second (the rate of its sound chip; snd_mix makes them): a thread on core 1 makes it (snd_mix), the DSP plays it; without the DSP's own program on the SD card (3ds/dspfirm.cdc) the simple sound hardware (CSND) does */
#include <3ds.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "audio.h"
#include "snd.h"
enum { PART = 256, PARTS = 7, KEEP = 3072, LOOP = 8192 }; static s16* mem; static ndspWaveBuf wb[PARTS]; static LightEvent e_free; static volatile bool on = false; static volatile bool asleep = false; const char* audio_way = "none"; u64 audio_busy = 0; u32 audio_limit = 0; u32 audio_parts = 0, audio_dsp = 0;      /* audio_dsp: bit 0 = its memory is ours; the rest: why it did not start */ static FILE* rec; u32 audio_gaps = 0;      /* how often the loudspeaker ran dry: that crackles */
volatile bool audio_pause = false;      /* the lid is closed: silence, and the music waits */
static void make(s16* to) { if (audio_pause) { memset(to, 0, PART * 4); return; } const u64 t = svcGetSystemTick(); for (int i = 0; i < PART; i += 256) snd_mix(to + 2 * i, 256, KEEP); audio_busy += svcGetSystemTick() - t; audio_parts++; if (rec) { fwrite(to, 4, PART, rec); if (audio_parts > 32728 * 240 / PART) { fclose(rec); rec = nullptr; } } }
static void by_dsp(void*) { for (;;) { bool any = false; { static bool ran = false; int done = 0; for (auto& w : wb) done += w.status == NDSP_WBUF_DONE; if (done == PARTS && ran) audio_gaps++; ran = true; } snd_speaker(!osIsHeadsetConnected()); for (auto& w : wb) if (w.status == NDSP_WBUF_DONE || w.status == NDSP_WBUF_FREE) { make(w.data_pcm16); DSP_FlushDataCache(w.data_pcm16, PART * 4); ndspChnWaveBufAdd(0, &w); any = true; } if (!any) LightEvent_WaitTimeout(&e_free, 20000000); } }
/* CSND: two rings that play on and on; its clock is the processor's / 4 / 2048 = 32728 samples a second, so the place can be worked out */
static void by_csnd(void*)
{
    s16 *L = mem, *R = mem + LOOP; static s16 b[PART * 2]; const u64 t0 = svcGetSystemTick(); u64 made = 0;
    csndPlaySound(8, SOUND_REPEAT | SOUND_FORMAT_16BIT, 32728, 1.0f, -1.0f, L, L, LOOP * 2); csndPlaySound(9, SOUND_REPEAT | SOUND_FORMAT_16BIT, 32728, 1.0f, 1.0f, R, R, LOOP * 2);
    for (;;) { const u64 at = (svcGetSystemTick() - t0) / (4 * 2048); if (made < at) made = at / PART * PART + PART; if (made - at > PART * 6) { svcSleepThread(4000000); continue; } make(b); const u32 o = made % LOOP; for (int i = 0; i < PART; i++) L[o + i] = b[2 * i], R[o + i] = b[2 * i + 1]; GSPGPU_FlushDataCache(L + o, PART * 2); GSPGPU_FlushDataCache(R + o, PART * 2); made += PART; }
}
bool audio_start(void* (*memory)(u32), bool record)
{
    snd_on = true; if (!(mem = (s16*)memory(std::max<u32>(PART * PARTS * 4, LOOP * 4))) || !snd_open()) { snd_on = false; audio_way = "no memory"; return false; } memset(mem, 0, std::max<u32>(PART * PARTS * 4, LOOP * 4)); LightEvent_Init(&e_free, RESET_ONESHOT); if (record) rec = fopen("sdmc:/kh2/sound.raw", "wb");
    APT_SetAppCpuTimeLimit(80); APT_GetAppCpuTimeLimit(&audio_limit); if (audio_limit < 30) APT_SetAppCpuTimeLimit(30), APT_GetAppCpuTimeLimit(&audio_limit); void (*f)(void*) = nullptr;
    MemInfo mi = {}; PageInfo pi = {}; const bool may = R_SUCCEEDED(svcQueryMemory(&mi, &pi, 0x1FF50000)) && mi.state != MEMSTATE_FREE && (mi.perm & MEMPERM_WRITE); audio_dsp = may ? 1 : 0;      /* may the app write into the DSP's memory (gate7/build.sh)? ndspInit does not ask, it crashes */
    if (Result r = -1; (may || record) && R_SUCCEEDED(r = ndspInit())) { ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspSetClippingMode(NDSP_CLIP_NORMAL);      /* libctru starts with the "soft" way, which bends everything loud; ours never goes over */ ndspChnReset(0); ndspChnSetInterp(0, NDSP_INTERP_NONE); ndspChnSetRate(0, NDSP_SAMPLE_RATE); ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16); float mix[12] = {1, 1}; ndspChnSetMix(0, mix); for (int i = 0; i < PARTS; i++) { memset(&wb[i], 0, sizeof(wb[i])); wb[i].data_pcm16 = mem + i * PART * 2; wb[i].nsamples = PART; } ndspSetCallback([](void*) { LightEvent_Signal(&e_free); }, nullptr); audio_way = "DSP"; f = by_dsp; }
    else if (audio_dsp |= (u32)r & ~1u; R_SUCCEEDED(csndInit())) { audio_way = "CSND"; f = by_csnd; } else { audio_way = "no way to play it"; return false; }
    if (!threadCreate(f, nullptr, 32 << 10, 0x19, 1, true) && !threadCreate(f, nullptr, 32 << 10, 0x19, 2, true)) { audio_way = "no thread"; return false; } return true;
}
