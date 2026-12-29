// Small things the compiled game calls that belong to Visual C++ or that its source leaves open (tools/repair.py, tools/arm.py).
#include "f4_win.h"
// `operator delete' of a class of which the source does not say how it is deleted: only clang's own virtual tables have it, and the game's are used instead.
void f4_unclear_delete(void *p) { f4_log("stop: an object of an unclear class is deleted: %p\n", p); f4_stop(); }
// The start-up code of the C library asks the thread block for the bottom of the stack, as a number that is another one for every thread.
uint64_t __readgsqword(uint32_t at) { static __thread uint64_t block[16]; block[1] = (uint64_t)(uintptr_t)block; if (at == 0x30) return (uint64_t)(uintptr_t)block; return at < sizeof block ? block[at / 8] : 0; }
