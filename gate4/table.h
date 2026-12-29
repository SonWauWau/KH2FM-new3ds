#pragma once
#include <stdint.h>
struct FnTab { uint32_t a; void (*f)(void); const char* n; };      /* a function that can be called through a register, tools/lean_fast.py: thunk */
