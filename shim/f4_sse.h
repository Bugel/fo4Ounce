// The x86 vector intrinsics on ARM: sse2neon.
#pragma once
#define SSE2NEON_PRECISE_MINMAX (1)   // x86: the second operand when either is NaN
#include "sse2neon_f4.h"
#define __rdtsc _rdtsc_f4
static __inline unsigned __int64 _rdtsc_f4(void) { unsigned __int64 t; __asm__ __volatile__("mrs %0, cntvct_el0" : "=r"(t)); return t; }
