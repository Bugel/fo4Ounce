// The settings files (.ini). The game asks Windows for every setting by itself, more than a thousand times at the start, and writes them one by one: a file is read once
// and kept; what is written goes to the card once for many settings: half a second after the last one, when the file is opened, or at the end.
#define _GNU_SOURCE
#include "f4_dev.h"
#include "f4_fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
typedef struct line { struct line *next, *same; char *text, *key, *value; int head; uint32_t hash; } line;   // text: as it is in the file; head: it opens a section (key); same: next in the table
typedef struct ini { struct ini *next; char *full; line *first, **last; line *table[512]; f4_info was; uint32_t seen; int there, dirty, ended; } ini;
static ini *all; static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t wake; static int writer; static struct timespec when;
static int gap(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static uint32_t hash2(const char *a, const char *b, size_t bn) { uint32_t h = 5381; for (; *a; a++) h = h * 33 + (*a >= 'A' && *a <= 'Z' ? *a + 32 : (uint8_t)*a); h = h * 33 + 1; for (; bn--; b++) h = h * 33 + (*b >= 'A' && *b <= 'Z' ? *b + 32 : (uint8_t)*b); return h; }
static char *cut(const char *s, const char *e) { while (s < e && gap(*s)) s++; while (e > s && gap(e[-1])) e--; char *r = malloc(e - s + 1); memcpy(r, s, e - s); r[e - s] = 0; return r; }
static void forget(ini *f) { for (line *l = f->first, *n; l; l = n) { n = l->next; free(l->text); free(l->key); free(l->value); free(l); } f->first = NULL; f->last = &f->first; memset(f->table, 0, sizeof f->table); }
static void split(line *l)   // what the line says
{
    const char *s = l->text, *e = s + strlen(s); free(l->key); free(l->value); l->key = l->value = NULL; l->head = 0; while (s < e && gap(*s)) s++;
    if (*s == '[') { const char *q = strrchr(s, ']'); l->head = 1; l->key = cut(s + 1, q ? q : e); return; } if (!*s || *s == ';') return;
    const char *q = strchr(s, '='); l->key = cut(s, q ? q : e); if (q) l->value = cut(q + 1, e);
}
static void index_(ini *f) { memset(f->table, 0, sizeof f->table); line **end[512]; for (int i = 0; i < 512; i++) end[i] = &f->table[i]; const char *sec = NULL; int again = 0;   // of two sections with one name only the first counts
    for (line *l = f->first; l; l = l->next) { l->same = NULL; if (l->head) { sec = l->key; again = 0; uint32_t h = hash2(sec, "", 0); for (line *q = f->table[h & 511]; q && !again; q = q->same) again = q->hash == h && q->head && !strcasecmp(q->key, sec); } if (!l->key || !sec || again) continue; l->hash = l->head ? hash2(l->key, "", 0) : hash2(sec, l->key, strlen(l->key)); int k = l->hash & 511; *end[k] = l; end[k] = &l->same; } }
static line *add(ini *f, line *after, const char *text, size_t n) { line *l = calloc(1, sizeof *l); l->text = malloc(n + 1); memcpy(l->text, text, n); l->text[n] = 0; split(l); if (after) { l->next = after->next; after->next = l; if (!l->next) f->last = &l->next; } else { *f->last = l; f->last = &l->next; } return l; }
static void store(ini *f)   // with the lock
{
    size_t n = 0; for (line *l = f->first; l; l = l->next) n += strlen(l->text) + 2; char *b = malloc(n + 1), *p = b; for (line *l = f->first; l; l = l->next) { p = stpcpy(p, l->text); if (l->next || f->ended) *p++ = '\r', *p++ = '\n'; }
    f->dirty = 0; char full[F4_PATH], host[F4_PATH]; uint32_t e; snprintf(full, sizeof full, "%s", f->full); f4_file *o = f4_file_open(full, 0x40000000, 1, 2, 0x80000000u, &e); if (!o) f4_log("%s could not be written (error %u)\n", f->full, e); else { f4_file_write(o, b, p - b, 0); f4_obj_unref((f4_obj *)o); }
    free(b); if (!f4_host(full, host)) f->there = !f4_os_info(host, &f->was, F4_ALL); f->seen = f4_write_count;
}
static __thread int busy;   // f4_file_open calls f4_ini_flush for the very file that is being read or written
void f4_ini_flush(const char *full) { if (busy) return; if (!__atomic_load_n(&all, __ATOMIC_ACQUIRE)) return; pthread_mutex_lock(&lock); busy = 1; for (ini *f = all; f; f = f->next) if (f->dirty && (!full || f4_same(f->full, full))) store(f); busy = 0; pthread_mutex_unlock(&lock); }
static void *write_later(void *x)
{
    pthread_mutex_lock(&lock); for (;;) {
        int any = 0; for (ini *f = all; f; f = f->next) any |= f->dirty; if (!any) { pthread_cond_wait(&wake, &lock); continue; } struct timespec now; clock_gettime(CLOCK_REALTIME, &now);
        if (now.tv_sec < when.tv_sec || (now.tv_sec == when.tv_sec && now.tv_nsec < when.tv_nsec)) { struct timespec t = when; pthread_cond_timedwait(&wake, &lock, &t); continue; } busy = 1; for (ini *f = all; f; f = f->next) if (f->dirty) store(f); busy = 0;
    }
    return NULL;
}
static ini *get(const char *name)   // with the lock; the file as it is now
{
    char u[F4_PATH], full[F4_PATH], host[F4_PATH], t[F4_PATH]; f4_from_ansi(u, sizeof u, name); if (!strpbrk(u, "\\/:")) { snprintf(t, sizeof t, "C:\\Windows\\%s", u); strcpy(u, t); }   // a name alone: Windows' own folder
    if (f4_full(u, full)) return NULL; ini *f = all; while (f && strcmp(f->full, full) && !f4_same(f->full, full)) f = f->next;
    if (!f) { f = calloc(1, sizeof *f); f->full = strdup(full); f->last = &f->first; f->next = all; __atomic_store_n(&all, f, __ATOMIC_RELEASE); f->seen = f4_write_count - 1; f->there = -1; }
    if (f->dirty || f->seen == f4_write_count) return f; uint32_t count = f4_write_count; f4_info i; if (f4_host(full, host)) return NULL; int there = !f4_os_info(host, &i, F4_ALL) && !i.dir; f->seen = count; if (f->there == there && (!there || (i.size == f->was.size && i.changed == f->was.changed && i.id == f->was.id && i.size >= 0))) return f;
    forget(f); f->there = there; f->was = i; f->ended = 1; if (!there) return f;
    uint32_t e; f4_file *o = f4_file_open(full, 0x80000000u, 3, 3, 0, &e); if (!o) { f->there = -1; return f; } int64_t n = f4_file_size(o); char *b = malloc(n > 0 ? n + 4 : 4); n = n > 0 ? f4_file_read(o, b, n, 0) : 0; if (n < 0) n = 0; f4_obj_unref((f4_obj *)o); memset(b + n, 0, 4);
    if (n >= 2 && (uint8_t)b[0] == 0xff && (uint8_t)b[1] == 0xfe) { wch *w = calloc(n / 2 + 1, 2); memcpy(w, b + 2, n - 2); char *u8 = malloc(n * 2 + 4), *a = malloc(n * 2 + 4); f4_from_wide(u8, n * 2 + 4, w); n = f4_to_ansi(a, n * 2 + 4, u8); free(b); free(u8); free(w); b = a; }
    int bom = n >= 3 && !memcmp(b, "\xef\xbb\xbf", 3) ? 3 : 0; for (char *p = b + bom, *end = b + n; p < end; ) { char *q = p; while (q < end && *q != '\n' && *q != '\r') q++; add(f, NULL, p, q - p); f->ended = q < end; if (q < end) q += *q == '\r' && q + 1 < end && q[1] == '\n' ? 2 : 1; p = q; }
    free(b); index_(f); return f;
}
static size_t trim(const char *s) { size_t n = strlen(s); while (n && gap(s[n - 1])) n--; return n; }
static line *find(ini *f, const char *sec, const char *key, size_t kn) { uint32_t h = hash2(sec, key ? key : "", key ? kn : 0); const char *in = NULL; for (line *l = f->table[h & 511]; l; l = l->same) if (l->hash == h && l->head == !key) { if (!key) { if (!strcasecmp(l->key, sec)) return l; } else if (!strncasecmp(l->key, key, kn) && !l->key[kn]) return l; } (void)in; return NULL; }
static uint32_t list(char *out, uint32_t room, uint32_t at, const char *s, int *full) { size_t n = strlen(s) + 1; if (*full) return at; if (at + n + 1 > room) { *full = 1; if (at + 2 < room) memcpy(out + at, s, room - at - 2); out[room - 2] = out[room - 1] = 0; return room - 2; } memcpy(out + at, s, n); return at + (uint32_t)n; }
extern unsigned char f4_image[];
static int f4_scaled;
// The world is drawn at a part of the picture's size, menus at the full size: the game's own controller (141d31b90, every picture) with its "freeze" (console command 14052b180).
// 0.6669921875 is 1280x720 of 1920x1080: the controller clears the low 14 bits, 2/3 itself would come out as 1278x719.
void f4_draw_scale(float part)
{
    *(float *)(f4_image + 0x3850cc0) = part; *(float *)(f4_image + 0x3850cc4) = part;   // the lowest scale, width and height
    *(unsigned char *)(f4_image + 0x3850cd5) = 1;                                       // stays there
    f4_scaled = 1;
}
// The controller, once a picture before the world is drawn. Only the anti-aliasing draw is replaced by FSR (dxvk_f4_fsr3.cpp): in pictures without it, or when FSR can't be used, the world is drawn at the full size
// (the game's own count for that, 143850ce4), or it would stay in the upper left corner. Graphics state 146541ef0: a8 anti-aliasing on, ac how many ask for none.
__attribute__((weak)) int f4_fsr_failed;
uint64_t __real_f_141d31b90(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
uint64_t __wrap_f_141d31b90(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e)
{
    unsigned *full = (unsigned *)(f4_image + 0x3850ce4), was = *full; unsigned *taa = (unsigned *)(f4_image + 0x6541f98);
    if (f4_scaled && !f4_fsr_failed && taa[0] == 1) { static int asked; asked += (int)taa[1]; taa[1] = 0; if (asked < 0) asked = 0; }   // workbenches and such menus switch the smoothing off: then the world would be drawn at the full size (20 pictures a second)
    if (f4_scaled && (f4_fsr_failed || taa[0] != 1)) *full = was + 1;
    uint64_t r = __real_f_141d31b90(a, b, c, d, e); *full = was; return r;
}
int f4_want_w, f4_want_h;   // the picture's size, when the app chooses it (switch/source/game.cpp: dock or handheld); it goes before the settings file
// Settings the app wants for this run, whatever the files say, and which are never written to them: "Section/key=value;..." (switch/source/game.cpp, detail)
static const char *f4_force;
void f4_ini_force(const char *list) { f4_force = list; }
static const char *forced(const char *sec, const char *key)
{
    static __thread char v[64]; if (!f4_force || !sec || !key) return NULL; size_t a = strlen(sec), b = strlen(key);
    for (const char *p = f4_force; *p; ) { const char *e = strchr(p, ';'); size_t n = e ? (size_t)(e - p) : strlen(p); if (n > a + b + 2 && !strncasecmp(p, sec, a) && p[a] == '/' && !strncasecmp(p + a + 1, key, b) && p[a + 1 + b] == '=') { size_t z = n - a - b - 2; if (z >= sizeof v) z = sizeof v - 1; memcpy(v, p + a + b + 2, z); v[z] = 0; return v; } if (!e) break; p = e + 1; }
    return NULL;
}
// The Switch's button pictures (buttons/make.py: "Data/Fallout4 - SwitchButtons.ba2") go after the game's own menus, for this run only: the list in the settings file stays. Option button_pictures = switch | xbox
static const char *const pictures = "Fallout4 - SwitchButtons.ba2", *const start_list = "sResourceStartUpArchiveList";
static int own_pictures(void)
{
    static int is = -1; if (is < 0) { char full[F4_PATH], host[F4_PATH + 80]; int there = !f4_full("Data\\Fallout4 - SwitchButtons.ba2", full) && !f4_host(full, host) && !access(host, R_OK), want = strcmp(f4_option("button_pictures", "switch"), "xbox");
        is = there && want; f4_log("button pictures: %s\n", is ? "Switch" : want ? "Xbox (the file with the Switch's is not in Data)" : "Xbox (button_pictures = xbox)"); }
    return is;
}
static uint32_t read_setting(const char *, const char *, const char *, char *, uint32_t, const char *);
API uint32_t w_GetPrivateProfileStringA(const char *sec, const char *key, const char *def, char *out, uint32_t room, const char *name)
{
    uint32_t n = read_setting(sec, key, def, out, room, name);
    if (sec && key && out && n && !strcasecmp(key, start_list) && strcasestr(out, "Interface.ba2") && !strcasestr(out, pictures) && n + strlen(pictures) + 3 < room && own_pictures()) n += (uint32_t)snprintf(out + n, room - n, ", %s", pictures);
    return n;
}
static uint32_t read_setting(const char *sec, const char *key, const char *def, char *out, uint32_t room, const char *name)
{
    { const char *v = forced(sec, key); if (v && out && room > 24) return (uint32_t)snprintf(out, room, "%s", v); }
    if (f4_want_w && key && out && room > 8 && sec && !strcasecmp(sec, "Display") && (!strcasecmp(key, "iSize W") || !strcasecmp(key, "iSize H"))) return (uint32_t)snprintf(out, room, "%d", (key[6] | 32) == 'w' ? f4_want_w : f4_want_h);
    if (!out || !room) return 0; if (!def) def = ""; size_t dn = trim(def); pthread_mutex_lock(&lock); busy = 1; ini *f = name ? get(name) : NULL; busy = 0; uint32_t r; const char *v = NULL; char sb[256];
    if (f && (!sec || !key)) {
        uint32_t at = 0; int full = room < 2, any = 0; if (sec) { while (gap(*sec)) sec++; snprintf(sb, sizeof sb, "%.*s", (int)trim(sec), sec); sec = sb; } int in = 0; for (line *l = f->first; l; l = l->next) { if (l->head) { in = sec && !in && !any && !strcasecmp(l->key, sec); any |= in; if (!sec) at = list(out, room, at, l->key, &full); } else if (in && l->value) at = list(out, room, at, l->key, &full); }
        if (at || any) { if (!full) out[at] = 0; pthread_mutex_unlock(&lock); if (!at) { out[0] = 0; if (room > 1) out[1] = 0; } if (full) f4_set_error(234); return at; }
    } else if (f) { while (gap(*sec)) sec++; snprintf(sb, sizeof sb, "%.*s", (int)trim(sec), sec); while (gap(*key)) key++; line *l = find(f, sb, key, trim(key)); if (l && l->value) v = l->value; }
    size_t n; if (v) { n = strlen(v); if (n > 1 && (*v == '"' || *v == '\'') && v[n - 1] == *v) v++, n -= 2; } else v = def, n = dn;
    if (n >= room) n = room - 1, f4_set_error(234); else f4_set_error(0); memmove(out, v, n); out[n] = 0; r = (uint32_t)n; pthread_mutex_unlock(&lock); return r;
}
API uint32_t w_GetPrivateProfileIntA(const char *sec, const char *key, int def, const char *name)
{
    char b[64]; if (!sec || !key || !w_GetPrivateProfileStringA(sec, key, "", b, sizeof b, name)) return (uint32_t)def; const char *p = b; while (gap(*p)) p++; int neg = *p == '-', base = 10; if (*p == '-' || *p == '+') p++;
    if (*p == '0') { if (p[1] == 'x') base = 16; else if (p[1] == 'o') base = 8; else if (p[1] == 'b') base = 2; if (base != 10) p += 2; } uint32_t v = 0; for (;; p++) { int d = *p >= '0' && *p <= '9' ? *p - '0' : (*p | 32) >= 'a' && (*p | 32) <= 'f' ? (*p | 32) - 'a' + 10 : 99; if (d >= base) break; v = v * base + d; } return neg ? 0u - v : v;
}
static void remove_line(ini *f, line *l) { line **p = &f->first; while (*p && *p != l) p = &(*p)->next; if (!*p) return; *p = l->next; if (!l->next) f->last = p; free(l->text); free(l->key); free(l->value); free(l); }
API int w_WritePrivateProfileStringA(const char *sec, const char *key, const char *val, const char *name)
{ if (forced(sec, key) || (key && val && !strcasecmp(key, start_list) && strcasestr(val, pictures))) return 1;
    if (!name) { f4_set_error(E_FILE); return 0; } if (!sec) { char u[F4_PATH], full[F4_PATH]; f4_from_ansi(u, sizeof u, name); if (!f4_full(u, full)) f4_ini_flush(full); return 0; }
    int ok = 1; pthread_mutex_lock(&lock); busy = 1; ini *f = get(name); if (!f || f->there < 0) { busy = 0; pthread_mutex_unlock(&lock); f4_set_error(E_PATH); return 0; }
    char sb[256]; while (gap(*sec)) sec++; snprintf(sb, sizeof sb, "%.*s", (int)trim(sec), sec); line *h = find(f, sb, NULL, 0); int change = 0;
    if (!key) { if (h) { for (line *l = h->next, *n; l && !l->head; l = n) { n = l->next; remove_line(f, l); } remove_line(f, h); change = 1; } }
    else {
        while (gap(*key)) key++; size_t kn = trim(key); line *l = find(f, sb, key, kn);
        if (!val) { if (l) remove_line(f, l), change = 1; }
        else {
            while (gap(*val)) val++; size_t vn = strlen(val); if (l && l->value && strlen(l->value) == vn && !memcmp(l->value, val, vn)) change = 0;
            else {
                char *t = malloc(kn + vn + 2); memcpy(t, l ? l->key : key, kn);   // an old name keeps its spelling
                t[kn] = '='; memcpy(t + kn + 1, val, vn); size_t n = kn + 1 + vn; t[n] = 0; change = 1;
                if (l) { free(l->text); l->text = t; split(l); }
                else { if (!h) { if (f->first) { f->ended = 1; } char *s = malloc(strlen(sb) + 3); sprintf(s, "[%s]", sb); h = add(f, NULL, s, strlen(s)); free(s); } line *a = h; for (line *q = h->next; q && !q->head; q = q->next) if (q->text[0]) a = q; add(f, a, t, n); f->ended = 1; free(t); }
            }
        }
    }
    if (change) { index_(f); if (!f->dirty) { char host[F4_PATH], d[F4_PATH]; f4_info i; snprintf(d, sizeof d, "%s", f->full); char *s = strrchr(d, '\\'); if (s) s[s - d < 3] = 0; if (!f->there && (f4_host(d, host) || f4_os_info(host, &i, F4_KIND))) { forget(f); f4_set_error(E_PATH); ok = 0; change = 0; } } }
    if (change) {
        f->dirty = 1; f->there = 1; clock_gettime(CLOCK_REALTIME, &when); when.tv_nsec += 500000000; if (when.tv_nsec >= 1000000000) when.tv_nsec -= 1000000000, when.tv_sec++;
        if (!writer) { pthread_t t; pthread_attr_t a; pthread_cond_init(&wake, NULL); pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 18); writer = pthread_create(&t, &a, write_later, NULL) ? -1 : 1; if (writer > 0) pthread_detach(t); pthread_attr_destroy(&a); }
        if (writer < 0) store(f); else pthread_cond_signal(&wake);
    }
    busy = 0; pthread_mutex_unlock(&lock); return ok;
}
