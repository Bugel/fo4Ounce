// What the game's code needs from its surroundings: the entries of functions that are not there yet, and the thread variables.
#include "f4_port.h"
#include <stdlib.h>
#include <string.h>
__attribute__((weak)) void f4_stop(void) { abort(); }   // the Switch app has its own: during a test it goes on with the next one
__asm__(".text\n.balign 4\n.globl f4_missing_entry\nf4_missing_entry: mov w0, w16\n mov x1, x30\n b f4_missing_c\n"
        ".globl f4_missing_import\nf4_missing_import: mov x0, x16\n mov x1, x30\n b f4_import_c\n");
int f4_go_on;   // 1 while f4_stop may return, and the missing function gives 0 (for the PC harness)
uint64_t f4_missing_c(uint32_t rva, void *from) { f4_log("not built for ARM yet: function %#llx, called from %p\n", F4_BASE + (unsigned long long)rva, from); f4_go_on = 1; f4_stop(); f4_go_on = 0; return 0; }
uint64_t f4_import_c(const char *name, void *from) { f4_log("not written yet: %s, called from %p\n", name, from); f4_go_on = 1; f4_stop(); f4_go_on = 0; return 0; }
void f4_missing_code(void) { f4_log("called a function of the game that is not built for ARM yet (from %p)\n", __builtin_return_address(0)); f4_stop(); }
// A thread variable is named by its place in the game's .tls section; every thread gets its own copy of that section, made on first use.
#define TLS_AT 0x6a8c000u
#define TLS_SIZE 0x4000u
static __thread unsigned char *tls;
// One that a file of f4_decomp defines for itself (static uint32_t uiDelimiters[8]) is not in that section: p is then clang's own record of it (size, alignment,
// a word for the runtime, start value or NULL), and each thread gets a piece of memory for it.
typedef struct own { struct own *next; void *of; void *unused; char at[] __attribute__((aligned(64))); } own; static __thread own *owns;
static void *own_tls(uint64_t *p) { for (own *o = owns; o; o = o->next) if (o->of == p) return o->at; own *o = aligned_alloc(64, (sizeof *o + p[0] + 63) & ~63ull); if (!o) f4_stop(); o->of = p; if (p[3]) memcpy(o->at, (void *)p[3], p[0]); else memset(o->at, 0, p[0]); o->next = owns; return (owns = o)->at; }
void *__emutls_get_address(void *p)
{
    if ((size_t)((unsigned char *)p - (f4_image + TLS_AT)) >= TLS_SIZE) return own_tls(p);
    if (!tls) { tls = aligned_alloc(64, TLS_SIZE); if (!tls) f4_stop(); memcpy(tls, f4_image + TLS_AT, TLS_SIZE); }
    return tls + ((unsigned char *)p - (f4_image + TLS_AT));
}
void f4_tls_done(void) { free(tls); tls = NULL; for (own *o = owns, *n; o; o = n) { n = o->next; free(o); } owns = NULL; }   // the thread ends
