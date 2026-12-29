// Windows handles: every kind of object (thread, event, file, ...) begins with an f4_obj, and a HANDLE is its address.
#include "f4_win.h"
#include <stdlib.h>
static __thread uint32_t last_error;
void f4_set_error(uint32_t e) { last_error = e; }
API uint32_t w_GetLastError(void) { return last_error; }
API void w_SetLastError(uint32_t e) { last_error = e; }
void f4_obj_init(f4_obj *o, uint32_t kind, void (*end)(f4_obj *)) { o->magic = F4_OBJ; o->kind = kind; o->refs = 1; o->end = end; o->wait = 0; }
f4_obj *f4_obj_of(void *h, uint32_t kind)   // NULL (and error 6) when it is no handle, or one of another kind; kind 0: any
{
    f4_obj *o = h; if (!h || h == F4_INVALID || (uintptr_t)h < 65536 || (uintptr_t)h & 7 || o->magic != F4_OBJ || (kind && o->kind != kind)) { last_error = 6; return NULL; }
    return o;
}
void f4_obj_ref(f4_obj *o) { __atomic_add_fetch(&o->refs, 1, __ATOMIC_SEQ_CST); }
void f4_obj_unref(f4_obj *o) { if (!__atomic_sub_fetch(&o->refs, 1, __ATOMIC_SEQ_CST)) { o->magic = 0; if (o->end) o->end(o); else free(o); } }
API int w_CloseHandle(void *h) { f4_obj *o = f4_obj_of(h, 0); if (!o) return 0; f4_obj_unref(o); return 1; }
