/* All converted models of the game in one file (gate7/pack.py): which file of the disc holds which models, and where they are. Used by the PC (gate4/live.cpp) and by the app (gate7/stage.cpp).
 * The game reads a file of the disc -> its models are fetched as well, before the next list of the game is translated */
#pragma once
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "../gate6/lists.h"
struct Store
{
    struct File { uint32_t lsn, first, count; }; struct Entry { uint32_t at, size; char name[24]; };      /* at: in steps of 128 bytes */
    std::vector<File> files; std::vector<lists::Sample> samples; std::vector<uint32_t> sample_at; std::vector<Entry> entries; bool (*get)(uint64_t at, uint8_t* to, uint32_t n) = nullptr;      /* get: reads from the file with the models (64 bit places: the C library of the 3DS stops at 2 GB) */
    bool open(const char* index)
    {
        FILE* f = fopen(index, "rb"); if (!f) return false; uint32_t h[4]; bool ok = fread(h, 4, 4, f) == 4 && h[0] == 0x31304D4B;
        if (ok) { files.resize(h[1]); entries.resize(h[2]); ok = fread(files.data(), sizeof(File), h[1], f) == h[1] && fread(entries.data(), sizeof(Entry), h[2], f) == h[2]; }
        if (ok && h[3]) { samples.resize(h[3]); ok = fread(samples.data(), sizeof(lists::Sample), h[3], f) == h[3]; } sample_at.assign(entries.size() + 1, 0); for (const lists::Sample& s : samples) if (s.model < entries.size()) sample_at[s.model + 1]++; for (size_t i = 0; i < entries.size(); i++) sample_at[i + 1] += sample_at[i];      /* sorted by model */
        for (File& x : files) if (ok && x.count && (!strncmp(entries[x.first].name, "gumiobj", 7) || !strncmp(entries[x.first].name, "G_BL", 4))) x.count = 0;      /* the blocks of the Gummi ships: the game colours them itself (gate6/strange.h) */
        fclose(f); return ok;
    }
    void mark(uint32_t id, lists::Model* m) const { m->nsample = sample_at[id + 1] - sample_at[id]; m->samples = m->nsample ? &samples[sample_at[id]] : nullptr; }
    const File* at(uint32_t lsn) const { auto i = std::lower_bound(files.begin(), files.end(), lsn, [](const File& f, uint32_t v) { return f.lsn < v; }); return i != files.end() && i->lsn == lsn ? &*i : nullptr; }
bool part(uint32_t id, uint32_t from, uint8_t* to, uint32_t n) const { return get && get(entries[id].at * 128ull + from, to, n); }      /* a piece of a model */
    bool read(uint32_t id, uint8_t* to) const { const Entry& e = entries[id]; return get && get(e.at * 128ull, to, e.size); }
};
