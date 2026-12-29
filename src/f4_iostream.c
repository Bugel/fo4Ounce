// What src/msvcp/msvcp.cpp (Microsoft's iostreams, compiled from their sources) needs from C, and the two functions of the Concurrency runtime.
#define _GNU_SOURCE
#include "f4_text.h"
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <sys/random.h>
#endif
static pthread_mutex_t locks[4]; static pthread_once_t once = PTHREAD_ONCE_INIT;
static void make(void) { pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); for (int i = 0; i < 4; i++) pthread_mutex_init(&locks[i], &a); pthread_mutexattr_destroy(&a); }
void f4_lockit(int kind, int take) { pthread_once(&once, make); if ((unsigned)kind >= 4) return; if (take) pthread_mutex_lock(&locks[kind]); else pthread_mutex_unlock(&locks[kind]); }
unsigned f4_random(void)
{
    unsigned v;
#ifdef __SWITCH__
    randomGet(&v, sizeof v);
#else
    if (getrandom(&v, sizeof v, 0) != sizeof v) v = (unsigned)time(NULL) * 2654435761u;
#endif
    return v;
}
extern int w___uncaught_exception(void) __attribute__((weak));
int f4_uncaught(void) { return w___uncaught_exception ? w___uncaught_exception() : 0; }   // f4_eh.c's: it keeps a stream's destructor from throwing twice
void f4_wait(unsigned ms) { struct timespec t = {ms / 1000, ms % 1000 * 1000000}; nanosleep(&t, NULL); }
unsigned f4_scheduler_id(void) { static unsigned next; static __thread unsigned mine; if (!mine) mine = __atomic_add_fetch(&next, 1, __ATOMIC_SEQ_CST); return mine; }   // a number for the thread that asks; on Windows a pool of threads shares one. The game only tells waiters apart by it
void f4_use(const void *p) { __asm__ volatile("" : : "r"(p) : "memory"); }
extern double w_strtod(const char *, char **); extern int64_t w__strtoi64(const char *, char **, int); extern uint64_t w__strtoui64(const char *, char **, int);
double f4_number(const char *s, char **e, int single, long tens, int *err)
{
    char *end; double v = w_strtod(s, &end); if (e) *e = end; if (single && !tens && end != s) { char t[400]; size_t n = end - s; if (n < sizeof t) { memcpy(t, s, n); t[n] = 0; v = strtof(t, NULL); } } if (tens) v *= pow(10, tens); if (single) v = (float)v; if (err) *err = isinf(v) ? 34 : 0; return v;
}
long long f4_integer(const char *s, char **e, int base, int kind, int *err)   // 0 long, 1 unsigned long, 2 and 3 the 64-bit ones
{
    char *end; const char *p = s; while (*p == ' ' || (*p >= 9 && *p <= 13)) p++; int neg = *p == '-'; if (*p == '-' || *p == '+') p++; uint64_t v = w__strtoui64(p, &end, base), max = kind == 0 ? 0x7fffffffu + (uint64_t)neg : kind == 1 ? 0xffffffffu : kind == 2 ? INT64_MAX + (uint64_t)neg : UINT64_MAX;
    int over = v > max || (v == UINT64_MAX && end - p >= 20); if (e) *e = end == p ? (char *)s : end; if (err) *err = over ? 34 : 0; if (over) { if (neg && kind != 1 && kind != 3) return kind ? INT64_MIN : INT32_MIN; return (long long)max; } return (long long)(neg ? 0 - v : v);
}
