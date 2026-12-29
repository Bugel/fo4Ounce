// The part of <fenv.h> that sse2neon uses; Visual C++ 2012 has none. The rounding mode is FPCR bits 22-23.
#pragma once
#define FE_TONEAREST  0x000000
#define FE_UPWARD     0x400000
#define FE_DOWNWARD   0x800000
#define FE_TOWARDZERO 0xc00000
static __inline int fegetround(void) { unsigned long long r; __asm__ __volatile__("mrs %0, fpcr" : "=r"(r)); return (int)(r & 0xc00000); }
static __inline int fesetround(int m) { unsigned long long r; __asm__ __volatile__("mrs %0, fpcr" : "=r"(r)); r = (r & ~0xc00000ull) | (unsigned)m; __asm__ __volatile__("msr fpcr, %0" : : "r"(r)); return 0; }
