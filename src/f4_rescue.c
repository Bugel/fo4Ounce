// When the Switch's heap refuses a block (f4_pool.h says why it can do that with hundreds of MB free): give back set-aside memory, ask again, and say so in the log.
// All of malloc, calloc, realloc, memalign and aligned_alloc go through here (-Wl,--wrap in switch/Makefile): the game, DXVK and the graphics driver.
#ifdef __SWITCH__
#include <stddef.h>
#include <stdint.h>
#include "f4_thread.h"
#include <stdlib.h>
#include <switch2/memory/heap.h>
void f4_log(const char *f, ...);
void *__real_malloc(size_t); void *__real_calloc(size_t, size_t); void *__real_realloc(void *, size_t); void *__real_memalign(size_t, size_t); void *__real_aligned_alloc(size_t, size_t);
#define SPARES 3
#define SPARE ((64u << 20) - (64u << 10))                                 // with mimalloc's own 64 KB exactly two of its 32 MB pieces
static void *spare[SPARES]; static volatile int refused, given;
void f4_rescue_init(void) { for (int i = 0; i < SPARES; i++) if (!spare[i]) spare[i] = __real_malloc(SPARE); }
void f4_rescue_state(int *r, int *g) { *r = refused; *g = given; }
static int more(size_t n, void *who)
{
    int c = __atomic_add_fetch(&refused, 1, __ATOMIC_RELAXED), ok = 0;
    if (n <= SPARE) for (int i = 0; i < SPARES && !ok; i++) { void *p = __atomic_exchange_n(&spare[i], NULL, __ATOMIC_ACQ_REL); if (p) { free(p); __atomic_add_fetch(&given, 1, __ATOMIC_RELAXED); ok = 1; } }
    if (ok || c <= 40) f4_log("memory: %zu bytes refused to %p, %llu MB free%s\n", n, who, (unsigned long long)heapGetFreeSize() >> 20, ok ? "; 64 MB set aside given back" : "");
    return ok;
}
#define TRY(call, n) void *p = call; if (__builtin_expect(!p && (n), 0)) while (more(n, __builtin_return_address(0)) && !(p = call)); return p
void *__wrap_malloc(size_t n) { TRY(__real_malloc(n), n); }
void *__wrap_calloc(size_t a, size_t b) { size_t n; if (__builtin_mul_overflow(a, b, &n)) return NULL; TRY(__real_calloc(a, b), n); }
void *__wrap_realloc(void *q, size_t n) { TRY(__real_realloc(q, n), n); }
void *__wrap_memalign(size_t a, size_t n) { TRY(__real_memalign(a, n), n); }
void *__wrap_aligned_alloc(size_t a, size_t n) { TRY(__real_aligned_alloc(a, n), n); }
#endif
