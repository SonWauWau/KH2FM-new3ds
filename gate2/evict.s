@ 20 KB of code, one jump per 32 byte cache line: afterwards the 16 KB instruction cache holds only this
    .section .text.evict_code, "ax", %progbits
    .balign 32
    .global evict_code
    .type evict_code, %function
evict_code:
    .rept 640
    b 1f
    .space 28
1:
    .endr
    bx lr
