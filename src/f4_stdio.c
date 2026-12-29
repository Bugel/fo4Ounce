// Microsoft's stdio (2012). The game's own code, by way of <fstream>, reads and writes the first fields of a FILE itself, so the layout and the meaning of _ptr,
// _cnt, _base and _flag are Microsoft's: 48 bytes, _cnt counts what is left to read or the room left to write. Behind it is a file of f4_file.c.
#define _GNU_SOURCE
#include "f4_fs.h"
#include "f4_text.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <time.h>
enum { RD = 1, WR = 2, NBF = 4, MYBUF = 8, AT_EOF = 16, BAD = 32, RW = 128, USERBUF = 256, SETV = 1024 };
typedef struct iob { uint8_t *ptr; int32_t cnt; uint8_t *base; int32_t flag, file, charbuf, bufsiz; char *tmp; } iob; _Static_assert(sizeof(iob) == 48, "FILE");
typedef struct ext { pthread_mutex_t lock; f4_file *f; int64_t pos, raw_at; int raw_n, text, append, console; uint8_t *raw; struct ext *next, *prev; iob *io; } ext;   // pos: where the next bytes of the file are read or written; raw: a text buffer as it is in the file
static iob std_[20] = {{.flag = RD, .file = 0}, {.flag = WR, .file = 1}, {.flag = WR | NBF, .file = 2}}; static ext ext_[20]; static ext *open_; static pthread_mutex_t list = PTHREAD_MUTEX_INITIALIZER; static pthread_once_t once = PTHREAD_ONCE_INIT;
static __thread int err_;
API int *w__errno(void) { return &err_; }
#define EBADF_ 9
#define EINVAL_ 22
#define ENOENT_ 2
int f4_errno_of(int e) { switch (e) { case 0: return 0; case 2: case 3: case 15: case 18: case 53: case 67: case 161: case 206: return 2; case 4: return 24; case 6: case 114: case 130: return 9; case 8: case 7: case 9: return 12; case 80: case 183: return 17; case 112: return 28; case 145: return 41; case 109: return 32; case 1: case 11: case 12: case 13: case 87: return 22; case 5: case 16: case 65: case 82: case 83: case 108: case 132: case 158: case 167: return 13; } return e >= 19 && e <= 36 ? 13 : e >= 188 && e <= 202 ? 8 : 22; }
static void mutex(ext *x) { pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(&x->lock, &a); pthread_mutexattr_destroy(&a); }
static void start(void) { for (int i = 0; i < 20; i++) mutex(&ext_[i]), ext_[i].io = &std_[i], ext_[i].console = i < 3 ? i + 1 : 0, ext_[i].text = 1; }
static ext *of(iob *f) { return f >= std_ && f < std_ + 20 ? &ext_[f - std_] : (ext *)(f + 1); }
API iob *w___iob_func(void) { pthread_once(&once, start); return std_; }
API void w__lock_file(iob *f) { pthread_once(&once, start); pthread_mutex_lock(&of(f)->lock); }
API void w__unlock_file(iob *f) { pthread_mutex_unlock(&of(f)->lock); }
#define LOCKED(f, expr) do { w__lock_file(f); __auto_type r_ = (expr); w__unlock_file(f); return r_; } while (0)

// ---- the bytes of the file
__attribute__((weak)) void f4_console(int error, const char *t, size_t n)   // what the game prints: whole lines to the log
{
    static char line[2][512]; static int have[2]; static pthread_mutex_t l = PTHREAD_MUTEX_INITIALIZER; error = !!error; pthread_mutex_lock(&l);
    while (n--) { char c = *t++; if (c != '\n') line[error][have[error]++] = c; if (c == '\n' || have[error] == 511) { line[error][have[error]] = 0; have[error] = 0; f4_log("%s%s\n", error ? "stderr: " : "", line[error]); } } pthread_mutex_unlock(&l);
}
static int put(iob *f, const uint8_t *p, int64_t n)   // 0 when all of it was written
{
    ext *x = of(f); if (!n) return 0; if (x->console) { if (x->console > 1) f4_console(x->console == 3, (const char *)p, n); return 0; } if (!x->f) return -1; if (x->append) { int64_t s = f4_file_size(x->f); if (s >= 0) x->pos = s; }
    if (!x->text) { int64_t r = f4_file_write(x->f, p, n, x->pos); if (r != n) { ERR(r < 0 ? f4_errno_of((int)-r) : 28); return -1; } x->pos += n; return 0; }
    uint8_t b[2048]; int k = 0; for (int64_t i = 0; i <= n; i++) { if (i == n || k > (int)sizeof b - 2) { int64_t r = f4_file_write(x->f, b, k, x->pos); if (r != k) { ERR(r < 0 ? f4_errno_of((int)-r) : 28); return -1; } x->pos += k; k = 0; if (i == n) break; } if (p[i] == '\n') b[k++] = '\r'; b[k++] = p[i]; } return 0;
}
static void buffer(iob *f) { if (f->base) return; if (!(f->flag & NBF)) { f->base = malloc(16384); if (f->base) { f->flag |= MYBUF; f->bufsiz = 16384; } else f->flag |= NBF; } if (!f->base) { f->base = (uint8_t *)&f->charbuf; f->bufsiz = 2; } f->ptr = f->base; f->cnt = 0; }
static int fill(iob *f)   // more to read: 0, or -1 at the end
{
    ext *x = of(f); if (!(f->flag & (RD | RW)) || (f->flag & WR)) { f->flag |= BAD; ERR(EBADF_); return -1; } f->flag |= RD; buffer(f); f->ptr = f->base; f->cnt = 0; if (x->console || !x->f) { f->flag |= AT_EOF; return -1; }
    int64_t n = f4_file_read(x->f, f->base, f->bufsiz, x->pos); if (n < 0) { f->flag |= BAD; ERR(f4_errno_of((int)-n)); return -1; } if (!n) { f->flag |= AT_EOF; return -1; }
    if (!x->text) { x->pos += n; f->cnt = (int)n; return 0; }
    if (!x->raw) x->raw = malloc(f->bufsiz); int extra = 0;
    if (f->base[n - 1] == '\r') { if (n > 1) n--; else { uint8_t c; if (f4_file_read(x->f, &c, 1, x->pos + 1) == 1 && c == '\n') f->base[0] = '\n', extra = 1; } }
    if (x->raw) memcpy(x->raw, f->base, n); x->raw_at = x->pos; x->raw_n = (int)n; int k = 0, i = 0, z = 0; for (; i < n; i++) { uint8_t c = f->base[i]; if (c == 26) { z = 1; break; } if (c == '\r' && i + 1 < n && f->base[i + 1] == '\n') continue; f->base[k++] = c; }
    x->pos += z ? i : n + extra; f->cnt = k; if (!k) { f->flag |= AT_EOF; return -1; } return 0;
}
static int flush(iob *f) { int r = 0; if ((f->flag & (RD | WR)) == WR && f->base && f->ptr > f->base) { r = put(f, f->base, f->ptr - f->base); if (r) f->flag |= BAD; } f->ptr = f->base; f->cnt = 0; if (!r && f->flag & RW) f->flag &= ~WR; return r; }
static int getc_(iob *f) { if (--f->cnt >= 0) return *f->ptr++; f->cnt = 0; if (fill(f)) return -1; f->cnt--; return *f->ptr++; }
static int writable(iob *f)   // may this stream be written now? A stream for both must be at the end or have been moved after a read
{
    if (!(f->flag & (WR | RW))) { ERR(EBADF_); f->flag |= BAD; return 0; } if (f->flag & RD) { f->cnt = 0; if (!(f->flag & AT_EOF)) { f->flag |= BAD; return 0; } f->ptr = f->base; f->flag &= ~RD; } f->flag |= WR; f->flag &= ~AT_EOF; return 1;
}
static int putc_(int c, iob *f)
{
    if (f->flag & WR && --f->cnt >= 0) return *f->ptr++ = (uint8_t)c; f->cnt = 0; if (!writable(f)) return -1; buffer(f); if (f->flag & NBF) { uint8_t b = (uint8_t)c; f->ptr = f->base; if (put(f, &b, 1)) { f->flag |= BAD; return -1; } return b; }
    int64_t n = f->ptr - f->base; f->ptr = f->base; if (n > 0 && put(f, f->base, n)) { f->flag |= BAD; return -1; } f->cnt = f->bufsiz - 1; return *f->ptr++ = (uint8_t)c;
}
static size_t write_(const void *p, size_t n, iob *f)
{
    const uint8_t *s = p; size_t left = n; while (left) {
        if (f->flag & WR && f->cnt > 0 && !(f->flag & NBF)) { size_t k = (size_t)f->cnt < left ? (size_t)f->cnt : left; memcpy(f->ptr, s, k); f->ptr += k; f->cnt -= (int)k; s += k; left -= k; continue; }
        if (left >= 4096 || f->flag & NBF) { if (!writable(f)) return n - left; if (f->base && f->ptr > f->base && !(f->flag & NBF)) { int e = put(f, f->base, f->ptr - f->base); f->ptr = f->base; f->cnt = 0; if (e) { f->flag |= BAD; return n - left; } } if (put(f, s, left)) { f->flag |= BAD; return n - left; } return n; }
        if (putc_(*s, f) < 0) return n - left; s++; left--;
    }
    return n;
}
static size_t read_(void *p, size_t n, iob *f)
{
    uint8_t *d = p; ext *x = of(f); size_t left = n; while (left) {
        if (f->flag & RD && f->cnt > 0) { size_t k = (size_t)f->cnt < left ? (size_t)f->cnt : left; memcpy(d, f->ptr, k); f->ptr += k; f->cnt -= (int)k; d += k; left -= k; continue; }
        if (left >= 4096 && !x->text && x->f && f->flag & (RD | RW) && !(f->flag & WR)) { f->flag |= RD; f->ptr = f->base; f->cnt = 0; int64_t r = f4_file_read(x->f, d, left, x->pos); if (r < 0) { f->flag |= BAD; ERR(f4_errno_of((int)-r)); break; } x->pos += r; left -= r; if (left) f->flag |= AT_EOF; break; }
        if (fill(f)) break;
    }
    return n - left;
}
static int64_t tell(iob *f)
{
    ext *x = of(f); if (f->cnt < 0) f->cnt = 0; if (x->console) return -1; if (!f->base || !(f->flag & (RD | WR))) return x->pos;
    if (f->flag & WR) { int64_t n = f->ptr - f->base; if (x->text) for (uint8_t *p = f->base; p < f->ptr; p++) n += *p == '\n'; int64_t at = x->pos; if (x->append && n) { int64_t s = f4_file_size(x->f); if (s >= 0) at = s; } return at + n; }
    if (!f->cnt) return x->pos; if (!x->text || !x->raw) return x->pos - f->cnt; int64_t want = f->ptr - f->base; int i = 0; for (; want > 0 && i < x->raw_n; i++) if (!(x->raw[i] == '\r' && i + 1 < x->raw_n && x->raw[i + 1] == '\n')) want--; return x->raw_at + i;
}
static int seek(iob *f, int64_t by, int from)
{
    ext *x = of(f); if (from < 0 || from > 2) { ERR(EINVAL_); return -1; } if (x->console || !x->f) { ERR(EBADF_); return -1; } int64_t to = by; if (from == 1) to += tell(f); f->flag &= ~AT_EOF;
    if ((f->flag & (RD | WR)) == RD && f->base && !x->text && from < 2 && !(f->flag & (NBF | RW))) { int64_t end = x->pos, begin = end - f->cnt - (f->ptr - f->base); if (to >= begin && to <= end) { f->ptr = f->base + (to - begin); f->cnt = (int)(end - to); return 0; } }   // it is in the buffer
    if (from == 2 && f->flag & WR) flush(f); if (from == 2) to += f4_file_size(x->f); if (to < 0) { ERR(EINVAL_); return -1; } flush(f); if (f->flag & RW) f->flag &= ~(RD | WR); x->pos = to; return 0;
}

// ---- opening and closing
extern int v__fmode;
static iob *opened(const char *u8, const char *mode, int share, iob *into)   // share: Microsoft's _SH_ values; into: for freopen
{
    pthread_once(&once, start); while (*mode == ' ') mode++; char m = *mode++; uint32_t access, how, e; int text = -1, flag, plus = 0, del = 0; if (m != 'r' && m != 'w' && m != 'a') { f4_bad_parameter("fopen (mode)"); ERR(EINVAL_); return NULL; }
    for (; *mode && *mode != ','; mode++) switch (*mode) { case '+': plus = 1; break; case 'b': if (text < 0) text = 0; break; case 't': if (text < 0) text = 1; break; case 'D': del = 1; break; case 'c': case 'n': case 'S': case 'R': case 'T': case 'N': case ' ': break; default: f4_bad_parameter("fopen (mode)"); ERR(EINVAL_); return NULL; }
    if (text < 0) text = v__fmode != 0x8000; access = plus ? 0xc0000000u : m == 'r' ? 0x80000000u : 0x40000000u; how = m == 'r' ? 3 : m == 'w' ? 2 : 4; flag = plus ? RW : m == 'r' ? RD : WR;
    uint32_t sh = share == 0x10 ? 0 : share == 0x20 ? 1 : share == 0x30 ? 2 : share == 0x80 ? (access == 0x80000000u ? 1 : 0) : 3; f4_file *h = f4_file_open(u8, access, sh, how, (del ? 0x04000000u : 0) | 0x80, &e); if (!h) { ERR(f4_errno_of(e)); f4_set_error(e); return NULL; }
    iob *f = into; ext *x; if (!f) { f = calloc(1, sizeof *f + sizeof *x); if (!f) { f4_obj_unref((f4_obj *)h); ERR(12); return NULL; } x = of(f); mutex(x); f->file = 3; x->io = f; pthread_mutex_lock(&list); x->next = open_; if (open_) open_->prev = x; open_ = x; pthread_mutex_unlock(&list); } else x = of(f);
    f->flag = flag; f->ptr = f->base = NULL; f->cnt = 0; x->f = h; x->pos = 0; x->text = text; x->append = m == 'a'; x->console = 0; return f;
}
static int shut(iob *f) { ext *x = of(f); int r = 0; if (f->flag & (RD | WR | RW)) { r = flush(f); if (f->flag & MYBUF) free(f->base); free(x->raw); x->raw = NULL; if (x->f) f4_obj_unref((f4_obj *)x->f); x->f = NULL; f->flag = 0; f->base = f->ptr = NULL; f->cnt = 0; } else r = -1; return r; }
#define U8_A(n) char u_[F4_PATH]; f4_from_ansi(u_, sizeof u_, n)
#define U8_W(n) char u_[F4_PATH]; f4_from_wide(u_, sizeof u_, n)
API iob *w__fsopen(const char *n, const char *m, int share) { if (!n || !m || !*m) { f4_bad_parameter("fopen"); ERR(EINVAL_); return NULL; } if (!*n) { ERR(EINVAL_); return NULL; } U8_A(n); return opened(u_, m, share, NULL); }
API iob *w_fopen(const char *n, const char *m) { return w__fsopen(n, m, 0x40); }
API int w_fopen_s(iob **f, const char *n, const char *m) { if (!f) { f4_bad_parameter("fopen_s"); return ERR(EINVAL_); } *f = w__fsopen(n, m, 0x80); return *f ? 0 : err_; }
iob *f4_wfsopen(const wch *n, const wch *m, int share) { char t[32]; if (!n || !m || !*m) { f4_bad_parameter("_wfopen"); ERR(EINVAL_); return NULL; } if (!*n) { ERR(EINVAL_); return NULL; } f4_from_wide(t, sizeof t, m); U8_W(n); return opened(u_, t, share, NULL); }
API iob *w__wfopen(const wch *n, const wch *m) { return f4_wfsopen(n, m, 0x40); }
API int w__wfopen_s(iob **f, const wch *n, const wch *m) { if (!f) { f4_bad_parameter("_wfopen_s"); return ERR(EINVAL_); } *f = f4_wfsopen(n, m, 0x80); return *f ? 0 : err_; }
API int w_fclose(iob *f)
{
    if (!f) { f4_bad_parameter("fclose"); ERR(EINVAL_); return -1; } w__lock_file(f); ext *x = of(f); int r = shut(f); w__unlock_file(f); if (f >= std_ && f < std_ + 20) return r;
    pthread_mutex_lock(&list); if (x->prev) x->prev->next = x->next; else open_ = x->next; if (x->next) x->next->prev = x->prev; pthread_mutex_unlock(&list); pthread_mutex_destroy(&x->lock); free(f); return r;
}
API int w_freopen_s(iob **out, const char *n, const char *m, iob *f) { if (!out) return ERR(EINVAL_); *out = NULL; if (!f || !m) { f4_bad_parameter("freopen_s"); return ERR(EINVAL_); } w__lock_file(f); shut(f); if (n) { U8_A(n); *out = opened(u_, m, 0x80, f); } else ERR(EINVAL_); w__unlock_file(f); return *out ? 0 : err_; }
API int w_fflush(iob *f)
{
    if (f) LOCKED(f, f->flag & WR ? flush(f) : 0); pthread_once(&once, start); for (int i = 1; i < 3; i++) { w__lock_file(&std_[i]); if (std_[i].flag & WR) flush(&std_[i]); w__unlock_file(&std_[i]); }
    int r = 0; pthread_mutex_lock(&list); for (ext *x = open_; x; x = x->next) if (!pthread_mutex_trylock(&x->lock)) { if (x->io->flag & WR && flush(x->io)) r = -1; pthread_mutex_unlock(&x->lock); } pthread_mutex_unlock(&list); return r;
}
void f4_stdio_end(void) { w_fflush(NULL); f4_ini_flush(NULL); }   // to be called when the game ends
API int w_setvbuf(iob *f, char *b, int mode, size_t n)
{
    if (!f || (mode != 4 && mode != 0 && mode != 0x40) || (mode != 4 && (n < 2 || n > 0x7fffffff))) { f4_bad_parameter("setvbuf"); ERR(EINVAL_); return -1; } w__lock_file(f); ext *x = of(f); int64_t at = f->flag & RD && f->cnt > 0 ? tell(f) : -1; flush(f); if (at >= 0) x->pos = at; if (f->flag & MYBUF) free(f->base); f->flag &= ~(NBF | MYBUF | USERBUF | SETV); free(x->raw); x->raw = NULL;
    if (mode == 4) { f->flag |= NBF; f->base = (uint8_t *)&f->charbuf; f->bufsiz = 2; } else { n &= ~(size_t)1; if (!b) { b = malloc(n); f->flag |= MYBUF | SETV; } else f->flag |= USERBUF | SETV; f->base = (uint8_t *)b; f->bufsiz = (int)n; } f->ptr = f->base; f->cnt = 0; w__unlock_file(f); return b || mode == 4 ? 0 : -1;
}

// ---- reading and writing
API int w_fgetc(iob *f) { if (!f) { f4_bad_parameter("fgetc"); ERR(EINVAL_); return -1; } LOCKED(f, getc_(f)); }
API int w_fputc(int c, iob *f) { if (!f) { f4_bad_parameter("fputc"); ERR(EINVAL_); return -1; } LOCKED(f, putc_(c, f)); }
API int w_ungetc(int c, iob *f)
{
    if (!f || c == -1) return -1; w__lock_file(f); int r = -1; if (f->flag & RD || (f->flag & RW && !(f->flag & WR))) {
        buffer(f); if (f->ptr == f->base && f->cnt) goto out; if (f->ptr == f->base) { f->ptr++; ext *x = of(f); if (x->raw) x->raw_n = 1, x->raw[0] = (uint8_t)c, x->raw_at = x->pos - 1; }
        *--f->ptr = (uint8_t)c; f->cnt++; f->flag &= ~AT_EOF; f->flag |= RD; r = (uint8_t)c; }
out: w__unlock_file(f); return r;
}
API size_t w_fread(void *p, size_t size, size_t n, iob *f) { if (!size || !n) return 0; if (!p || !f) { f4_bad_parameter("fread"); ERR(EINVAL_); return 0; } LOCKED(f, read_(p, size * n, f) / size); }
API size_t w_fwrite(const void *p, size_t size, size_t n, iob *f) { if (!size || !n) return 0; if (!p || !f) { f4_bad_parameter("fwrite"); ERR(EINVAL_); return 0; } LOCKED(f, write_(p, size * n, f) / size); }
API char *w_fgets(char *b, int n, iob *f) { if (!b || !f || n < 0) { f4_bad_parameter("fgets"); ERR(EINVAL_); return NULL; } if (!n) return NULL; w__lock_file(f); char *p = b; int c = 0; while (--n) { if ((c = getc_(f)) < 0) break; *p++ = (char)c; if (c == '\n') break; } if (c < 0 && p == b) b = NULL; else *p = 0; w__unlock_file(f); return b; }
API int w_fputs(const char *s, iob *f) { size_t n = strlen(s); LOCKED(f, write_(s, n, f) == n ? 0 : -1); }
API int w_puts(const char *s) { iob *f = w___iob_func() + 1; w__lock_file(f); size_t n = strlen(s); int r = write_(s, n, f) == n && putc_('\n', f) >= 0 ? 0 : -1; w__unlock_file(f); return r; }
API int w_putchar(int c) { return w_fputc(c, w___iob_func() + 1); }
int f4ptc(int c, iob *f) { return w_fputc(c, f); }   // these four: clang calls them by itself in place of others (names.py)
int f4pts(const char *s, iob *f) { return w_fputs(s, f); }
int f4ps(const char *s) { return w_puts(s); }
int f4pchar(int c) { return w_putchar(c); }
static void to_file(f4_sink *s, const char *t, size_t n) { if (write_(t, n, s->to) != n) s->failed = 1; }
API int w_vfprintf(iob *f, const char *fmt, const char *va) { if (!f || !fmt) { f4_bad_parameter("fprintf"); ERR(EINVAL_); return -1; } char b[1024]; f4_sink s = {b, b + sizeof b}; s.base = b; s.flush = to_file; s.to = f; w__lock_file(f); int r = f4_vformat(&s, fmt, 0, va); if (s.failed && r >= 0) r = -1; w__unlock_file(f); return r; }
API int w_vprintf(const char *fmt, const char *va) { return w_vfprintf(w___iob_func() + 1, fmt, va); }
API int w_fprintf(void); F4_VARIADIC(fprintf, 2, w_vfprintf)
API int w_printf(void); F4_VARIADIC(printf, 1, w_vprintf)
static int next_of(f4_source *s) { return getc_(s->from); }
static void back_of(f4_source *s, int c) { iob *f = s->from; if (f->ptr > f->base) { *--f->ptr = (uint8_t)c; f->cnt++; f->flag &= ~AT_EOF; } }
int f4_vfscanf_s(iob *f, const char *fmt, const char *va) { if (!f || !fmt) { f4_bad_parameter("fscanf_s"); ERR(EINVAL_); return -1; } f4_source s = {next_of, back_of}; s.from = f; LOCKED(f, f4_vscan(&s, fmt, 0, 1, va)); }
API int w_fscanf_s(void); F4_VARIADIC(fscanf_s, 2, f4_vfscanf_s)
API int w__fseeki64(iob *f, int64_t by, int from) { if (!f) { f4_bad_parameter("fseek"); ERR(EINVAL_); return -1; } LOCKED(f, seek(f, by, from)); }
API int w_fseek(iob *f, int32_t by, int from) { return w__fseeki64(f, by, from); }
API int32_t w_ftell(iob *f) { if (!f) { f4_bad_parameter("ftell"); ERR(EINVAL_); return -1; } w__lock_file(f); int64_t n = tell(f); w__unlock_file(f); if (n > 0x7fffffff) { ERR(EINVAL_); return -1; } return (int32_t)n; }
API int w_fgetpos(iob *f, int64_t *p) { if (!f || !p) { ERR(EINVAL_); return -1; } w__lock_file(f); *p = tell(f); w__unlock_file(f); return *p < 0 ? -1 : 0; }
API int w_fsetpos(iob *f, const int64_t *p) { if (!f || !p) { ERR(EINVAL_); return -1; } return w__fseeki64(f, *p, 0); }
API void w_rewind(iob *f) { if (!f) return; w__lock_file(f); seek(f, 0, 0); f->flag &= ~(BAD | AT_EOF); w__unlock_file(f); }
API int w_feof(iob *f) { return f ? f->flag & AT_EOF : 0; }
API int w_ferror(iob *f) { return f ? f->flag & BAD : 0; }
API void w_clearerr(iob *f) { if (f) f->flag &= ~(BAD | AT_EOF); }

// ---- names of files
extern int w_CreateDirectoryA(const char *, void *), w_DeleteFileA(const char *), w_MoveFileA(const char *, const char *), f4_remove_dir(const char *), f4_name_info(const char *, f4_info *), f4_name_info_w(const wch *, f4_info *); extern uint32_t w_GetLastError(void), w_GetFileAttributesA(const char *);
static int done(int ok) { if (ok) return 0; ERR(f4_errno_of(w_GetLastError())); return -1; }
API int w__mkdir(const char *n) { return done(w_CreateDirectoryA(n, NULL)); }
API int w__rmdir(const char *n) { return done(f4_remove_dir(n)); }
API int w_remove(const char *n) { return done(w_DeleteFileA(n)); }
API int w_rename(const char *a, const char *b) { return done(w_MoveFileA(a, b)); }
API int w__access(const char *n, int mode) { if (!n || mode & ~6) { f4_bad_parameter("_access"); ERR(EINVAL_); return -1; } uint32_t a = w_GetFileAttributesA(n); if (a == ~0u) return done(0); if (a & 1 && !(a & 0x10) && mode & 2) { ERR(13); return -1; } return 0; }
static int stat_(int ok, const char *n, size_t len, void *out, int big, const f4_info *i)
{
    memset(out, 0, big ? 56 : 48); int root = len == 3 && n[1] == ':'; if (!ok || (len && (n[len - 1] == '\\' || n[len - 1] == '/') && !root) || strpbrk(n, "*?")) { ERR(ENOENT_); return -1; }
    uint16_t m = i->dir ? 0040111 : 0100000; const char *e = strrchr(n, '.'); if (!i->dir && e && (!strcasecmp(e, ".exe") || !strcasecmp(e, ".cmd") || !strcasecmp(e, ".bat") || !strcasecmp(e, ".com"))) m |= 0111; m |= i->readonly ? 0444 : 0666; uint8_t *o = out; uint32_t dev = 2; int16_t one = 1; memcpy(o, &dev, 4); memcpy(o + 6, &m, 2); memcpy(o + 8, &one, 2); memcpy(o + 16, &dev, 4);
    int64_t t[3] = {i->used, i->changed, i->made}; for (int k = 0; k < 3; k++) t[k] = (t[k] - F4_EPOCH) / 10000000; if (big) { memcpy(o + 24, &i->size, 8); memcpy(o + 32, t, 24); } else { if (i->size > 0x7fffffff) { ERR(132); return -1; } int32_t s = (int32_t)i->size; memcpy(o + 20, &s, 4); memcpy(o + 24, t, 24); } return 0;
}
API int w__stat64i32(const char *n, void *out) { f4_info i; if (!n || !out) { f4_bad_parameter("_stat"); ERR(EINVAL_); return -1; } return stat_(f4_name_info(n, &i), n, strlen(n), out, 0, &i); }
API int w__wstat64(const wch *n, void *out) { f4_info i; if (!n || !out) { f4_bad_parameter("_wstat"); ERR(EINVAL_); return -1; } U8_W(n); return stat_(f4_name_info_w(n, &i), u_, strlen(u_), out, 1, &i); }
API char *w__getcwd(char *b, int n) { const char *d = F4_GAME_DIR; int k = (int)strlen(d) + 1; if (b && n <= 0) { ERR(EINVAL_); return NULL; } if (!b) { b = malloc(n > k ? n : k); if (!b) { ERR(12); return NULL; } } else if (n < k) { ERR(34); return NULL; } memcpy(b, d, k); return b; }
API int w__splitpath_s(const char *p, char *drive, size_t dn, char *dir, size_t rn, char *name, size_t nn, char *ext_, size_t en)
{
    int bad = !p || (!drive != !dn) || (!dir != !rn) || (!name != !nn) || (!ext_ != !en), over = 0; const char *q = p; if (bad) goto invalid;
#define PART(d, n, s, k) do { size_t k_ = (k); if (d) { if ((n) <= k_) { over = 1; goto out; } memcpy(d, s, k_); (d)[k_] = 0; } } while (0)
    if (p[0] && p[1] == ':') { PART(drive, dn, p, 2); q = p + 2; } else if (drive) *drive = 0;
    const char *slash = NULL, *dot = NULL, *e = q; for (; *e; e++) { if (*e == '/' || *e == '\\') slash = e + 1; else if (*e == '.') dot = e; } if (slash) { PART(dir, rn, q, slash - q); q = slash; } else if (dir) *dir = 0;
    if (dot && dot >= q) { PART(name, nn, q, dot - q); PART(ext_, en, dot, e - dot); } else { PART(name, nn, q, e - q); if (ext_) *ext_ = 0; }
out: if (!over) return 0; if (drive) *drive = 0; if (dir) *dir = 0; if (name) *name = 0; if (ext_) *ext_ = 0; return ERR(34);
invalid: if (drive && dn) *drive = 0; if (dir && rn) *dir = 0; if (name && nn) *name = 0; if (ext_ && en) *ext_ = 0; f4_bad_parameter("_splitpath_s"); return ERR(EINVAL_);
}
API int w__makepath_s(char *o, size_t n, const char *drive, const char *dir, const char *name, const char *ext_)
{
    if (!o || !n) { f4_bad_parameter("_makepath_s"); return ERR(EINVAL_); } char *p = o; size_t left = n;
#define ONE(c) do { if (!--left) goto full; *p++ = (c); } while (0)
    if (drive && *drive) { ONE(*drive); ONE(':'); } if (dir && *dir) { const char *s = dir; while (*s) ONE(*s++); if (s[-1] != '/' && s[-1] != '\\') ONE('\\'); } if (name) while (*name) ONE(*name++); if (ext_) { if (*ext_ && *ext_ != '.') ONE('.'); while (*ext_) ONE(*ext_++); } *p = 0; return 0;
full: *o = 0; return ERR(34);
}
static int temp_name(char *b, size_t n, const char *dir, const char *prefix) { static uint32_t k; if (!k) k = (uint32_t)time(NULL); for (int i = 0; i < 10000; i++) { snprintf(b, n, "%s\\%s%x", dir, prefix, __atomic_add_fetch(&k, 1, __ATOMIC_SEQ_CST)); if (w_GetFileAttributesA(b) == ~0u) return 0; } return ERR(17); }
API int w_tmpnam_s(char *b, size_t n) { if (!b) return ERR(EINVAL_); char t[64]; int e = temp_name(t, sizeof t, "C:\\Temp", "s"); if (e) { *b = 0; return e; } if (strlen(t) >= n) { if (n) *b = 0; return ERR(34); } strcpy(b, t); return 0; }
API char *w__tempnam(const char *dir, const char *prefix) { char *b = malloc(F4_PATH); if (!b) return NULL; uint32_t a = dir ? w_GetFileAttributesA(dir) : ~0u; if (temp_name(b, F4_PATH, a != ~0u && a & 0x10 ? dir : "C:\\Temp", prefix ? prefix : "")) { free(b); return NULL; } return b; }
API iob *w__popen(const char *cmd, const char *mode) { ERR(ENOENT_); return NULL; }   // STUB: there are no other programs; only Lua's io library asks
API int w__pclose(iob *f) { ERR(EBADF_); return -1; }                                // STUB: as above
API int w_system(const char *cmd) { if (!cmd) return 0; ERR(ENOENT_); return -1; }     // STUB: as above; "there is no command interpreter"
API int w__dupenv_s(char **out, size_t *n, const char *name) { if (n) *n = 0; if (!out || !name) { f4_bad_parameter("_dupenv_s"); return ERR(EINVAL_); } *out = NULL; return 0; }   // no variable is set
static const char *const texts[43] = {"No error", "Operation not permitted", "No such file or directory", "No such process", "Interrupted function call", "Input/output error", "No such device or address", "Arg list too long", "Exec format error", "Bad file descriptor", "No child processes", "Resource temporarily unavailable", "Not enough space", "Permission denied", "Bad address", "Unknown error", "Resource device", "File exists", "Improper link", "No such device", "Not a directory", "Is a directory", "Invalid argument", "Too many open files in system", "Too many open files", "Inappropriate I/O control operation", "Unknown error", "File too large", "No space left on device", "Invalid seek", "Read-only file system", "Too many links", "Broken pipe", "Domain error", "Result too large", "Unknown error", "Resource deadlock avoided", "Unknown error", "Filename too long", "No locks available", "Function not implemented", "Directory not empty", "Illegal byte sequence"};
const char *f4_strerror(int e) { return e >= 0 && e < 43 ? texts[e] : "Unknown error"; }
API int w_strerror_s(char *b, size_t n, int e) { if (!b || !n) { f4_bad_parameter("strerror_s"); return ERR(EINVAL_); } const char *t = f4_strerror(e); size_t k = strlen(t); if (k >= n) k = n - 1; memcpy(b, t, k); b[k] = 0; return 0; }

// Another file may have these; then they win.
#pragma weak w__wassert
#pragma weak w__invalid_parameter_noinfo_noreturn
API void w__wassert(const wch *what, const wch *file, uint32_t line) { char a[512], b[512]; f4_from_wide(a, sizeof a, what); f4_from_wide(b, sizeof b, file); f4_log("Assertion failed: %s, file %s, line %u\n", a, b, line); f4_stop(); }
API void w__invalid_parameter_noinfo_noreturn(void) { f4_log("a C library function was given arguments Windows does not accept (from %p)\n", __builtin_return_address(0)); f4_stop(); }
