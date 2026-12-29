/* The game's movies. The game's own player needs the PS2's video chip, so its commands come here instead (gate4/build.py): 0 open, 1 play, 2 close, 3 pause, 4 go on, 5 state (2 ready, 3 plays, 5 over), 6 the next picture, 7 its number.
 * A record of movies.bin is one picture (ETC1, 32000 bytes) and its sound (IMA ADPCM, 1601.6 samples); the game's clock says which one is due, so picture and sound cannot drift apart. Without the files a movie is over after a second */
#include "../gate4/os.h"
#include "snd.h"
#include "movie.h"
#include <atomic>
typedef int16_t s16; typedef int8_t s8;
enum { REC = 33792, ETC = 32000, RING = 32768 }; struct Film { char name[8]; u32 first, count; }; static std::vector<Film> films; static const Film* film = nullptr;
bool (*movie_get)(uint64_t, uint8_t*, uint32_t) = nullptr; void (*movie_show)(const uint8_t*) = nullptr; uint32_t movie_shown = 0, movie_bad = 0;
static u32 state = 0; static bool held = false; static long t0 = 0, hold = 0, last = -1; static u8* rec = nullptr; static s16* ring = nullptr; static std::atomic<u32> from{0}, upto{0}; static u32 start = 0;
bool movie_list(const char* index) { FILE* f = fopen(index, "rb"); if (!f) return false; u32 h[2]; bool ok = fread(h, 4, 2, f) == 2 && h[0] == 0x31304D4B && h[1] < 100; if (ok) { films.resize(h[1]); ok = fread(films.data(), sizeof(Film), h[1], f) == h[1]; } fclose(f); if (!ok) films.clear(); return ok; }
static long length(void) { static const long len = getenv("MOVIE") ? atol(getenv("MOVIE")) : 60; return film ? film->count * 2 : len; }
static const s16 STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767}; static const s8 IX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static void sound(const u8* p, u32 pic)
{
    s16 h[4]; memcpy(h, p, 8); int v[2] = {h[0], h[2]}, x[2] = {std::clamp<int>(h[1], 0, 88), std::clamp<int>(h[3], 0, 88)}; p += 8; const u32 a = (u32)((u64)pic * 8008 / 5), b = (u32)((u64)(pic + 1) * 8008 / 5);
    for (u32 s = a; s < b; s++) { const u8 c = *p++; const u32 o = (start + s) % RING * 2; for (int k = 0; k < 2; k++) { const int q = k ? c >> 4 : c & 15, st = STEP[x[k]]; int d = st >> 3; if (q & 4) d += st; if (q & 2) d += st >> 1; if (q & 1) d += st >> 2; v[k] = std::clamp(q & 8 ? v[k] - d : v[k] + d, -32768, 32767); x[k] = std::clamp(x[k] + IX[q & 7], 0, 88); ring[o + k] = (s16)v[k]; } } upto = start + b;
}
static void place(long pic) { start = snd_told() + 801 - (u32)((u64)pic * 8008 / 5); from = snd_told() + 801; upto = (u32)from; }      /* the next picture's sound begins with the next 1/60 s */
static void step(void)
{
    if (!film || held || !rec) return; const long pic = (frames - t0) / 2; if (pic == last || pic >= (long)film->count) return; last = pic;
    if (!movie_get((u64)(film->first + pic) * REC, rec, REC)) { movie_bad++; return; } movie_shown++; if (movie_show) movie_show(rec); if (ring) sound(rec + ETC, pic);
}
void movie_frame(void) { if (state == 3 && !held) { if (frames - t0 >= length()) { state = 5; note("movie over"); } else step(); } }
/* the sound's side, on another core: adds the movie's sound to n samples that begin at the time `at` */
template <class T> static void mix_into(T* out, uint32_t n, uint32_t at, s32 most) { const u32 a = from, b = upto; if (a == b || !ring) return; for (u32 i = 0; i < n; i++) { const u32 t = at + i; if ((s32)(t - a) < 0 || (s32)(b - t) <= 0) continue; const u32 o = t % RING * 2; for (int k = 0; k < 2; k++) out[2 * i + k] = (T)std::clamp<s32>(out[2 * i + k] + ring[o + k], -most - 1, most); } }
void movie_mix(int16_t* out, uint32_t n, uint32_t at) { mix_into(out, n, at, 32767); } void movie_mix(int32_t* out, uint32_t n, uint32_t at) { mix_into(out, n, at, 1 << 24); }
u32 movie_call(u32 cmd, u32 arg)
{
    switch (cmd) {
    case 0: { const std::string p = text(arg); size_t a = p.rfind('/'), b = p.rfind('.'); a = a == std::string::npos ? 0 : a + 1; const std::string n = p.substr(a, b == std::string::npos || b < a ? std::string::npos : b - a); film = nullptr; if (movie_get) for (auto& f : films) if (!strncmp(f.name, n.c_str(), 8)) film = &f; if (film && !rec) { rec = (u8*)malloc(REC); ring = (s16*)calloc(RING, 4); if (!rec) film = nullptr; } state = 2; held = false; last = -1; if (film) note("movie %s, %u pictures", p.c_str(), film->count); else note("movie left out: %s", p.c_str()); return 0; }
    case 1: if (state != 2) return -1; state = 3; t0 = frames; last = -1; place(0); step(); return 0;
    case 2: state = 0; note("movie closed after %ld of %ld", frames - t0, length()); from = (u32)upto; if (movie_show) movie_show(nullptr); film = nullptr; free(rec); rec = nullptr; return 0;      /* the ring stays: the sound's side may just be reading it */
    case 3: if (state == 3 && !held) { held = true; hold = frames; } return 0;
    case 4: if (state == 3 && held) { held = false; t0 += frames - hold; place((frames - t0) / 2 + 1); } return 0;
    case 5: return state;
    case 7: return state >= 3 ? ((held ? hold : frames) - t0) / 2 : 0;
    default: return 0;
    }
}
#ifndef __3DS__
/* PC: MOVIES=1: with the movies (recordings from before need them left out) */
static FILE* pc_file; static struct PcMovie { PcMovie() { if (!getenv("MOVIES")) return; const std::string d = std::string(getenv("HOME")) + "/kh2-3ds/build/game/"; pc_file = fopen((d + "movies.bin").c_str(), "rb"); if (pc_file && movie_list((d + "movies.idx").c_str())) movie_get = [](uint64_t at, uint8_t* to, uint32_t n) { return !fseeko(pc_file, at, SEEK_SET) && fread(to, 1, n, pc_file) == n; }; } } pc_movie;
#endif
