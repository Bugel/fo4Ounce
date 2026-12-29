// Windows paths on this machine. The game sees two folders on a drive C: its own (C:\Fallout4, also the current one) and the player's (C:\Users\Player, with
// Documents and AppData in it); whatever else it names on C: ends up in the player's root under "Drive C". Names are found whatever their case.
// Below that: the file calls of Linux, and those of the Switch's own file system service, which reads at a place without a shared position.
#define _GNU_SOURCE
#include "f4_fs.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifndef __SWITCH__
#include <sys/statvfs.h>
#endif
static char roots[2][512]; static size_t rootn[2]; static pthread_once_t once = PTHREAD_ONCE_INIT; volatile uint32_t f4_write_count = 1;
static void set_root(int i, const char *p) { snprintf(roots[i], sizeof roots[i], "%s", p); rootn[i] = strlen(roots[i]); while (rootn[i] > 1 && roots[i][rootn[i] - 1] == '/') roots[i][--rootn[i]] = 0; }
static void make_all(const char *host) { char t[F4_PATH]; snprintf(t, sizeof t, "%s", host); for (char *p = strchr(t, '/'); p && (p = strchr(p + 1, '/')); ) { *p = 0; f4_os_mkdir(t); *p = '/'; } f4_os_mkdir(t); }
static void user_folders(void) { static const char *const d[] = {"Documents", "AppData/Local", "AppData/Roaming", "Drive C/Temp", "Drive C/Windows/System32"}; char t[F4_PATH]; for (int i = 0; i < 5; i++) { snprintf(t, sizeof t, "%s/%s", roots[1], d[i]); make_all(t); } }
static void defaults(void)
{
#ifdef __SWITCH__
    const char *g = "sdmc:/switch/fo4", *u = "sdmc:/switch/fo4/user";
#else
    const char *g = getenv("F4_GAME"), *u = getenv("F4_USER"); if (!g) g = "."; if (!u) u = "./user";
#endif
    if (!rootn[0]) set_root(0, g); if (!rootn[1]) set_root(1, u); user_folders();
}
void f4_roots(const char *game, const char *user) { set_root(0, game); set_root(1, user); pthread_once(&once, defaults); }

// ---- text: Windows-1252 and UTF-16 to UTF-8 and back
static const uint16_t high[32] = {0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x8d, 0x17d, 0x8f, 0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178};
static size_t enc(char *o, unsigned c) { if (c < 0x80) { o[0] = c; return 1; } if (c < 0x800) { o[0] = 0xc0 | c >> 6; o[1] = 0x80 | (c & 63); return 2; } if (c < 0x10000) { o[0] = 0xe0 | c >> 12; o[1] = 0x80 | (c >> 6 & 63); o[2] = 0x80 | (c & 63); return 3; } o[0] = 0xf0 | c >> 18; o[1] = 0x80 | (c >> 12 & 63); o[2] = 0x80 | (c >> 6 & 63); o[3] = 0x80 | (c & 63); return 4; }
static unsigned dec(const char **p) { const uint8_t *s = (const uint8_t *)*p; unsigned c = *s++; int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (n) { c &= 63 >> n; while (n-- && (*s & 0xc0) == 0x80) c = c << 6 | (*s++ & 63); } *p = (const char *)s; return c; }
size_t f4_from_ansi(char *u, size_t room, const char *a) { size_t n = 0; char t[4]; for (; *a; a++) { unsigned c = (uint8_t)*a; if (c >= 0x80 && c < 0xa0) c = high[c - 0x80]; size_t k = enc(t, c); if (n + k >= room) break; memcpy(u + n, t, k); n += k; } u[n] = 0; return n; }
size_t f4_from_wide(char *u, size_t room, const wch *w) { size_t n = 0; char t[4]; for (; *w; w++) { unsigned c = *w; if (c >= 0xd800 && c < 0xdc00 && w[1] >= 0xdc00 && w[1] < 0xe000) c = 0x10000 + ((c - 0xd800) << 10) + (*++w - 0xdc00); size_t k = enc(t, c); if (n + k >= room) break; memcpy(u + n, t, k); n += k; } u[n] = 0; return n; }
size_t f4_to_ansi(char *a, size_t room, const char *u) { size_t n = 0; while (*u) { unsigned c = dec(&u), b = c < 0x80 || (c >= 0xa0 && c < 256) ? c : '?'; if (b == '?' && c != '?') for (int i = 0; i < 32; i++) if (high[i] == c) b = 0x80 + i; if (n + 1 < room) a[n] = (char)b, a[n + 1] = 0; n++; } if (room && (!n || n >= room)) a[0] = 0; return n; }
size_t f4_to_wide(wch *w, size_t room, const char *u) { size_t n = 0; while (*u) { unsigned c = dec(&u); wch t[2]; int k = 1; if (c >= 0x10000) { c -= 0x10000; t[0] = 0xd800 | c >> 10; t[1] = 0xdc00 | (c & 1023); k = 2; } else t[0] = c; for (int i = 0; i < k; i++, n++) if (n + 1 < room) w[n] = t[i], w[n + 1] = 0; } if (room && (!n || n >= room)) w[0] = 0; return n; }
static unsigned upper(unsigned c) { return (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7) ? c - 32 : c; }
static int order(const char *a, const char *b) { for (;;) { while (*a && *a == *b && !(*a & 0x80)) a++, b++; if (!*a || !*b) return (uint8_t)*a - (uint8_t)*b; unsigned c = upper(dec(&a)), d = upper(dec(&b)); if (c != d) return c < d ? -1 : 1; } }
int f4_same(const char *a, const char *b) { return !order(a, b); }

// ---- the path
int f4_full(const char *u, char full[F4_PATH])
{
    const char *p = u; size_t n; if (!u || !*u) return E_PATH;
#define SEP(c) ((c) == '\\' || (c) == '/')
    if (SEP(p[0]) && SEP(p[1]) && (p[2] == '?' || p[2] == '.') && SEP(p[3])) p += 4; else if (SEP(p[0]) && SEP(p[1])) return E_PATH;   // no network here
    if (((p[0] | 32) >= 'a' && (p[0] | 32) <= 'z') && p[1] == ':') { if ((p[0] | 32) != 'c') return E_PATH; p += 2; if (SEP(*p)) strcpy(full, "C:"), n = 2; else strcpy(full, F4_GAME_DIR), n = strlen(full); }
    else if (SEP(*p)) strcpy(full, "C:"), n = 2; else strcpy(full, F4_GAME_DIR), n = strlen(full);
    while (*p) {
        while (SEP(*p)) p++; const char *q = p; while (*q && !SEP(*q)) { if ((uint8_t)*q < 32 || strchr("<>|\"*?:", *q)) return E_NAME; q++; }
        size_t k = q - p; if (k == 1 && *p == '.') { p = q; continue; } if (k == 2 && p[0] == '.' && p[1] == '.') { while (n > 2 && full[n - 1] != '\\') n--; if (n > 2) n--; full[n] = 0; p = q; continue; }
        while (k && (p[k - 1] == '.' || p[k - 1] == ' ')) k--; if (k) { if (n + k + 2 > F4_PATH) return E_PATH; full[n++] = '\\'; memcpy(full + n, p, k); n += k; full[n] = 0; } p = q;
    }
    if (n == 2) strcpy(full, "C:\\"); return 0;
}
static const char *under(const char *full, const char *dir) { size_t n = strlen(dir); char t[64]; if (strlen(full) < n) return NULL; memcpy(t, full, n); t[n] = 0; return f4_same(t, dir) && (!full[n] || full[n] == '\\') ? full + n : NULL; }
#ifndef __SWITCH__
typedef struct dirc { struct dirc *next; char *path; int64_t stamp; char **names; int n; } dirc; static dirc *dirs[256]; static pthread_mutex_t dir_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned hash(const char *s) { unsigned h = 5381; while (*s) h = h * 33 + (uint8_t)*s++; return h & 255; }
static int by_name(const void *a, const void *b) { return order(*(char *const *)a, *(char *const *)b); }
static int find_name(const char *dir, const char *name, char *out)   // the real spelling of name in dir
{
    struct stat st; if (stat(dir, &st)) return 0; int64_t stamp = st.st_mtim.tv_sec * 1000000000ll + st.st_mtim.tv_nsec; int found = 0; pthread_mutex_lock(&dir_lock);
    dirc *d = dirs[hash(dir)]; while (d && strcmp(d->path, dir)) d = d->next;
    if (!d) { d = calloc(1, sizeof *d); d->path = strdup(dir); d->next = dirs[hash(dir)]; dirs[hash(dir)] = d; d->stamp = -1; }
    if (d->stamp != stamp) {
        for (int i = 0; i < d->n; i++) free(d->names[i]); d->n = 0; int room = 0; DIR *o = opendir(dir); struct dirent *e; free(d->names); d->names = NULL;
        while (o && (e = readdir(o))) { if (d->n == room) d->names = realloc(d->names, (room = room ? room * 2 : 32) * sizeof(char *)); d->names[d->n++] = strdup(e->d_name); } if (o) closedir(o);
        qsort(d->names, d->n, sizeof(char *), by_name); d->stamp = stamp;
    }
    int l = 0, h = d->n; while (l < h) { int m = (l + h) / 2; if (order(d->names[m], name) < 0) l = m + 1; else h = m; } if (l < d->n && !order(d->names[l], name)) strcpy(out, d->names[l]), found = 1;
    pthread_mutex_unlock(&dir_lock); return found;
}
void f4_names_changed(const char *host) { char t[F4_PATH]; snprintf(t, sizeof t, "%s", host); char *s = strrchr(t, '/'); if (s) *s = 0; pthread_mutex_lock(&dir_lock); for (dirc *d = dirs[hash(t)]; d; d = d->next) if (!strcmp(d->path, t)) d->stamp = -1; pthread_mutex_unlock(&dir_lock); f4_write_count++; }
#else
void f4_names_changed(const char *host) { __atomic_add_fetch(&f4_write_count, 1, __ATOMIC_SEQ_CST); }
#endif
int f4_host(const char *full, char host[F4_PATH])
{
    pthread_once(&once, defaults); const char *r; int k = 0; size_t n;
    if ((r = under(full, F4_GAME_DIR))) n = snprintf(host, F4_PATH, "%s", roots[0]); else if ((r = under(full, F4_USER_DIR))) n = snprintf(host, F4_PATH, "%s", roots[1]), k = 1; else { r = full + 2; k = 1; n = snprintf(host, F4_PATH, "%s/Drive C", roots[1]); }
    size_t base = n; for (; *r && n + 1 < F4_PATH; r++) host[n++] = *r == '\\' ? '/' : *r; while (n > base && host[n - 1] == '/') n--; host[n] = 0; (void)k;
#ifndef __SWITCH__
    struct stat st; if (n == base || !lstat(host, &st)) return 0;
    char t[F4_PATH], name[F4_PATH], real_[300]; strcpy(t, host); size_t at = base; host[at] = 0;
    for (char *p = t + base + 1; ; ) {   // part by part
        char *e = strchrnul(p, '/'); size_t l = e - p; memcpy(name, p, l); name[l] = 0; const char *use = name; if (l < 256 && find_name(host, name, real_)) use = real_; else { if (at + 1 + strlen(p) < F4_PATH) sprintf(host + at, "/%s", p); return 0; }
        size_t u = strlen(use); if (at + u + 2 > F4_PATH) return E_PATH; at += sprintf(host + at, "/%s", use); if (!*e) break; p = e + 1;
    }
#endif
    return 0;
}

// ---- the machine's own calls
#ifndef __SWITCH__
static int why(const char *host) { int e = errno; if (e == ENOENT || e == ENOTDIR) { char t[F4_PATH]; struct stat st; snprintf(t, sizeof t, "%s", host); char *s = strrchr(t, '/'); if (s) *s = 0; return s && stat(t, &st) ? E_PATH : E_FILE; } return e == EEXIST ? E_ALREADY : e == EACCES || e == EPERM || e == EISDIR || e == EROFS ? E_DENIED : e == ENOTEMPTY ? E_NOTEMPTY : e == ENOSPC ? E_FULL : e == EMFILE ? 4 : E_IO; }
static int64_t stamp(struct timespec t) { return t.tv_sec * 10000000ll + t.tv_nsec / 100 + F4_EPOCH; }
int f4_os_info(const char *host, f4_info *i, int what) { struct stat s; if (stat(host, &s)) return why(host); i->size = S_ISDIR(s.st_mode) ? 0 : s.st_size; i->changed = stamp(s.st_mtim); i->used = stamp(s.st_atim); i->made = stamp(s.st_ctim); if (i->made > i->changed) i->made = i->changed; i->id = s.st_ino; i->dir = S_ISDIR(s.st_mode); i->readonly = !i->dir && !(s.st_mode & 0222); return 0; }
int f4_os_open(const char *host, int write, f4_native_file *f) { f->write = write; f->fd = open(host, (write ? O_RDWR : O_RDONLY) | O_CLOEXEC); if (f->fd < 0) return why(host); return 0; }
int f4_os_create(const char *host) { int d = open(host, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644); if (d < 0) { int e = why(host); return e == E_ALREADY ? E_EXISTS : e; } close(d); f4_names_changed(host); return 0; }
void f4_os_close(f4_native_file *f) { close(f->fd); f->fd = -1; }
int64_t f4_os_read(f4_native_file *f, void *to, int64_t n, int64_t at) { int64_t done = 0; while (done < n) { ssize_t k = pread(f->fd, (char *)to + done, n - done, at + done); if (k < 0) { if (errno == EINTR) continue; return done ? done : -E_IO; } if (!k) break; done += k; } return done; }
int64_t f4_os_write(f4_native_file *f, const void *from, int64_t n, int64_t at) { int64_t done = 0; while (done < n) { ssize_t k = pwrite(f->fd, (const char *)from + done, n - done, at + done); if (k < 0) { if (errno == EINTR) continue; return errno == ENOSPC ? -E_FULL : -E_IO; } done += k; } return done; }
int64_t f4_os_size(f4_native_file *f) { struct stat s; return fstat(f->fd, &s) ? -E_IO : s.st_size; }
int f4_os_resize(f4_native_file *f, int64_t n) { return ftruncate(f->fd, n) ? E_FULL : 0; }
int f4_os_flush(f4_native_file *f) { return 0; }   // the PC's own system looks after it
int f4_os_mkdir(const char *host) { if (mkdir(host, 0755)) return why(host); f4_names_changed(host); return 0; }
int f4_os_rmdir(const char *host) { if (rmdir(host)) return why(host); f4_names_changed(host); return 0; }
int f4_os_delete(const char *host) { if (unlink(host)) return why(host); f4_names_changed(host); return 0; }
int f4_os_rename(const char *from, const char *to, int dir) { if (rename(from, to)) return why(to); f4_names_changed(from); f4_names_changed(to); return 0; }
int f4_os_space(int64_t *fr, int64_t *all) { struct statvfs v; pthread_once(&once, defaults); if (statvfs(roots[1], &v)) return E_IO; *fr = (int64_t)v.f_bavail * v.f_frsize; *all = (int64_t)v.f_blocks * v.f_frsize; return 0; }
int f4_os_set(const char *host, int ro, int64_t made, int64_t used, int64_t changed)
{
    struct stat s; if (stat(host, &s)) return why(host); if (ro >= 0 && !S_ISDIR(s.st_mode)) chmod(host, ro ? s.st_mode & ~0222 : s.st_mode | 0200);
    if (used >= 0 || changed >= 0) { struct timespec t[2]; int64_t v[2] = {used, changed}; for (int i = 0; i < 2; i++) if (v[i] < 0) t[i].tv_nsec = UTIME_OMIT; else { int64_t x = v[i] - F4_EPOCH; t[i].tv_sec = x / 10000000 - (x % 10000000 < 0); t[i].tv_nsec = (x % 10000000 + 10000000) % 10000000 * 100; } utimensat(AT_FDCWD, host, t, 0); }
    f4_write_count++; return 0;
}
#else
u32 __nx_fs_num_sessions = 8;   // so many threads can wait for the card at the same time (libnx asks for 3)
static FsFileSystem *card(void) { static FsFileSystem *fs; if (!fs) fs = fsdevGetDeviceFileSystem("sdmc"); return fs; }
static const char *at(const char *host) { const char *c = strchr(host, ':'); return c ? c + 1 : host; }
static int why(Result r, const char *host)
{
    if (R_MODULE(r) != 2) return E_IO; int d = R_DESCRIPTION(r);
    if (d == 1) { char t[F4_PATH]; FsDirEntryType k; snprintf(t, sizeof t, "%s", at(host)); char *s = strrchr(t, '/'); if (s) s[s == t] = 0; return R_FAILED(fsFsGetEntryType(card(), t, &k)) || k != FsDirEntryType_Dir ? E_PATH : E_FILE; }
    return d == 2 ? E_ALREADY : d == 7 ? E_SHARE : d == 8 ? E_NOTEMPTY : d >= 30 && d < 46 ? E_FULL : E_IO;
}
int f4_os_info(const char *host, f4_info *i, int what)
{
    FsDirEntryType k; memset(i, 0, sizeof *i); Result r = fsFsGetEntryType(card(), at(host), &k); if (R_FAILED(r)) return why(r, host); i->dir = k == FsDirEntryType_Dir;
    if (what & F4_SIZE_TOO && !i->dir) { FsFile f; s64 n = 0; if (R_SUCCEEDED(fsFsOpenFile(card(), at(host), FsOpenMode_Read, &f))) { fsFileGetSize(&f, &n); fsFileClose(&f); i->size = n; } else i->size = -1; }   // -1: open for writing; f4_file.c knows
    if (what & F4_TIMES_TOO) { FsTimeStampRaw t = {0}; if (R_FAILED(fsFsGetFileTimeStampRaw(card(), at(host), &t))) memset(&t, 0, sizeof t); if (!t.modified) t.modified = t.created; if (!t.created) t.created = t.modified; if (!t.accessed) t.accessed = t.modified; i->made = t.created * 10000000ll + F4_EPOCH; i->changed = t.modified * 10000000ll + F4_EPOCH; i->used = t.accessed * 10000000ll + F4_EPOCH; }
    uint64_t h = 14695981039346656037ull; for (const char *p = at(host); *p; p++) h = (h ^ (uint8_t)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p)) * 1099511628211ull; i->id = h; return 0;
}
int f4_os_open(const char *host, int write, f4_native_file *f) { f->write = write; Result r = fsFsOpenFile(card(), at(host), FsOpenMode_Read | (write ? FsOpenMode_Write | FsOpenMode_Append : 0), &f->f); if (R_FAILED(r)) return why(r, host); s64 n = 0; if (write) fsFileGetSize(&f->f, &n); f->size = n; return 0; }
int f4_os_create(const char *host) { Result r = fsFsCreateFile(card(), at(host), 0, 0); if (R_FAILED(r)) { int e = why(r, host); return e == E_ALREADY ? E_EXISTS : e; } f4_names_changed(host); return 0; }
void f4_os_close(f4_native_file *f) { if (f->write) fsFileFlush(&f->f); fsFileClose(&f->f); }
// A file that is open for writing: one read or write at a time, and nothing is read beyond what has been written completely (f->size grows after the write). Otherwise a
// reader right behind the writer meets the file while it grows.
static Mutex writing[16]; static Mutex *turn(f4_native_file *f) { return f->write ? &writing[(uintptr_t)f >> 5 & 15] : NULL; }
static int64_t read_(f4_native_file *f, void *to, int64_t n, int64_t from);
int64_t f4_os_read(f4_native_file *f, void *to, int64_t n, int64_t from)
{
    Mutex *m = turn(f); if (!m) return read_(f, to, n, from); mutexLock(m); int64_t r = from >= f->size ? 0 : read_(f, to, n < f->size - from ? n : f->size - from, from); mutexUnlock(m); return r;
}
static int64_t read_(f4_native_file *f, void *to, int64_t n, int64_t from)
{
    u64 got = 0; Result r = fsFileRead(&f->f, from, to, n, FsReadOption_None, &got); if (R_SUCCEEDED(r)) return got;
    if (r == 0xd401) {   // memory the system will not write to directly: by way of ordinary memory
        enum { STEP = 1 << 18 }; char *t = malloc(STEP); int64_t done = 0; if (!t) return -8; while (done < n) { u64 k = n - done < STEP ? n - done : STEP; r = fsFileRead(&f->f, from + done, t, k, FsReadOption_None, &got); if (R_FAILED(r) || !got) break; memcpy((char *)to + done, t, got); done += got; if (got < k) break; } free(t); return done || R_SUCCEEDED(r) ? done : -E_IO;
    }
    s64 size; if (R_SUCCEEDED(fsFileGetSize(&f->f, &size)) && from >= size) return 0; return -E_IO;
}
static void grown(f4_native_file *f, int64_t n) { int64_t was = f->size; while (was < n && !__atomic_compare_exchange_n(&f->size, &was, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) ; }
static int64_t write_(f4_native_file *f, const void *p, int64_t n, int64_t to);
int64_t f4_os_write(f4_native_file *f, const void *p, int64_t n, int64_t to) { Mutex *m = turn(f); if (m) mutexLock(m); int64_t r = write_(f, p, n, to); if (m) mutexUnlock(m); return r; }
static int64_t write_(f4_native_file *f, const void *p, int64_t n, int64_t to)
{
    if (to > f->size) fsFileSetSize(&f->f, to);
    Result r = fsFileWrite(&f->f, to, p, n, FsWriteOption_None); if (R_SUCCEEDED(r)) { grown(f, to + n); return n; }
    if (r == 0xd401) { enum { STEP = 1 << 18 }; char *t = malloc(STEP); int64_t done = 0; if (!t) return -8; while (done < n) { int64_t k = n - done < STEP ? n - done : STEP; memcpy(t, (const char *)p + done, k); if (R_FAILED(r = fsFileWrite(&f->f, to + done, t, k, FsWriteOption_None))) break; done += k; } free(t); if (done == n) { grown(f, to + n); return n; } }
    return -why(r, "/x");
}
int64_t f4_os_size(f4_native_file *f) { s64 n; if (f->write) return f->size; return R_FAILED(fsFileGetSize(&f->f, &n)) ? -E_IO : n; }
int f4_os_resize(f4_native_file *f, int64_t n) { if (R_FAILED(fsFileSetSize(&f->f, n))) return E_FULL; f->size = n; return 0; }
int f4_os_flush(f4_native_file *f) { return R_FAILED(fsFileFlush(&f->f)) ? E_IO : 0; }
int f4_os_mkdir(const char *host) { Result r = fsFsCreateDirectory(card(), at(host)); if (R_FAILED(r)) return why(r, host); f4_names_changed(host); return 0; }
int f4_os_rmdir(const char *host) { Result r = fsFsDeleteDirectory(card(), at(host)); if (R_FAILED(r)) return why(r, host); f4_names_changed(host); return 0; }
int f4_os_delete(const char *host) { Result r = fsFsDeleteFile(card(), at(host)); if (R_FAILED(r)) return why(r, host); f4_names_changed(host); return 0; }
int f4_os_rename(const char *from, const char *to, int dir) { Result r = dir ? fsFsRenameDirectory(card(), at(from), at(to)) : fsFsRenameFile(card(), at(from), at(to)); if (R_FAILED(r)) return why(r, to); f4_names_changed(from); f4_names_changed(to); return 0; }
int f4_os_space(int64_t *fr, int64_t *all) { s64 a, b; if (R_FAILED(fsFsGetFreeSpace(card(), "/", &a)) || R_FAILED(fsFsGetTotalSpace(card(), "/", &b))) return E_IO; *fr = a; *all = b; return 0; }
int f4_os_set(const char *host, int ro, int64_t made, int64_t used, int64_t changed) { FsDirEntryType k; Result r = fsFsGetEntryType(card(), at(host), &k); return R_FAILED(r) ? why(r, host) : 0; }   // STUB: the card's file system service offers no way to set attributes or times; the game loses only copied dates
#endif
static int by_entry(const void *a, const void *b) { return order(((const f4_entry *)a)->name, ((const f4_entry *)b)->name); }
int f4_os_list(const char *host, f4_entry **out, int *count)
{
    int n = 0, room = 64; size_t tn = 0, troom = 4096; f4_entry *e = malloc(room * sizeof *e); char *text = malloc(troom);
#define ADD(NAME, SIZE, DIR_) do { size_t l = strlen(NAME) + 1; if (n == room) e = realloc(e, (room *= 2) * sizeof *e); if (tn + l > troom) text = realloc(text, troom = (troom + l) * 2); memcpy(text + tn, NAME, l); e[n].name = (char *)tn; e[n].size = SIZE; e[n++].dir = DIR_; tn += l; } while (0)
#ifdef __SWITCH__
    FsDir d; Result r = fsFsOpenDirectory(card(), at(host)[0] ? at(host) : "/", FsDirOpenMode_ReadDirs | FsDirOpenMode_ReadFiles, &d); if (R_FAILED(r)) { free(e); free(text); return why(r, host); }
    enum { MANY = 64 }; FsDirectoryEntry *b = malloc(MANY * sizeof *b); s64 got = 0; while (b && R_SUCCEEDED(fsDirRead(&d, &got, MANY, b)) && got > 0) for (int i = 0; i < got; i++) ADD(b[i].name, b[i].file_size, b[i].type == FsDirEntryType_Dir); free(b); fsDirClose(&d);
#else
    DIR *d = opendir(host); struct dirent *x; if (!d) { free(e); free(text); return why(host); }
    while ((x = readdir(d))) { struct stat s; if (!strcmp(x->d_name, ".") || !strcmp(x->d_name, "..") || fstatat(dirfd(d), x->d_name, &s, 0)) continue; ADD(x->d_name, S_ISDIR(s.st_mode) ? 0 : s.st_size, S_ISDIR(s.st_mode)); } closedir(d);
#endif
    char *all = malloc(n * sizeof *e + tn + 1); if (!all) { free(e); free(text); return 8; } memcpy(all, e, n * sizeof *e); memcpy(all + n * sizeof *e, text, tn); free(e); free(text); e = (f4_entry *)all; for (int i = 0; i < n; i++) e[i].name = all + n * sizeof *e + (size_t)e[i].name;
    qsort(e, n, sizeof *e, by_entry); *out = e; *count = n; return 0;
}
