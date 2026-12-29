@ Rare helpers that change nothing but their result (and lr): translated code around a call of them needs to save no registers.
    .arch armv6k
    .fpu vfpv2
    .arm
    .text
    .balign 32
    .global gm_host_k
    .type gm_host_k, %function
gm_host_k:                      @ r0: address -> host pointer
    push {r1-r3, ip, lr}
    mov r1, sp
    bic sp, sp, #7
    push {r1, r2}
    vpush {d0-d7}
    vmrs r1, fpscr
    push {r1, r2}
    bl gm_host_c
    pop {r1, r2}
    vmsr fpscr, r1
    vpop {d0-d7}
    pop {r1, r2}
    mov sp, r1
    pop {r1-r3, ip, pc}
    .global gm_yield_k
    .type gm_yield_k, %function
gm_yield_k:                      @ r0: budget -> new budget
    push {r1-r3, ip, lr}
    mov r1, sp
    bic sp, sp, #7
    push {r1, r2}
    vpush {d0-d7}
    vmrs r1, fpscr
    push {r1, r2}
    bl gm_yield_c
    pop {r1, r2}
    vmsr fpscr, r1
    vpop {d0-d7}
    pop {r1, r2}
    mov sp, r1
    pop {r1-r3, ip, pc}
    .global gm_float_k
    .type gm_float_k, %function
gm_float_k:                     @ r0: which operation, s0-s11: operands -> s0-s3
    push {r0-r3, ip, lr}
    mov r1, sp
    bic sp, sp, #7
    push {r1, r2}
    vpush {d0-d7}
    mov r1, r0
    mov r0, sp
    vmrs r2, fpscr
    push {r2, r3}
    bl gm_float_c
    pop {r2, r3}
    vmsr fpscr, r2
    vpop {d0-d7}
    pop {r1, r2}
    mov sp, r1
    pop {r0-r3, ip, pc}
