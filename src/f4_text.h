// Text formatting and reading as Microsoft's 2012 library does it (f4_format.c, f4_scan.c), shared with stdio and the iostreams.
#pragma once
#include "f4_win.h"
#include <string.h>
typedef uint16_t wch;
#define TRUNCATE_ ((size_t)-1)
int *w__errno(void);
#define ERR(e) (*w__errno() = (e))
void f4_bad_parameter(const char *where);   // Microsoft's library ends the program here; we log it and let the function return its error
// Where formatted text goes: memory of a given size, or, when flush is set, a small buffer that flush empties.
typedef struct f4_sink { char *at, *end; int64_t total; int wide, failed; void (*flush)(struct f4_sink *, const char *text, size_t bytes); void *to; char *base; } f4_sink;
int f4_vformat(f4_sink *s, const void *fmt, int fmt_wide, const char *va);   // the number of characters, or -1; va: 8 bytes for each argument
// Where scanf reads from: next gives a character or -1, back takes the last one back.
typedef struct f4_source { int (*next)(struct f4_source *); void (*back)(struct f4_source *, int c); const void *at; int64_t left; void *from; } f4_source;
int f4_vscan(f4_source *s, const void *fmt, int fmt_wide, int secure, const char *va);
int f4_digits17(double x, char d[18], int *decpt);   // |x| as 17 decimal digits 0.ddd * 10^decpt, rounded as Microsoft's library does; 0 for zero
static inline uint64_t f4_arg(const char **va) { uint64_t v; memcpy(&v, *va, 8); *va += 8; return v; }
// A variadic function of the game's kind: every argument, floats too, is in x0-x7 and then in 8-byte places on the stack. The entry writes the registers
// just below the stack ones, and calls the function that takes the arguments after the first N as a pointer. Written as: API int w_name(...); F4_VARIADIC(...)
#define F4_VARIADIC(name, n, to) __asm__(".text\n.balign 4\n.globl w_" #name "\n.type w_" #name ", %function\nw_" #name ":\n" \
    " stp x29, x30, [sp, #-80]!\n mov x29, sp\n stp x0, x1, [sp, #16]\n stp x2, x3, [sp, #32]\n stp x4, x5, [sp, #48]\n stp x6, x7, [sp, #64]\n" \
    " add x" #n ", sp, #16 + 8 * " #n "\n bl " #to "\n ldp x29, x30, [sp], #80\n ret\n.size w_" #name ", . - w_" #name "\n");
