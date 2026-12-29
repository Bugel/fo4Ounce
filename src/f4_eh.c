// C++ exceptions of the game's ARM code (throw, catch, destructors on the way), __try/__finally/__except for exceptions that are thrown, and
// setjmp/longjmp. It needs neither the system's unwinder nor signals, so it is the same on Linux and on the Switch.
//
// tools/build.py brings along what clang writes for Windows: f4_pdata lists the functions in the order of their code, each with its unwind codes
// (where the caller's registers are) and, for a function with something to do, its C++ tables. Offsets in them count from the field itself; the ones
// in the exe's own data (class names, throw descriptions) from the start of the image, and code there is the exe's: at() tells them apart.
//
// A throw goes up the stack twice: first to find who catches it, without changing anything, then to run the destructors on the way. The throw's own
// part of the stack stays until the catch block has ended (the thrown object lives there), as on Windows. Nobody catches it: a report, and f4_stop.
//
// C code (ours, the C library's) between the throw and the catch: nothing can be known about such a frame, unless the function that the game called
// was marked GUARDED (f4_win.h). Then f4_guard keeps the game's registers of that moment, the frames of the C code are left out as longjmp would do
// it, and what they hold (memory, locks) stays as it is. Marked: qsort and bsearch. Any other: the throw ends the game, with the place in the log.
// A thread's first function is the end of the search too. What the C++ library throws itself (src/msvcp) is the game's kind of code: nothing to do for it.
#include "f4_win.h"
#include <stdlib.h>
#include <string.h>
#ifdef __aarch64__
extern void f4_missing_code(void);
typedef struct { uint64_t x[12], sp, pc, d[8]; } regs;                      // x19-x30; the assembly below knows this layout
#define FP 10
#define LR 11
typedef struct guard { struct guard *prev; uint64_t spare; regs c; } guard;
typedef struct { uint32_t attr, unwind, forward, types; } throw_info;
typedef struct { uint32_t prop, type; int32_t mdisp, pdisp, vdisp; uint32_t size, copy; } catchable;
typedef struct { uint32_t magic, states, unwind, tries, try_map, ips, ip_map; } func_info;
typedef struct { int32_t to; uint32_t action; } unwind_step;
typedef struct { int32_t low, high, catch_high, handlers; uint32_t map; } try_block;
typedef struct { uint32_t adj, type, slot, code, frame; } handler;
typedef struct { uint32_t begin, end, filter, target; } scope;
// A call of a catch block (tb is set) or of a destructor and the like; the unwinder finds it by f4_funclet_ret.
typedef struct { uint64_t top, saved, locals; } places;                     // of a function's frame: see place()
typedef struct call { struct call *prev; void *obj; const throw_info *ti; const try_block *tb; regs c; int state; places at; } call;
typedef struct { regs c, up; int state, kind; const call *in; const uint32_t *codes; const char *entry, *data; places at; } frame;   // c: at a call in this function; up: its caller
#define UNKNOWN (-2)
static __thread guard *guards; static __thread call *calls; static __thread int thrown;

extern const uint32_t pd0[] __asm__("__start_f4_pdata") __attribute__((weak)), pd1[] __asm__("__stop_f4_pdata") __attribute__((weak));
extern char f4_funclet_ret[]; uint64_t f4_funclet(call *, const void *fn, const regs *, const void *a, uint64_t b, uint64_t c);
__attribute__((noreturn)) void f4_resume(const regs *, uint64_t x0);
#define SAVE(r, o) "stp x19, x20, [" r ", #" #o "]\n stp x21, x22, [" r ", #" #o "+16]\n stp x23, x24, [" r ", #" #o "+32]\n stp x25, x26, [" r ", #" #o "+48]\n stp x27, x28, [" r ", #" #o "+64]\n stp x29, x30, [" r ", #" #o "+80]\n" \
    " stp d8, d9, [" r ", #" #o "+112]\n stp d10, d11, [" r ", #" #o "+128]\n stp d12, d13, [" r ", #" #o "+144]\n stp d14, d15, [" r ", #" #o "+160]\n"
#define LOAD(r, o) "ldp x19, x20, [" r ", #" #o "]\n ldp x21, x22, [" r ", #" #o "+16]\n ldp x23, x24, [" r ", #" #o "+32]\n ldp x25, x26, [" r ", #" #o "+48]\n ldp x27, x28, [" r ", #" #o "+64]\n ldp x29, x30, [" r ", #" #o "+80]\n" \
    " ldp d8, d9, [" r ", #" #o "+112]\n ldp d10, d11, [" r ", #" #o "+128]\n ldp d12, d13, [" r ", #" #o "+144]\n ldp d14, d15, [" r ", #" #o "+160]\n"
#define FN(n) ".balign 4\n.globl " #n "\n.type " #n ", %function\n" #n ":\n"
__asm__(".text\n"
    FN(_CxxThrowException) FN(w__CxxThrowException) " mov x9, sp\n sub sp, sp, #176\n " SAVE("sp", 0) " stp x9, x30, [sp, #96]\n mov x2, sp\n bl f4_throw\n brk #1\n"
    FN(f4_funclet) " sub sp, sp, #192\n str x0, [sp]\n " SAVE("sp", 16) " mov x16, x1\n mov x17, x2\n mov x0, x3\n mov x1, x4\n mov x2, x5\n " LOAD("x17", 0) " blr x16\n"
    "f4_funclet_ret: " LOAD("sp", 16) " add sp, sp, #192\n ret\n"
    FN(f4_resume) " mov x16, x0\n mov x0, x1\n " LOAD("x16", 0) " ldp x9, x17, [x16, #96]\n mov sp, x9\n br x17\n"
    // f4_guard: x17 is the C function; at most 8 whole-number arguments
    FN(f4_guard) " mov x9, sp\n sub sp, sp, #272\n " SAVE("sp", 16) " stp x9, x30, [sp, #112]\n stp x0, x1, [sp, #192]\n stp x2, x3, [sp, #208]\n stp x4, x5, [sp, #224]\n stp x6, x7, [sp, #240]\n str x17, [sp, #256]\n"
    " mov x0, sp\n bl f4_guard_in\n ldp x0, x1, [sp, #192]\n ldp x2, x3, [sp, #208]\n ldp x4, x5, [sp, #224]\n ldp x6, x7, [sp, #240]\n ldr x17, [sp, #256]\n blr x17\n"
    " str x0, [sp, #192]\n mov x0, sp\n bl f4_guard_out\n ldr x0, [sp, #192]\n ldp x29, x30, [sp, #96]\n add sp, sp, #272\n ret\n"
    // clang calls _setjmpex(buffer, frame); the buffer is Microsoft's, 256 bytes
    FN(_setjmpex) FN(w__setjmp) SAVE("x0", 16) " mov x9, sp\n stp x9, x30, [x0, #112]\n mov x0, #0\n ret\n");
void f4_guard_in(guard *g) { g->prev = guards; guards = g; }
void f4_guard_out(guard *g) { guards = g->prev; }
static void left(uint64_t sp) { while (guards && (uint64_t)guards < sp) guards = guards->prev; while (calls && (uint64_t)calls < sp) calls = calls->prev; }   // the stack below sp is given up
API int w__setjmp(void *buf);
API void w_longjmp(void *buf, int v) { const regs *c = (const regs *)((char *)buf + 16); left(c->sp); f4_resume(c, v ? v : 1); }   // no destructors run

static const void *at(const uint32_t *f)
{
    int32_t v = (int32_t)*f; if (!v) return NULL;
    if ((uint64_t)f - (uint64_t)f4_image >= F4_SIZE) return (const char *)f + v;
    const void *p = f4_native(F4_BASE + (uint32_t)v); return p ? p : (uint32_t)v < 0x2c0bf8f ? (const void *)f4_missing_code : f4_image + (uint32_t)v;
}
// The table is in order when the linker kept the order of the objects, as it does; otherwise it is sorted here, once.
static const uint32_t *sorted; static uint32_t count;
static uint64_t begin(uint32_t i) { const uint32_t *e = pd0 + 2 * (sorted ? sorted[i] : i); return (uint64_t)e + (int64_t)(int32_t)*e; }
static uint64_t begin_of(uint32_t i) { return (uint64_t)(pd0 + 2 * i) + (int64_t)(int32_t)pd0[2 * i]; }
static int by_begin(const void *a, const void *b) { uint32_t i = *(const uint32_t *)a, j = *(const uint32_t *)b; uint64_t x = begin_of(i), y = begin_of(j); return x < y ? -1 : x > y ? 1 : !!pd0[2 * i + 1] - !!pd0[2 * j + 1]; }   // the end of one object comes before the first function of the next
static void table(void)
{
    uint32_t n = pd0 ? (uint32_t)(pd1 - pd0) / 2 : 0, i = 1; if (__atomic_load_n(&count, __ATOMIC_ACQUIRE) || !n) return;
    while (i < n && begin_of(i - 1) <= begin_of(i)) i++;
    if (i < n) { uint32_t *s = malloc(4 * (size_t)n); if (!s) f4_stop(); for (i = 0; i < n; i++) s[i] = i; qsort(s, n, 4, by_begin); __atomic_store_n(&sorted, s, __ATOMIC_RELEASE); }
    __atomic_store_n(&count, n, __ATOMIC_RELEASE);
}
static const uint32_t *find(uint64_t a)   // the entry of the function that the address is in, or NULL
{
    uint32_t lo = 0, hi = count; while (lo < hi) { uint32_t m = (lo + hi) / 2; if (begin(m) <= a) lo = m + 1; else hi = m; }
    if (!lo) return NULL; const uint32_t *e = pd0 + 2 * (sorted ? sorted[lo - 1] : lo - 1); return e[1] ? e : NULL;
}

static uint64_t rd(uint64_t p) { return *(const uint64_t *)p; }
#define X(n) (*((n) < 12 ? &c->x[n] : &none))    // n counts from x19, or from d8
#define D(n) (*((n) < 8 ? &c->d[n] : &none))
// Undo the start of a function whose call is under way: the packed form (AArch64 exception handling, "packed unwind data") ...
static void undo_packed(regs *c, uint32_t w)
{
    uint64_t none; unsigned f = w >> 13 & 7, i = w >> 16 & 15, h = w >> 20 & 1, cr = w >> 21 & 3, size = (w >> 23) * 16, in = 8 * i + (cr == 1 ? 8 : 0), save = (in + (f ? 8 * f + 8 : 0) + 64 * h + 15) & ~15u;
    if (cr > 1) { c->sp = c->x[FP]; c->x[LR] = rd(c->sp + 8); c->x[FP] = rd(c->sp); }
    c->sp += size - save; for (unsigned k = 0; k < i; k++) X(k) = rd(c->sp + 8 * k);
    if (cr == 1) c->x[LR] = rd(c->sp + 8 * i);
    if (f) for (unsigned k = 0; k <= f; k++) D(k) = rd(c->sp + in + 8 * k);
    c->sp += save;
}
// ... and the codes. *mark is the stack pointer at the moment the frame pointer was set.
static void undo(regs *c, const uint8_t *p, uint64_t *mark)
{
    uint64_t none; int next = 0;
    for (;;) {
        unsigned a = *p++, b = a >= 0xc0 && (a < 0xe0 || a == 0xe2) ? *p++ : 0, z = b & 63, r = (a & 3) << 2 | b >> 6, up = 0, n = 2, odd = 0; uint64_t s = c->sp;
        if (a < 0x20) { c->sp += a * 16; continue; }
        if (a < 0x40) { for (int k = 0; k < 2 + 2 * next; k++) X(k) = rd(s + 8 * k); next = 0; c->sp += (a & 31) * 8; continue; }
        if (a < 0xc0) { z = a & 63; if (a >= 0x80) c->sp += (z + 1) * 8, z = 0; c->x[FP] = rd(s + z * 8); c->x[LR] = rd(s + z * 8 + 8); continue; }
        if (a < 0xc8) { c->sp += ((a & 7) << 8 | b) * 16; continue; }
        if (a < 0xe0) {
            if (a >= 0xd4 && a < 0xd6) { r = (a & 1) << 3 | b >> 5; z = b & 31; up = 1; n = 1; }                          // save_reg_x
            else if (a == 0xde) { r = b >> 5; z = b & 31; up = 1; n = 1; odd = 1; }                                       // save_freg_x
            else if (a == 0xdf) { c->sp += b * 16; continue; }                                                           // alloc_z
            else if (a >= 0xd6 && a < 0xd8) { r = (a & 1) << 2 | b >> 6; X(2 * r) = rd(s + z * 8); c->x[LR] = rd(s + z * 8 + 8); continue; }
            else if (a >= 0xd8) { odd = 1; r = (a & 1) << 2 | b >> 6; up = a >= 0xda && a < 0xdc; n = a < 0xdc ? 2 : 1; }
            else { up = a >= 0xcc && a < 0xd0; n = a < 0xd0 ? 2 : 1; }
            if (up) c->sp += (z + 1) * 8, z = 0;
            for (unsigned k = 0; k < n + 2 * (n == 2 ? next : 0); k++) if (odd) D(r + k) = rd(s + (z + k) * 8); else X(r + k) = rd(s + (z + k) * 8);
            if (n == 2) next = 0;
            continue;
        }
        switch (a) {
        case 0xe0: c->sp += (uint64_t)(p[0] << 16 | p[1] << 8 | p[2]) * 16; p += 3; break;
        case 0xe1: c->sp = *mark = c->x[FP]; break;
        case 0xe2: c->sp = *mark = c->x[FP] - b * 8; break;
        case 0xe3: case 0xfc: break;                 // nothing; the return address is not signed here
        case 0xe4: case 0xe5: return;
        case 0xe6: next++; break;                    // the pair after the next one is saved behind it
        default: f4_log("exception: unwind code %#x is not known\n", a); f4_stop();
        }
    }
}
// Fill in the frame that f->c is in. 0: not one of the game's functions.
static int look(frame *f)
{
    const uint32_t *e = find(f->c.pc - 4); if (!e) return 0;
    uint64_t mark = 0; f->entry = at(e); f->codes = NULL; f->kind = 0; f->up = f->c; f->in = NULL;
    if (e[1] & 3) undo_packed(&f->up, e[1]);
    else {
        const uint32_t *h = f->codes = at(e + 1); uint32_t w = *h++, n = w >> 22 & 31, c = w >> 27; if (!n && !c) { n = *h & 0xffff; c = *h++ >> 16 & 255; }
        if (!(w >> 21 & 1)) h += n;
        undo(&f->up, (const uint8_t *)h, &mark); if (w >> 20 & 1) { f->kind = h[c]; f->data = (const char *)(h + c + 1); }
    }
    f->up.pc = f->up.x[LR]; f->at = (places){f->up.sp, mark, f->up.sp};
    if (f->up.pc == (uint64_t)f4_funclet_ret) { f->in = *(const call **)f->up.sp; if (f->in->tb) f->at = f->in->at; return 1; }
    // locals that are aligned to more than 16: sub x9, sp, #size; and sp, x9, #mask, or for a big frame mov x15, #n / 16; sub sp, sp, x15, lsl #4; add x15, sp, #slack; and sp, x15, #mask
    if (f->kind == 1 && mark) {
        const uint32_t *i = (const uint32_t *)f->entry; uint64_t big = 0, size = 0;
        for (int k = 0; k < 40; k++) {
            uint32_t w = i[k], n = w >> 5 & 0xffff, m = w >> 10 & 0xfff;
            if ((w & 0xffe0001f) == 0xd280000f || (w & 0xffe0001f) == 0x5280000f) big = n; else if ((w & 0xffe0001f) == 0xf2a0000f || (w & 0xffe0001f) == 0x72a0000f) big |= (uint64_t)n << 16;
            else if ((w & 0xff8003ff) == 0xd10003e9) size = (uint64_t)m << (w >> 22 & 1 ? 12 : 0); else if (w == 0xcb2f73e9 || w == 0xcb2f73ff) size = big * 16; else if ((w & 0xffc003ff) == 0x910003ef) size -= m;
            else if ((w & 0xffc003ff) == 0x9240013f || (w & 0xffc003ff) == 0x924001ff) { if (size) f->at.locals = ((mark - size) & ~0ull << (64 - (w >> 16 & 63))) + size + (f->up.sp - mark); break; }
        }
    }
    return 1;
}
static int land(frame *f)   // look, and in C code go on from where the game called the guarded function
{
    if (look(f)) return 1;
    guard *g = guards; while (g && (uint64_t)g < f->c.sp) g = g->prev;
    if (!g) return 0; f->c = g->c; return look(f);
}
// On to the caller. Out of a catch block that is its function; the frames of the throw it handles are skipped. 0: the end, or C code that is not guarded.
static int next(frame *f)
{
    if (f->in) { if (!f->in->tb) return 0; f->c = f->in->c; f->state = f->in->state; return look(f); }
    f->c = f->up; f->state = UNKNOWN; return land(f);
}
static int state_of(const frame *f, const func_info *i)
{
    if (f->state != UNKNOWN) return f->state;
    const uint32_t *m = at(&i->ip_map); int s = -1; for (uint32_t k = 0; k < i->ips && (uint64_t)at(m + 2 * k) <= f->c.pc - 4; k++) s = (int)m[2 * k + 1];
    return s;
}
// Call something of the game; what it throws may not leave it (terminate).
static uint64_t run(const frame *f, const void *fn, const void *a, uint64_t b, uint64_t c) { call r = {calls}; calls = &r; uint64_t v = f4_funclet(&r, fn, &f->c, a, b, c); calls = r.prev; return v; }

static const void *base_of(const void *o, const catchable *t) { const char *p = (const char *)o + t->mdisp; if (t->pdisp >= 0) { p += t->pdisp; p += *(const int32_t *)(*(const char *const *)((const char *)o + t->pdisp) + t->vdisp); } return p; }
static int fits(const handler *h, const throw_info *ti, const catchable **as)
{
    const char *want = at(&h->type); *as = NULL; if (!want || !want[16]) return 1;   // catch (...)
    const uint32_t *l = at(&ti->types);
    for (uint32_t k = 1; k <= *l; k++) {
        const catchable *t = at(l + k); if (!f4_same_type(at(&t->type), want) || (t->prop & 2 && !(h->adj & 8)) || (ti->attr & 7 & ~h->adj)) continue;
        *as = t; return 1;
    }
    return 0;
}
// clang gives the place of a caught object as if the locals followed the saved registers directly, also when it has aligned them further down.
static void *place(const frame *f, int32_t off) { return (void *)((f->at.top + (int64_t)off >= f->at.saved ? f->at.top : f->at.locals) + (int64_t)off); }
static void give(const frame *f, const handler *h, const catchable *t, void *obj)   // the caught object to its place in the function
{
    if (!t || !h->slot) return;
    void **to = place(f, (int32_t)h->slot); const void *copy = at(&t->copy);
    if (h->adj & 8) *to = (void *)base_of(obj, t);
    else if (t->prop & 1) { memmove(to, obj, t->size); if (t->size == 8 && *to) *to = (void *)base_of(*to, t); }
    else if (!copy) memmove(to, base_of(obj, t), t->size);
    else run(f, copy, to, (uint64_t)base_of(obj, t), 1);
}
static void forget(const frame *f, void *obj, const throw_info *ti)   // destroy a thrown object, unless another catch block still has it
{
    for (const call *c = calls; c; c = c->prev) if (c->tb && c->obj == obj) return;
    if (at(&ti->unwind)) run(f, at(&ti->unwind), obj, 0, 0);
}
static void unwind_to(const frame *f, const func_info *i, int stop)
{
    const unwind_step *m = at(&i->unwind);
    for (int s = state_of(f, i); s > stop; s = m[s].to) if (at(&m[s].action)) run(f, at(&m[s].action), NULL, f->at.top, 0);
}
static __attribute__((noreturn)) void give_up(const char *why, const throw_info *ti, const frame *from)
{
    const uint32_t *l = ti ? at(&ti->types) : NULL; f4_log("%s%s%s\n", why, l ? ": " : "", l ? (const char *)at(&((const catchable *)at(l + 1))->type) + 16 : "");
    frame f; if (from) { f.c = from->c; f.state = UNKNOWN; if (land(&f)) for (int k = 0; k < 24; k++) { int64_t r = f4_rva_of((uint64_t)f.entry); if (r >= 0) f4_log("  in %#llx\n", F4_BASE + (unsigned long long)r); else f4_log("  in code at %p\n", (void *)f.c.pc); if (!next(&f)) break; } }
    guards = NULL; calls = NULL; thrown = 0; f4_stop(); for (;;) abort();
}
static __attribute__((noreturn)) void terminate(void) { give_up("the game called terminate", NULL, NULL); }
API void w_terminate(void) { terminate(); }
// ?terminate@@YAXXZ is w_terminate

__attribute__((noreturn)) void f4_throw(void *obj, const throw_info *ti, const regs *c)
{
    frame f, first; const try_block *tb = NULL; const handler *h = NULL; const catchable *as = NULL; const scope *sc = NULL; int n = 0, found = 0; call me;
    memset(&f, 0, sizeof f); f.c = *c; f.state = UNKNOWN; first = f;
    if (!ti) { const call *k = calls; while (k && !k->tb) k = k->prev; if (!k) give_up("throw; without an exception", NULL, &f); obj = k->obj; ti = k->ti; }
    table(); thrown++;
    // the exception as __except sees it: its code, flags, place and 4 numbers; there is no copy of the registers
    struct { uint32_t code, flags; void *more, *place; uint32_t n, pad; uint64_t v[15]; } record = {0xe06d7363, 1, NULL, (void *)c->pc, 4, 0, {0x19930520, (uint64_t)obj, (uint64_t)ti, (uint64_t)f4_image}}; static const uint64_t none[160]; const void *both[2] = {&record, none};
    for (int ok = land(&f); ok && !found; ok = found || next(&f), n += !found) {
        if (f.kind == 1) {
            const func_info *i = at((const uint32_t *)f.data); const try_block *t = at(&i->try_map), *in = f.in ? f.in->tb : NULL; int s = i->tries ? state_of(&f, i) : -1;
            for (uint32_t k = 0; k < i->tries && !found; k++, t++) {
                if (s < t->low || s > t->high || (in && (t->low <= in->high || t->high > in->catch_high))) continue;   // a catch block only has the ones written in it
                const handler *l = at(&t->map); for (int j = 0; j < t->handlers && !found; j++) if (fits(&l[j], ti, &as)) { tb = t; h = &l[j]; found = 1; }
            }
        } else if (f.kind == 2) {
            const scope *s = (const scope *)(f.data + 4);
            for (uint32_t k = 0; k < *(const uint32_t *)f.data && !found; k++, s++) {
                if (!s->target || f.c.pc - 4 < (uint64_t)at(&s->begin) || f.c.pc - 4 >= (uint64_t)at(&s->end)) continue;
                int v = s->filter == 1 ? 1 : (int)run(&f, at(&s->filter), both, f.c.x[FP], 0); if (v > 0) { sc = s; found = 1; } else if (v < 0) give_up("an __except filter wants to go on after a throw", ti, &first);
            }
        }
    }
    if (!found) give_up("an exception that nothing catches", ti, &first);
    if (tb) give(&f, h, as, obj);
    f = first; land(&f);
    for (int k = 0;; k++) {
        int last = k == n;
        if (f.kind == 1) { const func_info *i = at((const uint32_t *)f.data); unwind_to(&f, i, last ? tb->low : f.in ? f.in->tb->high : -1); }
        else if (f.kind == 2) {
            const scope *s = (const scope *)(f.data + 4);
            for (uint32_t j = 0; j < *(const uint32_t *)f.data; j++, s++) { if (last && s == sc) break; if (!s->target && f.c.pc - 4 >= (uint64_t)at(&s->begin) && f.c.pc - 4 < (uint64_t)at(&s->end)) run(&f, at(&s->filter), (void *)1, f.c.x[FP], 0); }
        }
        if (last) break;
        if (f.in) { call *gone = (call *)f.in; calls = gone->prev; if (gone->obj != obj) forget(&f, gone->obj, gone->ti); }   // that catch block ends here
        next(&f);
    }
    thrown--;
    if (sc) { left(f.c.sp); f.c.pc = (uint64_t)at(&sc->target); f4_resume(&f.c, record.code); }
    const func_info *i = at((const uint32_t *)f.data); const unwind_step *m = at(&i->unwind);
    me = (call){calls, obj, ti, tb, f.c, m[tb->low].to, f.at}; calls = &me;
    uint64_t to = f4_funclet(&me, at(&h->code), &f.c, NULL, f.at.top, 0);   // the catch block: it returns where the function goes on
    calls = me.prev; forget(&f, obj, ti); left(f.c.sp); f.c.pc = to; f4_resume(&f.c, 0);
}

API int w___uncaught_exception(void) { return thrown > 0; }
API int w__XcptFilter(uint32_t code, void *info) { return 0; }   // no handler of the C library's wants it: go on looking
API void w__CxxThrowException(void *object, const void *info);
#endif
