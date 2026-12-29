/* Set-up and comparison, the same on the PC and the 3DS. */
#pragma once
#include "bench.h"
#include <stdio.h>
#include <stdlib.h>
uint8_t *ram, *nb; void bench_seed(uint32_t s);
static const struct { uint32_t a, n, v[30]; } gdata[] = {
#include "gdata.inc"
};
/* everything the test functions can write, without the stack */
static const struct { uint32_t a, n; } region[] = {{0x33c000, 0x38000}, {0x3a7000, 0x12000}, {0x4f3000, 0x3000}, {0x800000, 0x42000}, {0x900000, 0x2000}, {0x1d9e000, 0x1000}};
enum { REGIONS = sizeof(region) / sizeof(region[0]), REGION_BYTES = 0x38000 + 0x12000 + 0x3000 + 0x42000 + 0x2000 + 0x1000 };
static void ram_reset(void)
{
    for (int r = 0; r < REGIONS; r++) memset(ram + region[r].a, 0, region[r].n);
    for (unsigned i = 0; i < sizeof(gdata) / sizeof(gdata[0]); i++) memcpy(ram + gdata[i].a, gdata[i].v, gdata[i].n * 4);
}
/* The native versions keep real pointers in memory; turn them into PS2 addresses, then both must be equal. */
static uint32_t unptr(uint32_t v) { const uint32_t b = (uint32_t)(uintptr_t)ram; return v - b < 0x2000000u ? v - b : v; }
static bool ptr_skip;                              /* set for anim */
static uint32_t ram_sum(int ptrs, uint8_t* copy)          /* ptrs: 0 unless a native version ran */
{
    uint32_t h = 2166136261u;
    for (int r = 0; r < REGIONS; r++)
        for (uint32_t i = 0; i < region[r].n; i += 4) {
            uint32_t v; memcpy(&v, ram + region[r].a + i, 4); const bool data = i % 0x4060 != 52 && i % 0x4060 != 0x100 + 1164;   /* anim: its only two pointers; counters can look like one */
            if ((ptrs == 1 && !(data && region[r].a == 0x800000 && ptr_skip)) || (ptrs == 2 && region[r].a != 0x800000 && region[r].a != 0x900000)) v = unptr(v);
            h = (h ^ v) * 16777619u; if (copy) { memcpy(copy, &v, 4); copy += 4; }
        }
    return h;
}
