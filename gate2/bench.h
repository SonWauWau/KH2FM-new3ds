#pragma once
#include <stdint.h>
#include <string.h>
/* One call: up to five integer or pointer arguments (a0-a3, t0), up to seven floats (f12-f18). */
struct Args { uint32_t i[5]; float f[7]; };
enum { RET_NONE, RET_INT, RET_FLOAT, RET_PTR };
struct Kern {
    const char* name; uint32_t addr; int ret, count, passes, ptrs;  /* ptrs: pointers in memory: 0 none, 1 anywhere, 2 only in the global variables */
    void (*setup)(uint32_t p, int k, Args* a);      /* writes the data of call k; p: what a pointer to address 0 looks like */
    uint32_t (*native)(const Args* a);
};
extern const Kern kerns[]; extern const int nkerns;
extern uint8_t* ram;                                /* 32 MB, address 0 of the PS2 */
extern uint8_t* nb;                                 /* the same, for the native versions' global variables */
uint32_t nat_empty(const Args* a);
/* a translated version: every one has the same shape */
struct Variant { const char* name; void (*run)(uint32_t addr, const Args* a); uint32_t (*reti)(void); float (*retf)(void); void (*empty)(const Args* a);
    uint32_t (*(*get)(uint32_t addr))(const Args*); };      /* get: the function to call, for a version with arguments in host registers: timed exactly like the native one */
