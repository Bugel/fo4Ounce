// The entry for crashes. nx-hbloader hands the kernel's call on to the start of the NRO, and that comes here (libnx's own entry, which is weak, first asks
// whether a debugger is attached and ends the app when the question itself fails, as it seems to do on the Switch 2). x0: kind of exception, x1: what the
// kernel saved (x0-x8, lr, sp, pc, pstate, afsr0, afsr1, esr, far); x9-x29 and the vector registers still hold the values of the thread that crashed.
// All of it goes to __nx_exceptiondump (ThreadExceptionDump); then the thread goes on in f4_exception_go, on a stack of its own.
    .section .text.f4_exception, "ax", %progbits
    .global __libnx_exception_entry
    .type __libnx_exception_entry, %function
__libnx_exception_entry:
    cbz x1, 9f
    adrp x2, __nx_exceptiondump
    add x2, x2, :lo12:__nx_exceptiondump
    mov x5, x2
    str w0, [x2], #16
    ldp x3, x4, [x1]
    stp x3, x4, [x2], #16
    ldp x3, x4, [x1, #16]
    stp x3, x4, [x2], #16
    ldp x3, x4, [x1, #32]
    stp x3, x4, [x2], #16
    ldp x3, x4, [x1, #48]
    stp x3, x4, [x2], #16
    ldr x3, [x1, #64]
    stp x3, x9, [x2], #16
    stp x10, x11, [x2], #16
    stp x12, x13, [x2], #16
    stp x14, x15, [x2], #16
    stp x16, x17, [x2], #16
    stp x18, x19, [x2], #16
    stp x20, x21, [x2], #16
    stp x22, x23, [x2], #16
    stp x24, x25, [x2], #16
    stp x26, x27, [x2], #16
    stp x28, x29, [x2], #16
    ldp x3, x4, [x1, #72]        // lr, sp
    stp x3, x4, [x2], #16
    ldr x3, [x1, #88]            // pc
    stp x3, xzr, [x2], #16
    stp q0, q1, [x2], #32
    stp q2, q3, [x2], #32
    stp q4, q5, [x2], #32
    stp q6, q7, [x2], #32
    stp q8, q9, [x2], #32
    stp q10, q11, [x2], #32
    stp q12, q13, [x2], #32
    stp q14, q15, [x2], #32
    stp q16, q17, [x2], #32
    stp q18, q19, [x2], #32
    stp q20, q21, [x2], #32
    stp q22, q23, [x2], #32
    stp q24, q25, [x2], #32
    stp q26, q27, [x2], #32
    stp q28, q29, [x2], #32
    stp q30, q31, [x2], #32
    ldp x3, x4, [x1, #96]        // pstate and afsr0, afsr1 and esr
    stp x3, x4, [x2], #16
    ldr x3, [x1, #112]           // far
    str x3, [x2]
    str x5, [x1]                 // x0 for f4_exception_go
    adrp x3, __nx_exception_stack
    add x3, x3, :lo12:__nx_exception_stack
    adrp x4, __nx_exception_stack_size
    ldr x4, [x4, :lo12:__nx_exception_stack_size]
    add x3, x3, x4
    str x3, [x1, #80]
    adrp x3, f4_exception_go
    add x3, x3, :lo12:f4_exception_go
    str x3, [x1, #88]
    mov w0, wzr
    svc 0x28                     // ReturnFromException
9:  mov w0, #0xf801
    svc 0x28
    b 9b
    .size __libnx_exception_entry, .-__libnx_exception_entry

    .global f4_exception_go
    .type f4_exception_go, %function
f4_exception_go:
    bl __libnx_exception_handler
    svc 0x07                     // ExitProcess
    b .
