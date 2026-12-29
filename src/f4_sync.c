// Locks, events, mutexes, semaphores and waiting. Everything rests on one thing both systems have: to sleep while a 32-bit word keeps its value.
// One lock (big) guards the state of all objects that have a handle, so that "wait for all" takes them in one step; critical sections and SRW locks
// do not use it.
#ifndef __SWITCH__
#define _GNU_SOURCE
#endif
#include "f4_thread.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef __SWITCH__
#include <errno.h>
#include <linux/futex.h>
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#define LOAD(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define CAS(p, from, to) ({ uint32_t f_ = (from); __atomic_compare_exchange_n(p, &f_, to, 0, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE); })
#define relax() __asm__ volatile("yield")
#ifdef __x86_64__
#undef relax
#define relax() __asm__ volatile("pause")
#endif

int64_t f4_now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ll + t.tv_nsec; }
#ifdef __SWITCH__
int f4_sleep_on(volatile uint32_t *w, uint32_t is, int64_t ns) { return R_VALUE(svcWaitForAddress((void *)w, ArbitrationType_WaitIfEqual, is, ns < 0 ? -1 : ns)) == KERNELRESULT(TimedOut); }
void f4_wake(volatile uint32_t *w, int n) { svcSignalToAddress((void *)w, SignalType_Signal, 0, n == INT32_MAX ? -1 : n); }
void f4_pause(int64_t ns) { svcSleepThread(ns); }
#else
int f4_sleep_on(volatile uint32_t *w, uint32_t is, int64_t ns) { struct timespec t = {ns / 1000000000, ns % 1000000000}; int e = errno, r = syscall(SYS_futex, w, FUTEX_WAIT_PRIVATE, is, ns < 0 ? NULL : &t, NULL, 0) && errno == ETIMEDOUT; errno = e; return r; }
void f4_wake(volatile uint32_t *w, int n) { int e = errno; syscall(SYS_futex, w, FUTEX_WAKE_PRIVATE, n, NULL, NULL, 0); errno = e; }
void f4_pause(int64_t ns) { if (ns <= 0) sched_yield(); else { struct timespec t = {ns / 1000000000, ns % 1000000000}; while (clock_nanosleep(CLOCK_MONOTONIC, 0, &t, &t) == EINTR); } }
#endif

// a plain lock in one word: 0 free, 1 taken, 2 taken and somebody sleeps
static int take(volatile uint32_t *w) { return CAS(w, 0, 1); }
static void take_slow(volatile uint32_t *w, int spin)
{
    for (; spin > 0; spin--) { uint32_t v = LOAD(w); if (!v && take(w)) return; if (v == 2) break; relax(); }
    while (__atomic_exchange_n(w, 2, __ATOMIC_ACQUIRE)) f4_sleep_on(w, 2, -1);
}
static void drop(volatile uint32_t *w) { if (__atomic_exchange_n(w, 0, __ATOMIC_RELEASE) == 2) f4_wake(w, 1); }

// ---- critical sections: the game's 40 bytes, with Windows' fields where Windows has them; the lock word is in the place of the semaphore. All zero is a free one.
typedef struct { void *debug; volatile int32_t lock_count, recursion; volatile uint64_t owner; volatile uint32_t word, unused; uint64_t spin; } section;
_Static_assert(sizeof(section) == 40, "CRITICAL_SECTION");
#define SPINS 200
API void w_InitializeCriticalSection(void *p) { section *s = p; memset(s, 0, sizeof *s); s->debug = (void *)-1; s->lock_count = -1; }
API int w_InitializeCriticalSectionAndSpinCount(void *p, uint32_t spin) { w_InitializeCriticalSection(p); ((section *)p)->spin = spin & 0xffffff; return 1; }
API void w_DeleteCriticalSection(void *p) { section *s = p; memset(s, 0, sizeof *s); }   // Windows makes it unusable; games do use some after that at the end
API void w_EnterCriticalSection(void *p)
{
    section *s = p; uint32_t me = f4_self()->id;
    if (__atomic_load_n(&s->owner, __ATOMIC_RELAXED) == me) { s->recursion++; return; }
    if (!take(&s->word)) take_slow(&s->word, s->spin > SPINS || !s->spin ? SPINS : (int)s->spin);
    __atomic_store_n(&s->owner, me, __ATOMIC_RELAXED); s->recursion = 1;
}
API int w_TryEnterCriticalSection(void *p)
{
    section *s = p; uint32_t me = f4_self()->id;
    if (__atomic_load_n(&s->owner, __ATOMIC_RELAXED) == me) { s->recursion++; return 1; }
    if (!take(&s->word)) return 0; __atomic_store_n(&s->owner, me, __ATOMIC_RELAXED); s->recursion = 1; return 1;
}
API void w_LeaveCriticalSection(void *p)
{
    section *s = p; if (--s->recursion > 0) return; s->recursion = 0; __atomic_store_n(&s->owner, 0, __ATOMIC_RELAXED); drop(&s->word);
}

// ---- SRW locks: 8 bytes, all zero is a free one, not recursive. The first word counts the readers (all ones: a writer) and has a mark for sleeping
// readers and one for sleeping writers; the second counts the calls to writers. Writers go first, so readers cannot keep them out.
#define ONES 0x3fffffffu
#define R_WAIT 0x40000000u
#define W_WAIT 0x80000000u
typedef struct { volatile uint32_t state, call; } srw;
static int free_for_reading(uint32_t s) { return (s & ONES) < ONES - 1 && !(s & (R_WAIT | W_WAIT)); }
static void srw_call(srw *l, uint32_t s)   // nobody has it, somebody sleeps
{
    if (s == W_WAIT) { if (CAS(&l->state, s, 0)) { __atomic_add_fetch(&l->call, 1, __ATOMIC_RELEASE); f4_wake(&l->call, 1); return; } s = LOAD(&l->state); }
    if (s == (R_WAIT | W_WAIT)) { if (!CAS(&l->state, s, R_WAIT)) return; __atomic_add_fetch(&l->call, 1, __ATOMIC_RELEASE); f4_wake(&l->call, 1); s = R_WAIT; }   // whether a writer was woken is not known on the Switch: the readers too
    if (s == R_WAIT && CAS(&l->state, s, 0)) f4_wake(&l->state, INT32_MAX);
}
API void w_InitializeSRWLock(void *p) { *(volatile uint64_t *)p = 0; }
API int w_TryAcquireSRWLockExclusive(void *p) { srw *l = p; uint32_t s = LOAD(&l->state); while (!(s & ONES)) { if (CAS(&l->state, s, s | ONES)) return 1; s = LOAD(&l->state); } return 0; }
API int w_TryAcquireSRWLockShared(void *p) { srw *l = p; uint32_t s = LOAD(&l->state); while (free_for_reading(s)) { if (CAS(&l->state, s, s + 1)) return 1; s = LOAD(&l->state); } return 0; }
API void w_AcquireSRWLockExclusive(void *p)
{
    srw *l = p; if (CAS(&l->state, 0, ONES)) return;
    uint32_t others = 0; int spin = SPINS;
    for (;;) {
        uint32_t s = LOAD(&l->state);
        if (!(s & ONES)) { if (CAS(&l->state, s, s | ONES | others)) return; continue; }
        if (spin > 0 && !(s & W_WAIT)) { spin--; relax(); continue; }
        if (!(s & W_WAIT) && !CAS(&l->state, s, s | W_WAIT)) continue;
        others = W_WAIT;                                                  // from now on there may be others asleep that this one must not forget
        uint32_t c = LOAD(&l->call); s = LOAD(&l->state); if (!(s & ONES) || !(s & W_WAIT)) continue;
        f4_sleep_on(&l->call, c, -1); spin = SPINS;
    }
}
API void w_AcquireSRWLockShared(void *p)
{
    srw *l = p; int spin = SPINS;
    for (;;) {
        uint32_t s = LOAD(&l->state);
        if (free_for_reading(s)) { if (CAS(&l->state, s, s + 1)) return; continue; }
        if (spin > 0 && !(s & (R_WAIT | W_WAIT))) { spin--; relax(); continue; }
        if (!(s & R_WAIT) && !CAS(&l->state, s, s | R_WAIT)) continue;
        f4_sleep_on(&l->state, s | R_WAIT, -1); spin = SPINS;
    }
}
API void w_ReleaseSRWLockExclusive(void *p) { srw *l = p; uint32_t s = __atomic_sub_fetch(&l->state, ONES, __ATOMIC_RELEASE); if (s & (R_WAIT | W_WAIT)) srw_call(l, s); }
API void w_ReleaseSRWLockShared(void *p) { srw *l = p; uint32_t s = __atomic_sub_fetch(&l->state, 1, __ATOMIC_RELEASE); if (!(s & ONES) && (s & W_WAIT)) srw_call(l, s); }

// ---- objects with a handle
static volatile uint32_t big;
void f4_big_lock(void) { if (!take(&big)) take_slow(&big, SPINS); }
void f4_big_unlock(void) { drop(&big); }
enum { OK_ = 0, ABANDONED = 0x80, IO_DONE = 0xc0, LATE = 0x102, FAILED = -1 };
typedef struct f4_waiter { volatile uint32_t word; int n, all; uint32_t result; f4_thread *t; f4_kobj **k; f4_wait_node *nodes; struct f4_waiter *wake_next; } f4_waiter;

static int can_have(f4_kobj *k, f4_thread *t) { return k->o.kind == F4_MUTEX ? !k->owner || k->owner == t : k->count > 0; }
static int have(f4_kobj *k, f4_thread *t)   // 0x80 when the mutex was left by a thread that ended
{
    int r = 0;
    switch (k->o.kind) {
    case F4_EVENT: if (!k->manual) k->count = 0; break;
    case F4_SEMAPHORE: k->count--; break;
    case F4_MUTEX: if (!k->owner) { k->owner = t; k->own_prev = NULL; k->own_next = t->owned; if (t->owned) t->owned->own_prev = k; t->owned = k; } k->count++; if (k->left) { k->left = 0; r = ABANDONED; } break;
    }
    return r;
}
static int try_all(f4_kobj **k, int n, int all, f4_thread *t, uint32_t *result)
{
    if (!all) { for (int i = 0; i < n; i++) if (can_have(k[i], t)) { *result = i + have(k[i], t); return 1; } return 0; }
    for (int i = 0; i < n; i++) if (!can_have(k[i], t)) return 0;
    int left = 0; for (int i = 0; i < n; i++) left |= have(k[i], t); *result = left; return 1;
}
static void unlink_nodes(f4_waiter *w)
{
    for (int i = 0; i < w->n; i++) { f4_wait_node *x = &w->nodes[i]; f4_kobj *k = w->k[i]; if (x->prev) x->prev->next = x->next; else k->first = x->next; if (x->next) x->next->prev = x->prev; else k->last = x->prev; }
}
void f4_signal(f4_kobj *k)
{
    for (f4_wait_node *x = k->first; x && (k->o.kind == F4_MUTEX ? !k->owner : k->count > 0);) {
        f4_waiter *w = x->w; f4_wait_node *next = x->next; while (next && next->w == w) next = next->next;   // the same object twice in one wait
        if (try_all(w->k, w->n, w->all, w->t, &w->result)) { unlink_nodes(w); __atomic_store_n(&w->word, 1, __ATOMIC_RELEASE); f4_wake(&w->word, 1); }   // its memory is only gone once it got the big lock
        x = next;
    }
}
static int foreign_wait(f4_obj **o, int n, int all, uint32_t ms, int alert);
static uint32_t wait_kobj(f4_kobj **k, int n, int all, int64_t until, int alert)
{
    f4_thread *t = f4_self(); f4_wait_node nodes[n]; f4_waiter w = {0, n, all, 0, t, k, nodes};
    for (;;) {
        f4_big_lock();                                                    // an object that is set already comes before the calls, as on Windows
        if (alert && !try_all(k, n, all, t, &w.result)) { f4_big_unlock(); if (f4_run_apcs()) return IO_DONE; f4_big_lock(); } else if (alert) { f4_big_unlock(); return w.result; }
        if (try_all(k, n, all, t, &w.result)) { f4_big_unlock(); return w.result; }
        int64_t left = until < 0 ? -1 : until - f4_now_ns(); if (until >= 0 && left <= 0) { f4_big_unlock(); return LATE; }
        uint32_t poke = t->poke; if (alert && t->apcs) { f4_big_unlock(); continue; }
        for (int i = 0; i < n; i++) { nodes[i] = (f4_wait_node){NULL, k[i]->last, &w, i}; if (k[i]->last) k[i]->last->next = &nodes[i]; else k[i]->first = &nodes[i]; k[i]->last = &nodes[i]; }
        w.word = 0; f4_big_unlock(); int late = 0;
        if (alert) { while (!LOAD(&w.word) && !late && LOAD(&t->poke) == poke) { int64_t ns = until < 0 ? 1000000 : until - f4_now_ns(); if (ns <= 0) late = 1; else f4_sleep_on(&w.word, 0, ns < 1000000 ? ns : 1000000); } }   // looks for finished files every ms
        else while (!LOAD(&w.word) && !late) { int64_t ns = until < 0 ? -1 : until - f4_now_ns(); if (until >= 0 && ns <= 0) late = 1; else f4_sleep_on(&w.word, 0, ns); }
        f4_big_lock();                                                    // also when woken: the one that woke us is through with w then
        if (w.word) { f4_big_unlock(); return w.result; }
        unlink_nodes(&w); f4_big_unlock(); if (late) return LATE;
    }
}
static uint32_t wait_handles(int n, void *const *h, int all, uint32_t ms, int alert)
{
    if (n < 1 || n > 64) { f4_set_error(87); return FAILED; }
    f4_obj *o[n]; int foreign = 0;
    for (int i = 0; i < n; i++) { o[i] = f4_obj_of(f4_real_handle(h[i]), 0); if (!o[i]) return FAILED; if (o[i]->kind < F4_THREAD || o[i]->kind > F4_SEMAPHORE) { foreign = 1; if (!o[i]->wait) { f4_log("waiting for a handle of kind %u, which cannot be waited for\n", o[i]->kind); f4_set_error(6); return FAILED; } } }
    for (int i = 0; i < n; i++) f4_obj_ref(o[i]);                         // may be closed meanwhile
    uint32_t r = foreign ? foreign_wait(o, n, all, ms, alert) : wait_kobj((f4_kobj **)o, n, all, ms == F4_FOREVER ? -1 : f4_now_ns() + ms * 1000000ll, alert);
    for (int i = 0; i < n; i++) f4_obj_unref(o[i]);
    return r;
}
static int foreign_wait(f4_obj **o, int n, int all, uint32_t ms, int alert)   // objects of another file (f4_obj.wait) among them: asks one after the other, every ms
{
    if (n == 1 && !alert) return o[0]->wait(o[0], ms);
    int64_t until = f4_now_ns() + ms * 1000000ll; uint64_t done = 0;
    for (;;) {
        for (int i = 0; i < n; i++) if (!(done >> i & 1)) { int r = o[i]->wait(o[i], 0); if (r != LATE) { if (!all) return r ? r : i; done |= 1ull << i; } }
        if (all && done == (n == 64 ? ~0ull : (1ull << n) - 1)) return 0;
        if (alert && f4_run_apcs()) return IO_DONE;
        if (ms != F4_FOREVER && f4_now_ns() >= until) return LATE; f4_pause(1000000);
    }
}
static int kobj_wait(f4_obj *o, uint32_t ms) { f4_kobj *k = (f4_kobj *)o; return wait_kobj(&k, 1, 0, ms == F4_FOREVER ? -1 : f4_now_ns() + ms * 1000000ll, 0); }
void f4_kobj_init(f4_kobj *k, uint32_t kind, void (*end)(f4_obj *)) { f4_obj_init(&k->o, kind, end); k->o.wait = kobj_wait; }

API uint32_t w_WaitForSingleObjectEx(void *h, uint32_t ms, int alert) { return wait_handles(1, &h, 0, ms, alert); }
API uint32_t w_WaitForSingleObject(void *h, uint32_t ms) { return wait_handles(1, &h, 0, ms, 0); }
API uint32_t w_WaitForMultipleObjects(uint32_t n, void *const *h, int all, uint32_t ms) { return wait_handles(n, h, all, ms, 0); }

// names: only this process knows them
static f4_kobj *named;
void f4_kobj_done(f4_kobj *k) { if (k->name) { if (k->name_prev) k->name_prev->name_next = k->name_next; else named = k->name_next; if (k->name_next) k->name_next->name_prev = k->name_prev; free(k->name); k->name = NULL; } }
static void end_object(f4_obj *o)   // the last handle is closed
{
    f4_kobj *k = (f4_kobj *)o; f4_big_lock();
    if (k->owner) { if (k->own_prev) k->own_prev->own_next = k->own_next; else k->owner->owned = k->own_next; if (k->own_next) k->own_next->own_prev = k->own_prev; }
    f4_big_unlock(); free(k);
}
// CloseHandle must not free a named object while CreateEvent is finding it: the name goes under the big lock when the count reaches 0, and finding one with count 0 is no find
static f4_kobj *find_name(uint32_t kind, const char *name)
{
    for (f4_kobj *k = named; k; k = k->name_next) if (!strcmp(k->name, name)) { if (k->o.kind != kind) { f4_set_error(6); return NULL; }
        int32_t r = LOAD(&k->o.refs); while (r > 0) if (__atomic_compare_exchange_n(&k->o.refs, &r, r + 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return k; }
    f4_set_error(2); return NULL;
}
static void end_named(f4_obj *o) { f4_big_lock(); f4_kobj_done((f4_kobj *)o); f4_big_unlock(); end_object(o); }
static void *create(uint32_t kind, int32_t count, int32_t max, int manual, const char *name, int own)
{
    f4_kobj *k = calloc(1, sizeof *k); if (!k) { f4_set_error(8); return NULL; }
    f4_kobj_init(k, kind, name && *name ? end_named : end_object); k->count = count; k->max = max; k->manual = manual; f4_thread *me = own ? f4_self() : NULL;
    f4_big_lock();
    if (name && *name) {
        f4_kobj *old = find_name(kind, name); if (old || w_GetLastError() == 6) { f4_big_unlock(); free(k); if (old) f4_set_error(183); return old; }
        k->name = strdup(name); if (named) named->name_prev = k; k->name_next = named; named = k;
    }
    if (own) have(k, me);
    f4_big_unlock(); f4_set_error(0); return k;
}
static void *open_(uint32_t kind, const char *name) { if (!name) { f4_set_error(87); return NULL; } f4_big_lock(); f4_kobj *k = find_name(kind, name); f4_big_unlock(); return k; }
API void *w_CreateEventA(void *sec, int manual, int set, const char *name) { return create(F4_EVENT, set != 0, 1, manual != 0, name, 0); }
API void *w_OpenEventA(uint32_t access, int inherit, const char *name) { return open_(F4_EVENT, name); }
API void *w_CreateMutexA(void *sec, int own, const char *name) { return create(F4_MUTEX, 0, 0, 0, name, own); }
API void *w_OpenMutexA(uint32_t access, int inherit, const char *name) { return open_(F4_MUTEX, name); }
static void *new_semaphore(int32_t count, int32_t max, const char *name) { if (max <= 0 || count < 0 || count > max) { f4_set_error(87); return NULL; } return create(F4_SEMAPHORE, count, max, 0, name, 0); }
API void *w_CreateSemaphoreA(void *sec, int32_t count, int32_t max, const char *name) { return new_semaphore(count, max, name); }
API void *w_CreateSemaphoreW(void *sec, int32_t count, int32_t max, const uint16_t *name) { char b[260]; int i = 0; if (name) for (; i < 259 && name[i]; i++) b[i] = (char)name[i]; b[i] = 0; return new_semaphore(count, max, name ? b : NULL); }
API int w_SetEvent(void *h) { f4_kobj *k = (f4_kobj *)f4_obj_of(h, F4_EVENT); if (!k) return 0; f4_big_lock(); k->count = 1; f4_signal(k); f4_big_unlock(); return 1; }
API int w_ResetEvent(void *h) { f4_kobj *k = (f4_kobj *)f4_obj_of(h, F4_EVENT); if (!k) return 0; f4_big_lock(); k->count = 0; f4_big_unlock(); return 1; }
API int w_ReleaseSemaphore(void *h, int32_t n, int32_t *was)
{
    f4_kobj *k = (f4_kobj *)f4_obj_of(h, F4_SEMAPHORE); if (!k) return 0; if (n <= 0) { f4_set_error(87); return 0; }
    f4_big_lock(); if (n > k->max - k->count) { f4_big_unlock(); f4_set_error(298); return 0; } if (was) *was = k->count; k->count += n; f4_signal(k); f4_big_unlock(); return 1;
}
static void let_go(f4_kobj *k) { f4_thread *t = k->owner; if (k->own_prev) k->own_prev->own_next = k->own_next; else t->owned = k->own_next; if (k->own_next) k->own_next->own_prev = k->own_prev; k->owner = NULL; k->count = 0; k->own_next = k->own_prev = NULL; f4_signal(k); }
API int w_ReleaseMutex(void *h)
{
    f4_kobj *k = (f4_kobj *)f4_obj_of(h, F4_MUTEX); if (!k) return 0; f4_thread *t = f4_self();
    f4_big_lock(); if (k->owner != t) { f4_big_unlock(); f4_set_error(288); return 0; } if (!--k->count) let_go(k); f4_big_unlock(); return 1;
}
void f4_leave_mutexes(f4_thread *t) { while (t->owned) { f4_kobj *k = t->owned; k->left = 1; let_go(k); } }

// Microsoft's C++ library: its own locks, by number (0 locale, 1 memory, 2 streams, 3 debug), and what else it asks for
static section lockit[8];
// ??0_Lockit@std@@QEAA@H@Z is w_lockit_ctor
API int *w_lockit_ctor(int *self, int n) { *self = n; w_EnterCriticalSection(&lockit[n & 7]); return self; }
// ??1_Lockit@std@@QEAA@XZ is w_lockit_dtor
API void w_lockit_dtor(int *self) { w_LeaveCriticalSection(&lockit[*self & 7]); }
