// What Microsoft's compiler and C library give the game that the Switch's do not. On Windows long is 4 bytes and wchar_t is 2.
#include "f4_port.h"
#include <string.h>
typedef volatile int32_t vl;
int32_t _InterlockedCompareExchange(vl *p, int32_t to, int32_t from) { __atomic_compare_exchange_n(p, &from, to, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return from; }
int32_t _InterlockedExchangeAdd(vl *p, int32_t v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
int32_t _InterlockedIncrement(vl *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
int32_t _InterlockedDecrement(vl *p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
uint64_t _rdtsc_f4(void) { uint64_t t; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(t)); return t; }
int64_t _abs64(int64_t v) { return v < 0 ? (int64_t)-(uint64_t)v : v; }
void _mm_prefetch(const char *p, int i) { __builtin_prefetch(p); }
void __stosd(uint32_t *p, uint32_t v, size_t n) { while (n--) *p++ = v; }
void __cpuidex(int32_t r[4], int32_t leaf, int32_t sub)   // the PC the game is to believe it runs on: SSE up to 4.1 (all of it goes through sse2neon), no AVX
{
    memset(r, 0, 16);
    if (leaf == 0) { r[0] = 1; memcpy(&r[1], "Genu", 4); memcpy(&r[3], "ineI", 4); memcpy(&r[2], "ntel", 4); }
    if (leaf == 1) { r[0] = 0x000106a5; r[2] = 1 | 1 << 9 | 1 << 19; r[3] = 1 << 4 | 1 << 8 | 1 << 15 | 1 << 23 | 1 << 24 | 1 << 25 | 1 << 26; }
    if (leaf == (int32_t)0x80000000) r[0] = 0x80000000;
}
void __cpuid(int32_t r[4], int32_t leaf) { __cpuidex(r, leaf, 0); }
// names.py renames the game's uses of wcslen and wcscmp to these
size_t f4wlen(const uint16_t *s) { size_t n = 0; while (s[n]) n++; return n; }
int f4wcmp(const uint16_t *a, const uint16_t *b) { while (*a && *a == *b) a++, b++; return *a < *b ? -1 : *a > *b; }
