// Windows' file functions. Every handle has a file of its own below (reads at a place, no shared position, no common lock), except on the Switch when
// a file is open for writing: its system allows only one opening then, so all handles of that file share it.
#define _GNU_SOURCE
#include "f4_fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#define G_READ 0x80000000u
#define G_WRITE 0x40000000u
#define G_ALL 0x10000000u
#define MAY_READ 1u
#define MAY_WRITE 2u
#define MAY_APPEND 4u
#define F_OVERLAPPED 0x40000000u
#define F_BACKUP 0x02000000u
#define F_DELETE 0x04000000u
#define F_THROUGH 0x80000000u
void f4_log(const char *f, ...);
typedef struct native { f4_native_file f; int refs; } native;
typedef struct node { struct node *next; char *host; f4_file *files; volatile uint32_t writes; } node;   // a file that is open: all its handles
struct f4_file { f4_obj o; node *in; f4_file *next; native *n; pthread_rwlock_t swap; uint32_t may, share, flags; int dir; char *host; pthread_mutex_t lock; int64_t pos; pthread_mutex_t ahead; char *buf; int room; int64_t buf_at, buf_n, end; uint32_t buf_writes; };
static node *nodes[256]; static pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER; static int one_writer = -1;
static unsigned hash(const char *s) { unsigned h = 5381; for (; *s; s++) h = h * 33 + (*s >= 'A' && *s <= 'Z' ? *s + 32 : (uint8_t)*s); return h & 255; }
static node *find_node(const char *host) { node *n = nodes[hash(host)]; while (n && !f4_same(n->host, host)) n = n->next; return n; }
static uint32_t rights(uint32_t a) { return (a & (G_READ | G_ALL | 1) ? MAY_READ : 0) | (a & (G_WRITE | G_ALL | 2) ? MAY_WRITE : 0) | (a & (G_WRITE | G_ALL | 4) ? MAY_APPEND : 0) | (a & (0x10000 | G_ALL) ? 8 : 0); }
static void drop(native *n) { if (n && !--n->refs) { f4_os_close(&n->f); free(n); } }   // with the table locked
static int attach(f4_file *f, int write)   // open it here; the table is locked and f is not in the node yet
{
    native *w = NULL; int e; for (f4_file *x = f->in->files; x; x = x->next) if (x->n && x->n->f.write) w = x->n;
    if (one_writer && w) { f->n = w; w->refs++; return 0; }
    native *n = calloc(1, sizeof *n); if (!n) return 8; n->refs = 1;
    if (one_writer && write && f->in->files) {   // readers have it: close theirs, open it once for all
        for (f4_file *x = f->in->files; x; x = x->next) { pthread_rwlock_wrlock(&x->swap); drop(x->n); x->n = NULL; }
        e = f4_os_open(f->host, 1, &n->f); int back = e ? f4_os_open(f->host, 0, &n->f) : 0;
        for (f4_file *x = f->in->files; x; x = x->next) { if (!back) x->n = n, n->refs++; pthread_rwlock_unlock(&x->swap); }
        if (e) { if (back) free(n); else drop(n); return e; } f->n = n; return 0;
    }
    if ((e = f4_os_open(f->host, write, &n->f))) { free(n); return e; } f->n = n; return 0;
}
static void file_end(f4_obj *o)
{
    f4_file *f = (f4_file *)o; pthread_mutex_lock(&table);
    if (f->in) { node *n = f->in; f4_file **p = &n->files; while (*p && *p != f) p = &(*p)->next; if (*p) *p = f->next; drop(f->n); if (!n->files) { node **q = &nodes[hash(n->host)]; while (*q != n) q = &(*q)->next; *q = n->next; free(n->host); free(n); } if (f->flags & F_DELETE) f4_os_delete(f->host); }
    pthread_mutex_unlock(&table); if (f->may & (MAY_WRITE | MAY_APPEND)) __atomic_add_fetch(&f4_write_count, 1, __ATOMIC_SEQ_CST);
    pthread_rwlock_destroy(&f->swap); pthread_mutex_destroy(&f->lock); pthread_mutex_destroy(&f->ahead); free(f->buf); free(f->host); free(f);
}
static int ready(f4_obj *o, uint32_t ms) { return 0; }
f4_file *f4_file_open(const char *u8, uint32_t access, uint32_t share, uint32_t how, uint32_t flags, uint32_t *error)
{
    char full[F4_PATH], host[F4_PATH]; int e, there; f4_info in; f4_file *f = NULL; *error = 0;
    if ((e = f4_full(u8, full)) || (e = f4_host(full, host))) { *error = e; return NULL; } if (how < 1 || how > 5) { *error = E_PARAM; return NULL; }
    uint32_t may = rights(access); int write = !!(may & (MAY_WRITE | MAY_APPEND)); size_t fl = strlen(full); if (fl > 4 && (full[fl - 1] | 32) == 'i' && full[fl - 4] == '.') f4_ini_flush(full);
    pthread_mutex_lock(&table); if (one_writer < 0) {
#ifdef __SWITCH__
        one_writer = 1;
#else
        one_writer = getenv("F4_ONE_WRITER") != NULL;   // to test here what the Switch needs
#endif
    }
    node *n = find_node(host); f = calloc(1, sizeof *f); f->host = strdup(host); f->may = may; f->share = share; f->flags = flags; pthread_rwlock_init(&f->swap, NULL); pthread_mutex_init(&f->lock, NULL); pthread_mutex_init(&f->ahead, NULL); f->buf_at = -1; f->end = -1;
#define FAIL(x) do { *error = (x); goto fail; } while (0)
    for (f4_file *x = n ? n->files : NULL; x; x = x->next)   // do the others allow it, and does this one allow them?
        if ((may & MAY_READ && !(x->share & 1)) || (write && !(x->share & 2)) || (may & 8 && !(x->share & 4)) || (x->may & MAY_READ && !(share & 1)) || (x->may & (MAY_WRITE | MAY_APPEND) && !(share & 2))) FAIL(E_SHARE);
    e = n ? 0 : f4_os_info(host, &in, F4_KIND); if (e && e != E_FILE) FAIL(e); there = !e; if (n) in.dir = 0, in.readonly = 0;
    if (there && in.dir) { if (how == 1) FAIL(E_EXISTS); if (!(flags & F_BACKUP) || write || how == 2 || how == 5) FAIL(E_DENIED); f->dir = 1; pthread_mutex_unlock(&table); goto done; }
    if (there && how == 1) FAIL(E_EXISTS); if (!there && (how == 3 || how == 5)) FAIL(E_FILE); if (there && (write || how == 2) && in.readonly) FAIL(E_DENIED); if (how == 5 && !(may & MAY_WRITE)) FAIL(E_PARAM);
    if (!there && (e = f4_os_create(host))) FAIL(e); if (there && (how == 2 || how == 4)) *error = E_ALREADY;
    int fresh = !n; if (!n) { n = calloc(1, sizeof *n); n->host = strdup(host); unsigned h = hash(host); n->next = nodes[h]; nodes[h] = n; } f->in = n;
    int empty = there && (how == 2 || how == 5); e = attach(f, write || empty); if (!e && empty) { e = f4_os_resize(&f->n->f, 0); n->writes++; }
    if (e) { drop(f->n); f->n = NULL; f->in = NULL; if (fresh) { nodes[hash(host)] = n->next; free(n->host); free(n); } FAIL(e); }
    f->next = n->files; n->files = f; pthread_mutex_unlock(&table); if (write || empty) __atomic_add_fetch(&f4_write_count, 1, __ATOMIC_SEQ_CST);
done:
    f4_obj_init(&f->o, F4_FILE, file_end); f->o.wait = ready; return f;
fail:
    pthread_mutex_unlock(&table); pthread_rwlock_destroy(&f->swap); pthread_mutex_destroy(&f->lock); pthread_mutex_destroy(&f->ahead); free(f->host); free(f); return NULL;
}
#define WITH(f, expr) ({ pthread_rwlock_rdlock(&(f)->swap); int64_t r_ = (f)->n ? (int64_t)(expr) : -(int64_t)E_HANDLE; pthread_rwlock_unlock(&(f)->swap); r_; })
int64_t f4_file_size(f4_file *f) { return WITH(f, f4_os_size(&f->n->f)); }
// Small reads one after another are taken from a larger piece read ahead (a call to the card costs about as much for 64 KB as for 64 bytes); a write to the
// same file by any handle makes the piece old.
int64_t f4_file_read(f4_file *f, void *to, int64_t n, int64_t at)
{
    if (n >= 16384 || !n || pthread_mutex_trylock(&f->ahead)) { int64_t r = WITH(f, f4_os_read(&f->n->f, to, n, at)); static int bad; if (r < 0 && bad++ < 20) f4_log("reading %lld bytes at %lld failed (%lld): %s\n", (long long)n, (long long)at, (long long)r, f->host); return r; }
    uint32_t w = __atomic_load_n(&f->in->writes, __ATOMIC_SEQ_CST); int64_t r;
    if (f->buf_at >= 0 && f->buf_writes == w && at >= f->buf_at && at + n <= f->buf_at + f->buf_n) memcpy(to, f->buf + (at - f->buf_at), r = n);
    else if (at != f->end && !(f->buf_at >= 0 && at >= f->buf_at && at <= f->buf_at + f->buf_n)) r = WITH(f, f4_os_read(&f->n->f, to, n, at));   // the first read here, or one that jumps about
    else {
        int want = f->room ? f->room < 65536 ? f->room * 4 : 65536 : 16384; if (want != f->room) { char *b = malloc(want); if (b) free(f->buf), f->buf = b, f->room = want; } f->buf_at = -1;
        if (!f->buf) r = WITH(f, f4_os_read(&f->n->f, to, n, at)); else { r = WITH(f, f4_os_read(&f->n->f, f->buf, f->room, at)); if (r >= 0) { f->buf_at = at; f->buf_n = r; f->buf_writes = w; if (r > n) r = n; memcpy(to, f->buf, r); } }
    }
    { static int bad; if (r < 0 && bad++ < 20) f4_log("reading %lld bytes at %lld failed (%lld): %s\n", (long long)n, (long long)at, (long long)r, f->host); }
    f->end = r >= 0 ? at + r : -1; pthread_mutex_unlock(&f->ahead); return r;
}
int64_t f4_file_write(f4_file *f, const void *from, int64_t n, int64_t at) { int64_t r = WITH(f, f4_os_write(&f->n->f, from, n, at)); __atomic_add_fetch(&f->in->writes, 1, __ATOMIC_SEQ_CST); return r; }

// ---- calls to be made later in the thread that asked
typedef struct apc { struct apc *next; f4_apc fn; uint32_t error, bytes; void *ov; } apc; static __thread apc *apcs, **last_apc;
void f4_apc_add(f4_apc fn, uint32_t error, uint32_t bytes, void *ov) { apc *a = malloc(sizeof *a); if (!a) { fn(error, bytes, ov); return; } *a = (apc){NULL, fn, error, bytes, ov}; if (!apcs) apcs = a; else *last_apc = a; last_apc = &a->next; }
int f4_apc_run(void) { int n = 0; while (apcs) { apc *a = apcs; apcs = a->next; a->fn(a->error, a->bytes, a->ov); free(a); n++; } return n; }

// ---- handles
typedef struct { uint64_t status, bytes; uint32_t at, at_high; void *event; } overlapped; typedef struct { uint32_t lo, hi; } filetime;
extern int w_SetEvent(void *) __attribute__((weak));
static f4_file *file_of(void *h) { f4_file *f = (f4_file *)f4_obj_of(h, F4_FILE); return f; }
static int fail(int e) { f4_set_error(e); return 0; }
static void *open_(const char *u, uint32_t access, uint32_t share, uint32_t how, uint32_t flags) { uint32_t e; f4_file *f = f4_file_open(u, access, share, how, flags, &e); f4_set_error(e); { static int n; size_t l = strlen(u); if (!f && l > 4 && !strcasecmp(u + l - 4, ".fos") && n++ < 20) f4_log("a save could not be opened (error %u): %s\n", e, u); } return f ? (void *)f : F4_INVALID; }
API void *w_CreateFileA(const char *name, uint32_t access, uint32_t share, void *sec, uint32_t how, uint32_t flags, void *like) { char u[F4_PATH]; if (!name) { fail(E_PATH); return F4_INVALID; } f4_from_ansi(u, sizeof u, name); return open_(u, access, share, how, flags); }
API void *w_CreateFileW(const wch *name, uint32_t access, uint32_t share, void *sec, uint32_t how, uint32_t flags, void *like) { char u[F4_PATH]; if (!name) { fail(E_PATH); return F4_INVALID; } f4_from_wide(u, sizeof u, name); return open_(u, access, share, how, flags); }
static int move_bytes(void *h, void *b, uint32_t n, uint32_t *done, overlapped *o, int write, int event)
{
    f4_file *f = file_of(h); if (done) *done = 0; if (!f) return 0; if (f->dir || !(f->may & (write ? MAY_WRITE | MAY_APPEND : MAY_READ))) return fail(E_DENIED);
    int own = !(f->flags & F_OVERLAPPED), lock = own || !o; if (o) o->status = 0x103; if (lock) pthread_mutex_lock(&f->lock); int64_t at = o ? (int64_t)((uint64_t)o->at_high << 32 | o->at) : f->pos;
    if (write && ((!(f->may & MAY_WRITE)) || at == -1)) at = f4_file_size(f);   // appending
    int64_t r = write ? n ? f4_file_write(f, b, n, at) : 0 : f4_file_read(f, b, n, at); if (r >= 0 && lock && (own || !o)) f->pos = at + r; if (lock) pthread_mutex_unlock(&f->lock);
    if (write && r >= 0 && f->flags & F_THROUGH) WITH(f, f4_os_flush(&f->n->f));
    int e = r < 0 ? (int)-r : !write && !r && n && o ? E_EOF : 0; if (o) { o->bytes = r > 0 ? r : 0; o->status = !e ? 0 : e == E_EOF ? 0xc0000011u : 0xc0000185u; if (event && o->event && w_SetEvent) w_SetEvent((void *)((uintptr_t)o->event & ~(uintptr_t)1)); }
    if (e) return fail(e); if (done) *done = (uint32_t)r; return 1;
}
API int w_ReadFile(void *h, void *b, uint32_t n, uint32_t *done, void *o) { return move_bytes(h, b, n, done, o, 0, 1); }
API int w_WriteFile(void *h, const void *b, uint32_t n, uint32_t *done, void *o) { return move_bytes(h, (void *)b, n, done, o, 1, 1); }
// The work is done at once; the game hears of it as on Windows, in its next alertable wait.
API int w_ReadFileEx(void *h, void *b, uint32_t n, void *o, f4_apc fn) { uint32_t k = 0; if (!o || !fn) return fail(E_PARAM); if (!move_bytes(h, b, n, &k, o, 0, 0)) return 0; f4_apc_add(fn, 0, k, o); f4_set_error(0); return 1; }
API int w_WriteFileEx(void *h, const void *b, uint32_t n, void *o, f4_apc fn) { uint32_t k = 0; if (!o || !fn) return fail(E_PARAM); if (!move_bytes(h, (void *)b, n, &k, o, 1, 0)) return 0; f4_apc_add(fn, 0, k, o); f4_set_error(0); return 1; }
API int w_GetOverlappedResult(void *h, void *ov, uint32_t *done, int wait) { overlapped *o = ov; if (!o) return fail(E_PARAM); if (o->status == 0x103) return fail(996); if (done) *done = (uint32_t)o->bytes; if (o->status) return fail(o->status == 0xc0000011u ? E_EOF : E_IO); return 1; }
API int w_SetFilePointerEx(void *h, int64_t by, int64_t *now, uint32_t from)
{
    f4_file *f = file_of(h); if (!f) return 0; if (from > 2) return fail(E_PARAM); if (f->dir) return fail(E_PARAM); pthread_mutex_lock(&f->lock); int64_t b = from == 1 ? f->pos : from == 2 ? f4_file_size(f) : 0, p = b + by;
    if (p < 0) { pthread_mutex_unlock(&f->lock); return fail(131); } f->pos = p; pthread_mutex_unlock(&f->lock); if (now) *now = p; return 1;
}
API uint32_t w_SetFilePointer(void *h, int32_t by, int32_t *high, uint32_t from) { int64_t d = high ? (int64_t)((uint64_t)(uint32_t)*high << 32 | (uint32_t)by) : by, p; f4_file *f = file_of(h); if (!f) return ~0u; int64_t was = f->pos; if (!w_SetFilePointerEx(h, d, &p, from)) return ~0u; if (high) *high = (int32_t)(p >> 32); else if (p >> 32) { f->pos = was; fail(E_PARAM); return ~0u; } f4_set_error(0); return (uint32_t)p; }
API int w_GetFileSizeEx(void *h, int64_t *n) { f4_file *f = file_of(h); if (!f) return 0; int64_t s = f->dir ? 0 : f4_file_size(f); if (s < 0) return fail((int)-s); *n = s; return 1; }
API uint32_t w_GetFileSize(void *h, uint32_t *high) { int64_t n; if (!w_GetFileSizeEx(h, &n)) return ~0u; if (high) *high = (uint32_t)(n >> 32); f4_set_error(0); return (uint32_t)n; }
API int w_SetEndOfFile(void *h) { f4_file *f = file_of(h); if (!f) return 0; if (!(f->may & MAY_WRITE)) return fail(E_DENIED); int e = (int)WITH(f, f4_os_resize(&f->n->f, f->pos)); f->in->writes++; return e ? fail(e < 0 ? -e : e) : 1; }
API int w_FlushFileBuffers(void *h) { f4_file *f = file_of(h); if (!f) return 0; if (!(f->may & (MAY_WRITE | MAY_APPEND))) return fail(E_DENIED); int e = (int)WITH(f, f4_os_flush(&f->n->f)); return e ? fail(e < 0 ? -e : e) : 1; }
API int w_SetHandleInformation(void *h, uint32_t mask, uint32_t flags) { return 1; }   // only about programs started by this one
static filetime ft(int64_t t) { return (filetime){(uint32_t)t, (uint32_t)(t >> 32)}; }
static uint32_t attributes(const f4_info *i) { return (i->dir ? 0x10 : 0x20) | (i->readonly ? 1 : 0); }
static int info_of(const char *host, f4_info *i, int what) { int e = f4_os_info(host, i, what); if (!e && what & F4_SIZE_TOO && !i->dir) { pthread_mutex_lock(&table); node *n = find_node(host); f4_file *f = n ? n->files : NULL; if (f && (i->size < 0 || f->n->f.write)) i->size = f4_file_size(f); pthread_mutex_unlock(&table); if (i->size < 0) i->size = 0; } return e; }
API int w_GetFileInformationByHandle(void *h, uint32_t *o) { f4_file *f = file_of(h); f4_info i; if (!f) return 0; int e = info_of(f->host, &i, F4_TIMES_TOO); if (e) return fail(e); if (!f->dir) i.size = f4_file_size(f); o[0] = attributes(&i); filetime t[3] = {ft(i.made), ft(i.used), ft(i.changed)}; memcpy(o + 1, t, 24); o[7] = 0x46344634; o[8] = (uint32_t)(i.size >> 32); o[9] = (uint32_t)i.size; o[10] = 1; o[11] = (uint32_t)(i.id >> 32); o[12] = (uint32_t)i.id; return 1; }
API int w_GetFileInformationByHandleEx(void *h, int what, void *o, uint32_t n)
{
    f4_file *f = file_of(h); f4_info i; if (!f) return 0;
    if (what == 1) { struct { int64_t room, size; uint32_t links; uint8_t gone, dir; } s = {0}; if (n < 24) return fail(24); s.size = f->dir ? 0 : f4_file_size(f); s.room = (s.size + 4095) & -4096ll; s.links = 1; s.dir = f->dir; memcpy(o, &s, 24); return 1; }
    if (what == 0) { if (n < 40) return fail(24); int e = info_of(f->host, &i, F4_TIMES_TOO); if (e) return fail(e); int64_t t[4] = {i.made, i.used, i.changed, i.changed}; memcpy(o, t, 32); uint32_t a[2] = {attributes(&i), 0}; memcpy((char *)o + 32, a, 8); return 1; }
    f4_log("GetFileInformationByHandleEx: kind %d is not written\n", what); return fail(E_PARAM);
}
API int w_GetFileTime(void *h, filetime *made, filetime *used, filetime *changed) { f4_file *f = file_of(h); f4_info i; if (!f) return 0; int e = info_of(f->host, &i, F4_TIMES_TOO); if (e) return fail(e); if (made) *made = ft(i.made); if (used) *used = ft(i.used); if (changed) *changed = ft(i.changed); return 1; }
API int w_SetFileTime(void *h, const filetime *made, const filetime *used, const filetime *changed)
{
    f4_file *f = file_of(h); if (!f) return 0; int64_t t[3]; const filetime *p[3] = {made, used, changed}; for (int k = 0; k < 3; k++) t[k] = p[k] ? (int64_t)((uint64_t)p[k]->hi << 32 | p[k]->lo) : -1; int e = f4_os_set(f->host, -1, t[0], t[1], t[2]); return e ? fail(e) : 1;
}

// ---- names
static int where(const char *u, char *host) { char full[F4_PATH]; int e = f4_full(u, full); if (e) return e; size_t n = strlen(full); if (n > 4 && !strcasecmp(full + n - 4, ".ini")) f4_ini_flush(full); return f4_host(full, host); }
#define NAME_A(name) char u[F4_PATH], host[F4_PATH]; int e; if (!name) return fail(E_PATH); f4_from_ansi(u, sizeof u, name); if ((e = where(u, host))) return fail(e)
#define NAME_W(name) char u[F4_PATH], host[F4_PATH]; int e; if (!name) return fail(E_PATH); f4_from_wide(u, sizeof u, name); if ((e = where(u, host))) return fail(e)
static int in_use(const char *host) { pthread_mutex_lock(&table); node *n = find_node(host); int r = 0; for (f4_file *f = n ? n->files : NULL; f; f = f->next) if (!(f->share & 4)) r = 1; pthread_mutex_unlock(&table); return r; }
static int erase(const char *host) { f4_info i; int e = f4_os_info(host, &i, F4_KIND); if (e) return fail(e); if (i.dir || i.readonly) return fail(E_DENIED); if (in_use(host)) return fail(E_SHARE); return (e = f4_os_delete(host)) ? fail(e) : 1; }
API int w_DeleteFileA(const char *name) { NAME_A(name); return erase(host); }
API int w_DeleteFileW(const wch *name) { NAME_W(name); return erase(host); }
static int make(const char *host) { int e = f4_os_mkdir(host); return e ? fail(e == E_FILE ? E_PATH : e) : 1; }
API int w_CreateDirectoryA(const char *name, void *sec) { NAME_A(name); return make(host); }
API int w_CreateDirectoryW(const wch *name, void *sec) { NAME_W(name); return make(host); }
int f4_remove_dir(const char *name) { NAME_A(name); f4_info i; if ((e = f4_os_info(host, &i, F4_KIND))) return fail(e); if (!i.dir) return fail(267); return (e = f4_os_rmdir(host)) ? fail(e) : 1; }
static uint32_t attr(const char *host) { f4_info i; int e = f4_os_info(host, &i, F4_KIND); if (e) { fail(e); return ~0u; } return attributes(&i); }
#undef fail
#define fail(e) (f4_set_error(e), ~0u)
API uint32_t w_GetFileAttributesA(const char *name) { NAME_A(name); return attr(host); }
API uint32_t w_GetFileAttributesW(const wch *name) { NAME_W(name); return attr(host); }
#undef fail
API int w_SetFileAttributesA(const char *name, uint32_t a) { NAME_A(name); return (e = f4_os_set(host, a & 1, -1, -1, -1)) ? fail(e) : 1; }
API int w_GetFileAttributesExA(const char *name, int level, uint32_t *o) { NAME_A(name); f4_info i; if ((e = info_of(host, &i, F4_ALL))) return fail(e); o[0] = attributes(&i); filetime t[3] = {ft(i.made), ft(i.used), ft(i.changed)}; memcpy(o + 1, t, 24); o[7] = (uint32_t)(i.size >> 32); o[8] = (uint32_t)i.size; return 1; }
int f4_name_info(const char *name, f4_info *i) { NAME_A(name); return (e = info_of(host, i, F4_ALL)) ? fail(e) : 1; }
int f4_name_info_w(const wch *name, f4_info *i) { NAME_W(name); return (e = info_of(host, i, F4_ALL)) ? fail(e) : 1; }
API int w_MoveFileA(const char *from, const char *to)
{
    char to_host[F4_PATH]; { NAME_A(to); strcpy(to_host, host); } NAME_A(from); f4_info i, j; if ((e = f4_os_info(host, &i, F4_KIND))) return fail(e); if (in_use(host)) return fail(E_SHARE);
    int same = !strcasecmp(host, to_host); e = f4_os_info(to_host, &j, F4_KIND); if (!e && !same) return fail(E_ALREADY); if (e == E_PATH) return fail(e); if (same) { size_t n = strlen(to); const char *s = to + n; while (s > to && s[-1] != '\\' && s[-1] != '/') s--; char *d = strrchr(to_host, '/'); f4_from_ansi(d + 1, F4_PATH - (d + 1 - to_host), s); }
    return (e = f4_os_rename(host, to_host, i.dir)) ? fail(e) : 1;
}
API int w_CopyFileA(const char *from, const char *to, int keep)
{
    char a[F4_PATH], b[F4_PATH]; uint32_t e; if (!from || !to) return fail(E_PATH); f4_from_ansi(a, sizeof a, from); f4_from_ansi(b, sizeof b, to); f4_file *f = f4_file_open(a, G_READ, 3, 3, 0, &e); if (!f) return fail(e); f4_file *t = f4_file_open(b, G_WRITE, 0, keep ? 1 : 2, 0, &e); if (!t) { f4_obj_unref(&f->o); return fail(e); }
    enum { STEP = 1 << 20 }; char *buf = malloc(STEP); int64_t at = 0, n = buf ? 0 : -8; while (buf && (n = f4_file_read(f, buf, STEP, at)) > 0) { int64_t k = f4_file_write(t, buf, n, at); if (k < 0) { n = k; break; } at += n; } free(buf);
    f4_info i; if (n >= 0 && !f4_os_info(f->host, &i, F4_TIMES_TOO)) f4_os_set(t->host, i.readonly, -1, i.used, i.changed); f4_obj_unref(&f->o); f4_obj_unref(&t->o); return n < 0 ? fail((int)-n) : 1;
}

// ---- folders
typedef struct { f4_obj o; f4_entry *e; int n, at, dots; char host[F4_PATH], pattern[300]; } search;
static int fits(const char *p, const char *s)   // * and ?, without regard to case
{
    const char *star = NULL, *back = NULL;
    for (;;) { if (*p == '*') { star = ++p; back = s; continue; } if (!*s) { while (*p == '*' || *p == '?') p++; return !*p; } char a[2] = {*p, 0}, b[2] = {*s, 0}; if (*p && (*p == '?' || *p == *s || (!((*p | *s) & 0x80) && f4_same(a, b)))) { p++; s++; continue; } if ((*s & 0x80) && (*p & 0x80)) { char x[5] = {0}, y[5] = {0}; int i = 1, j = 1; x[0] = *p; y[0] = *s; while ((p[i] & 0xc0) == 0x80 && i < 4) x[i] = p[i], i++; while ((s[j] & 0xc0) == 0x80 && j < 4) y[j] = s[j], j++; if (f4_same(x, y)) { p += i; s += j; continue; } } if (!star) return 0; p = star; s = ++back; }
}
static int wanted(const char *p, const char *s) { if (!strcmp(p, "*") || !strcmp(p, "*.*") || fits(p, s)) return 1; if (strchr(s, '.')) return 0; char t[1100]; snprintf(t, sizeof t, "%s.", s); return fits(p, t); }
static void search_end(f4_obj *o) { free(((search *)o)->e); free(o); }
static int put_found(search *s, const char *name, int64_t size, int dir, void *out, int wide)
{
    char p[F4_PATH * 2]; f4_info i; snprintf(p, sizeof p, "%s/%s", s->host, name); if (f4_os_info(strcmp(name, ".") && strcmp(name, "..") ? p : s->host, &i, F4_TIMES_TOO)) { memset(&i, 0, sizeof i); i.dir = dir; } i.size = size;
    uint32_t *o = out; filetime t[3] = {ft(i.made), ft(i.used), ft(i.changed)}; memset(out, 0, wide ? 592 : 320); o[0] = attributes(&i); memcpy(o + 1, t, 24); o[7] = (uint32_t)(size >> 32); o[8] = (uint32_t)size; if (wide) f4_to_wide((wch *)(o + 11), 260, name); else f4_to_ansi((char *)(o + 11), 260, name); return 1;
}
static int next_found(search *s, void *out, int wide)
{
    while (s->dots < 2) { const char *d = s->dots++ ? ".." : "."; if (wanted(s->pattern, d) && strpbrk(s->pattern, "*?")) return put_found(s, d, 0, 1, out, wide); }
    for (; s->at < s->n; s->at++) if (strlen(s->e[s->at].name) < 260 && wanted(s->pattern, s->e[s->at].name)) { f4_entry *e = &s->e[s->at++]; int64_t size = e->size; pthread_mutex_lock(&table); if (!e->dir) { char p[F4_PATH * 2]; snprintf(p, sizeof p, "%s/%s", s->host, e->name); node *n = find_node(p); if (n && n->files && n->files->n->f.write) size = f4_file_size(n->files); } pthread_mutex_unlock(&table); return put_found(s, e->name, size, e->dir, out, wide); }
    return fail(18);
}
extern int f4_hide_saves;
static void *first_found(char *u, void *out, int wide)
{
    { size_t l = strlen(u); if (f4_hide_saves && l > 4 && !strcasecmp(u + l - 4, ".fos")) { fail(E_FILE); return F4_INVALID; } }
    char full[F4_PATH]; char *p = u + strlen(u); while (p > u && p[-1] != '\\' && p[-1] != '/' && p[-1] != ':') p--; search *s = calloc(1, sizeof *s); int e; snprintf(s->pattern, sizeof s->pattern, "%s", p); if (!*p) { free(s); fail(E_FILE); return F4_INVALID; } *p = 0;
    if ((e = f4_full(*u ? u : ".", full)) || (e = f4_host(full, s->host))) { free(s); fail(e == E_NAME ? E_NAME : E_PATH); return F4_INVALID; }
    if (!strpbrk(s->pattern, "*?")) {   // one name: no need to list the folder
        char h[F4_PATH]; f4_info i; size_t n = strlen(full); if (n + strlen(s->pattern) + 2 > F4_PATH) { free(s); fail(E_PATH); return F4_INVALID; } if (full[n - 1] != '\\') strcat(full, "\\"); strcat(full, s->pattern); e = f4_host(full, h); if (!e) e = info_of(h, &i, F4_SIZE_TOO); if (e) { free(s); fail(e); return F4_INVALID; }
        s->dots = 2; f4_obj_init(&s->o, F4_FIND, search_end); put_found(s, strrchr(h, '/') + 1, i.size, i.dir, out, wide); f4_set_error(0); return s;
    }
    if ((e = f4_os_list(s->host, &s->e, &s->n))) { free(s); fail(E_PATH); return F4_INVALID; } if (full[3] == 0) s->dots = 2; f4_obj_init(&s->o, F4_FIND, search_end);
    if (!next_found(s, out, wide)) { search_end(&s->o); fail(E_FILE); return F4_INVALID; } f4_set_error(0); return s;
}
API void *w_FindFirstFileA(const char *name, void *out) { char u[F4_PATH]; if (!name) { fail(E_PATH); return F4_INVALID; } f4_from_ansi(u, sizeof u, name); return first_found(u, out, 0); }
API void *w_FindFirstFileW(const wch *name, void *out) { char u[F4_PATH]; if (!name) { fail(E_PATH); return F4_INVALID; } f4_from_wide(u, sizeof u, name); return first_found(u, out, 1); }
API int w_FindNextFileA(void *h, void *out) { search *s = (search *)f4_obj_of(h, F4_FIND); return s ? next_found(s, out, 0) : 0; }
API int w_FindNextFileW(void *h, void *out) { search *s = (search *)f4_obj_of(h, F4_FIND); return s ? next_found(s, out, 1) : 0; }
API int w_FindClose(void *h) { search *s = (search *)f4_obj_of(h, F4_FIND); if (!s) return 0; f4_obj_unref(&s->o); return 1; }
// STUB: nobody else changes files while the game runs, so no change is ever reported. The one caller, a developers' thread that reloads changed files, asks
// again and again until the game ends: it waits here as it would on Windows, but looks up four times a second.
API int w_ReadDirectoryChangesW(void *h, void *b, uint32_t n, int tree, uint32_t what, uint32_t *done, void *ov, void *fn) { if (done) *done = 0; if (!ov) nanosleep(&(struct timespec){0, 250000000}, NULL); return fail(ov ? 1 : 1022); }

// ---- places and drives
#define GIVE_A(text) do { size_t k = strlen(text); if (k >= n) return (uint32_t)k + 1; memcpy(b, text, k + 1); return (uint32_t)k; } while (0)
#define GIVE_W(text) do { size_t k = strlen(text); if (k >= n) return (uint32_t)k + 1; f4_to_wide(b, n, text); return (uint32_t)k; } while (0)
API uint32_t w_GetCurrentDirectoryA(uint32_t n, char *b) { GIVE_A(F4_GAME_DIR); }
API uint32_t w_GetCurrentDirectoryW(uint32_t n, wch *b) { GIVE_W(F4_GAME_DIR); }
API uint32_t w_GetSystemDirectoryA(char *b, uint32_t n) { GIVE_A("C:\\Windows\\System32"); }
API uint32_t w_GetSystemDirectoryW(wch *b, uint32_t n) { GIVE_W("C:\\Windows\\System32"); }
API uint32_t w_GetModuleFileNameA(void *m, char *b, uint32_t n) { const char *t = F4_GAME_DIR "\\Fallout4.exe"; size_t k = strlen(t); if (!n) { fail(E_SMALL); return 0; } if (k >= n) { memcpy(b, t, n - 1); b[n - 1] = 0; fail(E_SMALL); return n; } memcpy(b, t, k + 1); f4_set_error(0); return (uint32_t)k; }
API uint32_t w_GetModuleFileNameW(void *m, wch *b, uint32_t n) { const char *t = F4_GAME_DIR "\\Fallout4.exe"; size_t k = strlen(t); if (!n) { fail(E_SMALL); return 0; } for (size_t i = 0; i < n && i <= k; i++) b[i] = t[i]; if (k >= n) { b[n - 1] = 0; fail(E_SMALL); return n; } f4_set_error(0); return (uint32_t)k; }
API uint32_t w_GetFullPathNameW(const wch *name, uint32_t n, wch *b, wch **file)
{
    char u[F4_PATH], full[F4_PATH]; if (file) *file = NULL; if (!name || !*name) { fail(E_NAME); return 0; } size_t k = f4_from_wide(u, sizeof u, name); int e = f4_full(u, full); if (e) { fail(e); return 0; }
    size_t l = strlen(full); if ((u[k - 1] == '\\' || u[k - 1] == '/') && full[l - 1] != '\\' && l + 1 < F4_PATH) full[l++] = '\\', full[l] = 0; size_t need = f4_to_wide(NULL, 0, full); if (need >= n) return (uint32_t)need + 1; f4_to_wide(b, n, full);
    if (file) { wch *s = b + need; while (s > b && s[-1] != '\\') s--; if (*s) *file = s; } return (uint32_t)need;
}
API uint32_t w_GetLogicalDriveStringsA(uint32_t n, char *b) { if (n < 5) return 5; memcpy(b, "C:\\\0", 5); return 4; }
API uint32_t w_GetDriveTypeA(const char *r) { return !r || ((r[0] | 32) == 'c' && r[1] == ':') || ((r[0] == '\\' || r[0] == '/') && !r[1]) ? 3 : 1; }
API int w_GetVolumeInformationA(const char *root, char *name, uint32_t nn, uint32_t *serial, uint32_t *longest, uint32_t *flags, char *fs, uint32_t fn) { if (root && (root[0] | 32) != 'c') return fail(E_PATH); if (name && nn) *name = 0; if (serial) *serial = 0x46344634; if (longest) *longest = 255; if (flags) *flags = 0x2e7; if (fs && fn > 4) strcpy(fs, "NTFS"); return 1; }
API int w_GetDiskFreeSpaceExA(const char *dir, uint64_t *mine, uint64_t *total, uint64_t *fr) { int64_t a, b; int e = f4_os_space(&a, &b); if (e) return fail(e); if (mine) *mine = a; if (total) *total = b; if (fr) *fr = a; return 1; }
API int32_t w_SHGetFolderPathA(void *win, int what, void *token, uint32_t flags, char *out)
{
    const char *p; int make_it = what & 0x8000; if (!out) return (int32_t)0x80070057; *out = 0;
    switch (what & 0xff) { case 5: p = F4_USER_DIR "\\Documents"; break; case 0x1a: p = F4_USER_DIR "\\AppData\\Roaming"; break; case 0x1c: p = F4_USER_DIR "\\AppData\\Local"; break; case 0x23: p = "C:\\ProgramData"; break; case 0: case 0x10: p = F4_USER_DIR "\\Desktop"; break; case 0x27: p = F4_USER_DIR "\\Pictures"; break; case 0xd: p = F4_USER_DIR "\\Music"; break; case 0xe: p = F4_USER_DIR "\\Videos"; break; case 0x28: p = F4_USER_DIR; break; case 0x24: p = "C:\\Windows"; break; case 0x25: p = "C:\\Windows\\System32"; break; case 0x26: p = "C:\\Program Files"; break; default: f4_log("SHGetFolderPath: folder %#x is not known\n", what); return (int32_t)0x80070057; }
    strcpy(out, p); if (make_it) w_CreateDirectoryA(p, NULL); return 0;
}
API void *w_ShellExecuteA(void *win, const char *verb, const char *file, const char *args, const char *dir, int show) { f4_log("the game wants to open \"%s\"\n", file ? file : ""); return (void *)2; }   // STUB: no other programs or browser here; "file not found"
