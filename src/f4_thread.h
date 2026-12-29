// Threads and what they wait for (f4_sync.c, f4_thread.c): inside of the Windows layer. Other files need only f4_win.h, or f4_self/f4_queue_apc from here.
#pragma once
#include "f4_win.h"
#include <setjmp.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <pthread.h>
#endif
#define F4_FOREVER 0xffffffffu
#define F4_TLS_SLOTS 1088                                                  // as many as Windows has: 64 and 1024 more
// A word to wait on. f4_sleep_on: 0 woken (or the word was another one already, or no reason at all: always look again), 1 the time is over; ns < 0: no limit
int f4_sleep_on(volatile uint32_t *word, uint32_t while_it_is, int64_t ns); void f4_wake(volatile uint32_t *word, int how_many);
int64_t f4_now_ns(void);                                                   // since the system started
void f4_pause(int64_t ns);                                                 // -1, -2: only let others run (of the same priority; of any)
struct f4_thread;
typedef struct f4_wait_node { struct f4_wait_node *next, *prev; struct f4_waiter *w; int at; } f4_wait_node;
// An object that can be waited for. count: event: is set; semaphore: what is left; mutex: how often it is owned; thread: has ended
typedef struct f4_kobj { f4_obj o; f4_wait_node *first, *last; int32_t count, max; uint8_t manual, left; struct f4_thread *owner; struct f4_kobj *own_next, *own_prev, *name_next, *name_prev; char *name; } f4_kobj;
typedef struct f4_call { struct f4_call *next; void (*fn)(void *, uint64_t, uint64_t); void *a; uint64_t b, c; } f4_call;
typedef struct f4_thread {
    f4_kobj k; uint32_t id, exit_code; int32_t priority; volatile uint32_t suspended, parked; uint64_t affinity; void *start, *arg; uint8_t crt, foreign, dead, started; size_t stack;
    f4_kobj *owned; f4_call *apcs, *apcs_last; volatile uint32_t poke; struct f4_thread *all_next, *all_prev; void *tls[F4_TLS_SLOTS]; jmp_buf end;
#ifdef __SWITCH__
    Thread sys;
#else
    pthread_t sys;
#endif
} f4_thread;
f4_thread *f4_self(void);                                                  // the calling thread; one the game did not start gets its description here
void f4_big_lock(void); void f4_big_unlock(void);                          // guards all f4_kobj and the thread list; never held while waiting
void f4_kobj_init(f4_kobj *k, uint32_t kind, void (*end)(f4_obj *)); void f4_kobj_done(f4_kobj *k);
void f4_signal(f4_kobj *k);                                                // with the big lock: give the object to those who wait for it
void f4_leave_mutexes(f4_thread *t);                                       // with the big lock: the thread ends
void f4_queue_apc(f4_thread *t, void (*fn)(void *, uint64_t, uint64_t), void *a, uint64_t b, uint64_t c);   // runs in t's next alertable wait (ReadFileEx and the like)
void *f4_real_handle(void *h);                                             // GetCurrentThread's (HANDLE)-2 as the real one
void f4_exit_process(int code) __attribute__((noreturn)); void f4_run_atexit(void);
API uint32_t w_GetLastError(void); API void w_SetLastError(uint32_t e); API int w_CloseHandle(void *h);
int f4_run_apcs(void);
void f4_tls_done(void);                                                    // f4_rt.c: frees the calling thread's copy of the game's thread variables
