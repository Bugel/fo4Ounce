// The system functions the game imports, w_<name>. The same code serves the ARM build and the PC program that runs the original (its calls follow
// Microsoft's convention there). On Windows long is 4 bytes and wchar_t 2.
#pragma once
#include "f4_port.h"
#ifdef __x86_64__
#define API __attribute__((ms_abi))
#else
#define API
#endif
typedef struct { uint32_t rva; void *fn; } f4_import;
extern const f4_import f4_imports[]; extern const uint32_t f4_import_count;   // the ones that are written; gen/imports.c
// Handles (f4_handle.c). An object of any kind starts with this; the last reference calls end, which frees it.
#define F4_OBJ 0x4a4f3446u
#define F4_INVALID ((void *)(intptr_t)-1)
typedef struct f4_obj { uint32_t magic, kind; volatile int32_t refs; uint32_t spare; void (*end)(struct f4_obj *); int (*wait)(struct f4_obj *, uint32_t ms); } f4_obj;   // wait: 0 signalled, 0x102 timeout
enum { F4_THREAD = 1, F4_EVENT, F4_MUTEX, F4_SEMAPHORE, F4_FILE, F4_FIND, F4_OTHER = 100 };
void f4_obj_init(f4_obj *o, uint32_t kind, void (*end)(f4_obj *)); f4_obj *f4_obj_of(void *h, uint32_t kind); void f4_obj_ref(f4_obj *o); void f4_obj_unref(f4_obj *o);
void f4_set_error(uint32_t win32_error);   // of the calling thread
int f4_same_type(const char *a, const char *b);   // two class descriptions (f4_crt.c)
// Written after a w_ function that calls back into the game: a C++ exception (f4_eh.c) can then pass through it, and what the C function holds at that
// moment stays as it is. At most 8 arguments, no floats. The game's import becomes g_<name>, which calls w_<name>.
#ifdef __aarch64__
#define GUARDED(n) __asm__(".text\n.balign 4\n.globl g_" #n "\n.type g_" #n ", %function\ng_" #n ": adrp x17, w_" #n "\n add x17, x17, :lo12:w_" #n "\n b f4_guard\n");
#else
#define GUARDED(n) __asm__(".globl g_" #n "\n.set g_" #n ", w_" #n);
#endif
