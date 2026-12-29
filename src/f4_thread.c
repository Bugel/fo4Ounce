// Threads: starting, ending, stopping, their priorities, cores, numbers and own variables.
#ifndef __SWITCH__
#define _GNU_SOURCE
#endif
#include "f4_thread.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef __SWITCH__
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <unistd.h>
#define STOP_SIGNAL (SIGRTMIN + 6)
#endif
typedef API uint32_t (*start_fn)(void *); typedef API void (*start_void)(void *);
#define CPUS 6                                                            // what an app gets of the Switch 2's eight; the PC tests say the same
#define LOAD(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
static f4_thread *all; static uint32_t last_id = 4096; static __thread f4_thread *self;

static void end_thread(f4_obj *o)   // nobody has a handle any more and it is not running
{
    f4_thread *t = (f4_thread *)o; f4_big_lock(); if (t->all_prev) t->all_prev->all_next = t->all_next; else if (all == t) all = t->all_next; if (t->all_next) t->all_next->all_prev = t->all_prev; f4_big_unlock();
#ifdef __SWITCH__
    if (t->started && !t->foreign && !t->dead) { threadWaitForExit(&t->sys); threadClose(&t->sys); }   // libnx frees the stack here; its last steps after our end are waited for
#endif
    if (!t->dead) free(t);                                                // a thread that was terminated may be stopped inside anything: its memory stays
}
static f4_thread *describe(void)
{
    f4_thread *t = calloc(1, sizeof *t); if (!t) { f4_log("no memory for a thread\n"); f4_stop(); }
    f4_kobj_init(&t->k, F4_THREAD, end_thread); t->exit_code = 259; t->affinity = (1u << CPUS) - 1;
    f4_big_lock(); t->id = last_id += 4; t->all_next = all; if (all) all->all_prev = t; all = t; f4_big_unlock(); return t;
}
f4_thread *f4_self(void)
{
    if (self) return self;
    f4_thread *t = describe(); t->foreign = t->started = 1;               // the main thread, or one made by a library; its description stays
#ifndef __SWITCH__
    t->sys = pthread_self();
#endif
    return self = t;
}
void *f4_real_handle(void *h) { return h == (void *)(intptr_t)-2 ? (void *)f4_self() : h; }
static f4_thread *thread_of(void *h) { return (f4_thread *)f4_obj_of(f4_real_handle(h), F4_THREAD); }

#ifdef __SWITCH__
// The system runs the highest priority only (a smaller number is higher), and shares time between equals only at 59. Windows gives everyone a turn, and
// the game has loops that rely on it, so all ordinary threads are equals there and only the two raised kinds come before them.
static int switch_priority(int p) { return p >= 15 ? 44 : p >= 2 ? 57 : p == 1 ? 58 : 59; }
static Handle switch_handle(f4_thread *t) { return t->foreign ? (t == self ? CUR_THREAD_HANDLE : INVALID_HANDLE) : t->sys.handle; }
static void set_cores(f4_thread *t)
{
    static volatile uint32_t next; uint64_t can = 0; svcGetInfo(&can, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0); uint64_t m = t->affinity & can; if (!m) m = can;
    int best; do best = __atomic_fetch_add(&next, 1, __ATOMIC_RELAXED) % 64; while (!(m >> best & 1)); svcSetThreadCoreMask(switch_handle(t), best, (u32)m);   // the system moves it to a free core of the mask by itself
}
#else
static void stopped(int s)   // SuspendThread, inside the thread it is meant for
{
    int e = errno; f4_thread *t = self; if (!t) return;
    __atomic_store_n(&t->parked, 1, __ATOMIC_RELEASE); f4_wake(&t->parked, INT32_MAX);
    uint32_t v; while ((v = LOAD(&t->suspended))) f4_sleep_on(&t->suspended, v, -1);
    __atomic_store_n(&t->parked, 0, __ATOMIC_RELEASE); errno = e;
}
#endif

static void finish(f4_thread *t, uint32_t code)   // in the thread itself
{
    while (t->apcs) { f4_call *a = t->apcs; t->apcs = a->next; free(a); }
    f4_tls_done(); f4_big_lock(); f4_leave_mutexes(t); t->exit_code = code; t->k.count = 1; f4_signal(&t->k); f4_big_unlock();
}
#ifdef __SWITCH__
__attribute__((weak)) void f4_watch(uint32_t id, uint32_t handle, int begins) { }   // switch/source/game.cpp notes where each thread is
#endif
static void run(void *arg)
{
    f4_thread *t = self = arg; uint32_t v;
#ifdef __SWITCH__
    f4_watch(t->id, t->sys.handle, 1);
#endif
    while ((v = LOAD(&t->suspended))) { __atomic_store_n(&t->parked, 1, __ATOMIC_RELEASE); f4_sleep_on(&t->suspended, v, -1); }
    __atomic_store_n(&t->parked, 0, __ATOMIC_RELEASE);
    int by_exit = setjmp(t->end);                                         // ExitThread comes back here: Windows calls no destructors then either
    if (!by_exit) { if (t->crt == 1) { ((start_void)t->start)(t->arg); t->exit_code = 0; } else t->exit_code = ((start_fn)t->start)(t->arg); }
#ifdef __SWITCH__
    f4_watch(t->id, t->sys.handle, 0);
#endif
    int closes = t->crt == 1; finish(t, t->exit_code); self = NULL;
    if (closes) f4_obj_unref(&t->k.o);                                    // _beginthread's handle belongs to the thread
    f4_obj_unref(&t->k.o);
}
#ifndef __SWITCH__
static void *run_linux(void *a) { run(a); return NULL; }
#else
// Here the last reference must not be given up by the thread itself, which cannot wait for its own end: a third one stays with this list until the next thread is made.
static f4_thread *volatile ended;
static void run_switch(void *a) { f4_thread *t = a, *e = LOAD(&ended); run(a); do t->start = e; while (!__atomic_compare_exchange_n(&ended, &e, t, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)); }
#endif

static f4_thread *new_thread(size_t stack, void *start, void *arg, uint32_t flags, uint32_t *id, int crt)
{
    f4_thread *t = describe(); t->start = start; t->arg = arg; t->crt = crt; t->suspended = flags & 4 ? 1 : 0; int bad;
    if (!(flags & 0x10000) && stack < 0x100000) stack = 0x100000;         // without STACK_SIZE_PARAM_IS_A_RESERVATION the exe's own size, 1 MB, is the least
    if (stack < 0x40000) stack = 0x40000; t->stack = stack = (stack + 0xffff) & ~(size_t)0xffff; t->k.o.refs = 2; t->started = 1; if (id) *id = t->id;   // one for the handle, one for the thread that runs
#ifdef __SWITCH__
    t->k.o.refs = 3;                                                      // and one for the collector below
    for (f4_thread *e = __atomic_exchange_n(&ended, NULL, __ATOMIC_ACQ_REL); e;) { f4_thread *n = e->start; f4_obj_unref(&e->k.o); e = n; }
    bad = R_FAILED(threadCreate(&t->sys, run_switch, t, NULL, stack, switch_priority(0), -2));
    if (!bad) { set_cores(t); bad = R_FAILED(threadStart(&t->sys)); if (bad) threadClose(&t->sys); }
#else
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, stack); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); bad = pthread_create(&t->sys, &a, run_linux, t); pthread_attr_destroy(&a);
#endif
    if (bad) { t->started = 0; t->k.o.refs = 1; f4_obj_unref(&t->k.o); f4_log("a thread with %zu KB of stack could not be started\n", stack >> 10); f4_set_error(8); return NULL; }
    return t;
}
API void *w_CreateThread(void *sec, size_t stack, void *start, void *arg, uint32_t flags, uint32_t *id) { return new_thread(stack, start, arg, flags, id, 0); }
API uintptr_t w__beginthreadex(void *sec, uint32_t stack, void *start, void *arg, uint32_t flags, uint32_t *id) { return (uintptr_t)new_thread(stack, start, arg, flags, id, 2); }
API uintptr_t w__beginthread(void *start, uint32_t stack, void *arg) { f4_thread *t = new_thread(stack, start, arg, 0, NULL, 1); return t ? (uintptr_t)t : (uintptr_t)-1; }
API void w_ExitThread(uint32_t code)
{
    f4_thread *t = f4_self(); t->exit_code = code; if (!t->foreign) longjmp(t->end, 1);
    finish(t, code); f4_log("the main thread ended itself; the others go on\n"); for (;;) f4_pause(1000000000);
}
API void w__endthreadex(uint32_t code) { w_ExitThread(code); }
API void w__endthread(void) { w_ExitThread(0); }
API int w_GetExitCodeThread(void *h, uint32_t *code) { f4_thread *t = thread_of(h); if (!t) return 0; *code = t->k.count ? t->exit_code : 259; return 1; }

API uint32_t w_SuspendThread(void *h)
{
    f4_thread *t = thread_of(h); if (!t) return -1; int own = t == f4_self();
    f4_big_lock();                                                        // held while the other one is stopped, so that it is not stopped with this lock in its hands
    if (t->k.count || t->suspended >= 127) { f4_big_unlock(); f4_set_error(5); return -1; }
    uint32_t was = __atomic_fetch_add(&t->suspended, 1, __ATOMIC_ACQ_REL);
    if (!was && !own) {
#ifdef __SWITCH__
        if (!t->foreign) svcSetThreadActivity(switch_handle(t), ThreadActivity_Paused); else f4_log("SuspendThread: a thread the game did not start cannot be stopped\n");
#else
        static int ready; if (!ready) { struct sigaction a = {0}; a.sa_handler = stopped; a.sa_flags = SA_RESTART; sigfillset(&a.sa_mask); sigaction(STOP_SIGNAL, &a, NULL); ready = 1; }
        if (!pthread_kill(t->sys, STOP_SIGNAL)) for (int i = 0; i < 2000 && !LOAD(&t->parked); i++) f4_sleep_on(&t->parked, 0, 1000000);   // it may not have begun yet; then it waits at its start
#endif
    }
    f4_big_unlock(); if (own) { uint32_t v; while ((v = LOAD(&t->suspended))) f4_sleep_on(&t->suspended, v, -1); }
    return was;
}
API uint32_t w_ResumeThread(void *h)
{
    f4_thread *t = thread_of(h); if (!t) return -1;
    f4_big_lock(); uint32_t was = t->suspended; if (was) __atomic_store_n(&t->suspended, was - 1, __ATOMIC_RELEASE); f4_big_unlock();
    if (was == 1) {
#ifdef __SWITCH__
        if (!t->foreign) svcSetThreadActivity(switch_handle(t), ThreadActivity_Runnable);
#endif
        f4_wake(&t->suspended, INT32_MAX);
    }
    return was;
}
// The game ends its sound and timer threads this way. The thread is stopped for good where it is; its stack and what it holds are lost, as on Windows.
API int w_TerminateThread(void *h, uint32_t code)
{
    f4_thread *t = thread_of(h); if (!t) return 0; if (t == f4_self()) w_ExitThread(code);
    if (t->k.count) return 1; w_SuspendThread(t); f4_big_lock();
    if (!t->k.count) { t->dead = 1; __atomic_store_n(&t->suspended, 1u << 30, __ATOMIC_RELEASE); f4_leave_mutexes(t); t->exit_code = code; t->k.count = 1; f4_signal(&t->k); } f4_big_unlock(); return 1;
}

API uint32_t w_GetCurrentThreadId(void) { return f4_self()->id; }
API uint32_t w_GetThreadId(void *h) { f4_thread *t = thread_of(h); return t ? t->id : 0; }
API void *w_GetCurrentThread(void) { return (void *)(intptr_t)-2; }
API int w_SetThreadPriority(void *h, int p)
{
    f4_thread *t = thread_of(h); if (!t) return 0; if (p != -15 && p != 15 && (p < -2 || p > 2)) { f4_set_error(87); return 0; } t->priority = p;
#ifdef __SWITCH__
    svcSetThreadPriority(switch_handle(t), switch_priority(p));
#endif
    return 1;                                                             // Linux gives an ordinary program no say in it; kept for the PC tests only
}
API uint64_t w_SetThreadAffinityMask(void *h, uint64_t mask)
{
    f4_thread *t = thread_of(h); if (!t) return 0; uint64_t cpus = (1u << CPUS) - 1; if (!(mask & cpus)) { f4_set_error(87); return 0; } uint64_t was = t->affinity; t->affinity = mask & cpus;
#ifdef __SWITCH__
    set_cores(t);
#endif
    return was;
}

// a thread's own variables
static volatile uint8_t tls_used[F4_TLS_SLOTS];
API uint32_t w_TlsAlloc(void)
{
    for (uint32_t i = 0; i < F4_TLS_SLOTS; i++) { uint8_t no = 0; if (!tls_used[i] && __atomic_compare_exchange_n(&tls_used[i], &no, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { f4_self()->tls[i] = NULL; return i; } }
    f4_set_error(259); return 0xffffffffu;
}
API int w_TlsFree(uint32_t i) { if (i >= F4_TLS_SLOTS || !tls_used[i]) { f4_set_error(87); return 0; } f4_self(); f4_big_lock(); for (f4_thread *t = all; t; t = t->all_next) t->tls[i] = NULL; f4_big_unlock(); __atomic_store_n(&tls_used[i], 0, __ATOMIC_RELEASE); return 1; }
API void *w_TlsGetValue(uint32_t i) { if (i >= F4_TLS_SLOTS) { f4_set_error(87); return NULL; } f4_set_error(0); return f4_self()->tls[i]; }
API int w_TlsSetValue(uint32_t i, void *v) { if (i >= F4_TLS_SLOTS) { f4_set_error(87); return 0; } f4_self()->tls[i] = v; return 1; }

// calls that wait for their thread's next alertable wait
void f4_queue_apc(f4_thread *t, void (*fn)(void *, uint64_t, uint64_t), void *a, uint64_t b, uint64_t c)
{
    f4_call *x = malloc(sizeof *x); if (!x) f4_stop(); *x = (f4_call){NULL, fn, a, b, c}; f4_self();
    f4_big_lock(); if (t->apcs) t->apcs_last->next = x; else t->apcs = x; t->apcs_last = x; __atomic_add_fetch(&t->poke, 1, __ATOMIC_RELEASE); f4_big_unlock(); f4_wake(&t->poke, INT32_MAX);
}
__attribute__((weak)) int f4_apc_run(void);                               // f4_file.c has its own: reads that are done (ReadFileEx)
int f4_run_apcs(void)
{
    f4_thread *t = f4_self(); int n = f4_apc_run ? f4_apc_run() : 0;
    for (;; n++) { f4_big_lock(); f4_call *x = t->apcs; if (x) t->apcs = x->next; f4_big_unlock(); if (!x) return n; x->fn(x->a, x->b, x->c); free(x); }
}

API uint32_t w_SleepEx(uint32_t ms, int alert)
{
    f4_thread *t = f4_self(); if (alert && f4_run_apcs()) return 0xc0; if (!ms) { f4_pause(-1); return 0; }
    if (!alert) { if (ms == F4_FOREVER) for (;;) f4_pause(1000000000); f4_pause(ms * 1000000ll); return 0; }
    int64_t until = f4_now_ns() + ms * 1000000ll;
    for (;;) { uint32_t p = LOAD(&t->poke); if (f4_run_apcs()) return 0xc0; int64_t left = ms == F4_FOREVER ? -1 : until - f4_now_ns(); if (ms != F4_FOREVER && left <= 0) return 0; f4_sleep_on(&t->poke, p, left); }
}
API void w_Sleep(uint32_t ms) { w_SleepEx(ms, 0); }
API int w_SwitchToThread(void) { f4_pause(-2); return 1; }
// ?wait@Concurrency@@YAXI@Z is w_concurrency_wait
API void w_concurrency_wait(uint32_t ms) { w_SleepEx(ms, 0); }
// ?_Id@_CurrentScheduler@details@Concurrency@@SAIXZ is w_scheduler_id
API uint32_t w_scheduler_id(void) { return 0xffffffffu; }
