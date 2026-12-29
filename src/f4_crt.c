// The parts of Microsoft's C library that need nothing from the system: memory, text, characters, numbers, sorting, class casts.
#include "f4_win.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifndef __SWITCH__
#include <malloc.h>
#else
#include <malloc.h>
#endif
typedef uint16_t wch;
double v__HUGE = __builtin_inf();
float v__FInf = __builtin_inff();
int v__fmode;
int v__commode;
static char line[] = "Fallout4.exe";
char *v__acmdln = line;
#define ERANGE_ 34
#define EINVAL_ 22
#define TRUNCATE_ ((size_t)-1)

// memory
API void *w_memset(void *d, int v, size_t n) { return memset(d, v, n); }
API void *w_memcpy(void *d, const void *s, size_t n) { return memmove(d, s, n); }   // Microsoft's copes with overlap, and games rely on it
API void *w_memmove(void *d, const void *s, size_t n) { return memmove(d, s, n); }
API int w_memcmp(const void *a, const void *b, size_t n) { const uint8_t *p = a, *q = b; for (; n; n--, p++, q++) if (*p != *q) return *p < *q ? -1 : 1; return 0; }
API const void *w_memchr(const void *d, int c, size_t n) { return memchr(d, c, n); }
API int w_memcpy_s(void *d, size_t dn, const void *s, size_t n) { if (!n) return 0; if (!d) return EINVAL_; if (!s || dn < n) { memset(d, 0, dn); return s ? ERANGE_ : EINVAL_; } memcpy(d, s, n); return 0; }
API int w_memmove_s(void *d, size_t dn, const void *s, size_t n) { if (!n) return 0; if (!d || !s) return EINVAL_; if (dn < n) return ERANGE_; memmove(d, s, n); return 0; }
// During a test malloc takes from the test's own memory, so that the original and the ARM code get the same blocks.
static void *get(size_t n, size_t al) { if (f4_testing) { size_t *p = f4_arena(n + 16, al); if (!p) return NULL; p = (size_t *)((char *)p + 16); if (al > 16) return p - 2; p[-1] = n; return p; } return al > 16 ? memalign(al, n) : malloc(n); }
API void *w_malloc(size_t n) { return get(n ? n : 1, 16); }
API void w_free(void *p) { if (!f4_testing) free(p); }
API void *w_calloc(size_t n, size_t s) { if (s && n > (size_t)-1 / s) return NULL; void *p = get(n * s ? n * s : 1, 16); if (p) memset(p, 0, n * s); return p; }
API void *w__calloc_crt(size_t n, size_t s) { return w_calloc(n, s); }
API size_t w__msize(void *p) { return f4_testing ? ((size_t *)p)[-1] : malloc_usable_size(p); }
API void *w_realloc(void *p, size_t n) { if (!p) return w_malloc(n); if (!n) { w_free(p); return NULL; } if (!f4_testing) return realloc(p, n); void *q = get(n, 16); size_t o = ((size_t *)p)[-1]; if (q) memcpy(q, p, o < n ? o : n); return q; }
API void *w__aligned_malloc(size_t n, size_t a) { return get(n ? n : 1, a < 16 ? 16 : a); }
API void w__aligned_free(void *p) { if (!f4_testing) free(p); }

// characters: the "C" locale
static int up(int c) { return c >= 'A' && c <= 'Z'; }
static int lo(int c) { return c >= 'a' && c <= 'z'; }
static int di(int c) { return c >= '0' && c <= '9'; }
static int low(int c) { return up(c) ? c + 32 : c; }
API int w_isupper(int c) { return up(c); }
API int w_isalpha(int c) { return up(c) ? 0x101 & 1 : lo(c) ? 2 : 0; }
API int w_isdigit(int c) { return di(c) ? 4 : 0; }
API int w_isalnum(int c) { return up(c) ? 1 : lo(c) ? 2 : di(c) ? 4 : 0; }
API int w_isspace(int c) { return c == ' ' || (c >= 9 && c <= 13) ? 8 : 0; }
API int w_iscntrl(int c) { return (c >= 0 && c < 32) || c == 127 ? 0x20 : 0; }
API int w_isprint(int c) { return c == ' ' ? 0x40 : up(c) ? 1 : lo(c) ? 2 : di(c) ? 4 : c > 32 && c < 127 ? 0x10 : 0; }
API int w_isxdigit(int c) { return di(c) || (low(c) >= 'a' && low(c) <= 'f') ? 0x80 : 0; }
API int w_tolower(int c) { return low(c); }
API int w_toupper(int c) { return lo(c) ? c - 32 : c; }
API int w_towlower(int c) { c &= 0xffff; return low(c); }
API int w__ismbblead(unsigned c) { return 0; }

// text
API int w_strcmp(const char *a, const char *b) { int d; while (!(d = (uint8_t)*a - (uint8_t)*b) && *b) a++, b++; return d < 0 ? -1 : d > 0; }
API int w_strcoll(const char *a, const char *b) { return w_strcmp(a, b); }
API int w_strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { if (*a != *b) return (uint8_t)*a - (uint8_t)*b; if (!*a) break; } return 0; }
API int w__stricmp(const char *a, const char *b) { int c, d; do { c = low((uint8_t)*a++); d = low((uint8_t)*b++); } while (c && c == d); return c - d; }
API int w__strnicmp(const char *a, const char *b, size_t n) { int c, d; if (!n) return 0; do { c = low((uint8_t)*a++); d = low((uint8_t)*b++); } while (--n && c && c == d); return c - d; }
API const char *w_strchr(const char *s, int c) { return strchr(s, (char)c); }
API const char *w_strrchr(const char *s, int c) { return strrchr(s, (char)c); }
API const char *w_strstr(const char *s, const char *t) { return strstr(s, t); }
API const char *w_strpbrk(const char *s, const char *t) { return strpbrk(s, t); }
API size_t w_strcspn(const char *s, const char *t) { return strcspn(s, t); }
API size_t w_strspn(const char *s, const char *t) { return strspn(s, t); }
API char *w_strncpy(char *d, const char *s, size_t n) { return strncpy(d, s, n); }
API char *w_strncat(char *d, const char *s, size_t n) { return strncat(d, s, n); }
#define TEXT_S(P, T) \
API int w_##P##cpy_s(T *d, size_t n, const T *s) { if (!d || !n) return EINVAL_; if (!s) { *d = 0; return EINVAL_; } T *p = d; while ((*p++ = *s++)) if (!--n) { *d = 0; return ERANGE_; } return 0; } \
API int w_##P##cat_s(T *d, size_t n, const T *s) { if (!d || !n) return EINVAL_; if (!s) { *d = 0; return EINVAL_; } T *p = d; while (n && *p) p++, n--; if (!n) { *d = 0; return EINVAL_; } while ((*p++ = *s++)) if (!--n) { *d = 0; return ERANGE_; } return 0; } \
API int w_##P##ncpy_s(T *d, size_t n, const T *s, size_t c) { if (!c && !d && !n) return 0; if (!d || !n) return EINVAL_; if (!c) { *d = 0; return 0; } if (!s) { *d = 0; return EINVAL_; } T *p = d; size_t left = n; \
    if (c == TRUNCATE_) { while ((*p++ = *s++)) if (!--left) { d[n - 1] = 0; return 80; } return 0; } \
    while ((*p++ = *s++)) { if (!--left) { *d = 0; return ERANGE_; } if (!--c) { *p = 0; break; } } return 0; }
TEXT_S(str, char) TEXT_S(wcs, wch)
API int w_strncat_s(char *d, size_t n, const char *s, size_t c) { if (!c && !d && !n) return 0; if (!d || !n) return EINVAL_; char *p = d; size_t left = n; while (left && *p) p++, left--; if (!left) { *d = 0; return EINVAL_; }
    if (!c) return 0; if (!s) { *d = 0; return EINVAL_; } for (;;) { if (c != TRUNCATE_ && !c) { *p = 0; return 0; } if (!(*p++ = *s++)) return 0; if (c != TRUNCATE_) c--; if (!--left) { if (c == TRUNCATE_) { d[n - 1] = 0; return 80; } *d = 0; return ERANGE_; } } }
API int w__strlwr_s(char *s, size_t n) { if (!s) return EINVAL_; if (strnlen(s, n) >= n) { if (n) *s = 0; return EINVAL_; } for (; *s; s++) *s = low((uint8_t)*s); return 0; }
API int w__strupr_s(char *s, size_t n) { if (!s) return EINVAL_; if (strnlen(s, n) >= n) { if (n) *s = 0; return EINVAL_; } for (; *s; s++) *s = lo((uint8_t)*s) ? *s - 32 : *s; return 0; }
// Not strtok_r: Windows leaves *next at the end of the text after the last piece, newlib (the Switch) makes it NULL, and the game reads **next there
// (BSStringUtilities::Split, 140cf6800).
#ifdef F4_NEWLIB_STRTOK
API char *w_strtok_s(char *s, const char *sep, char **next) { if (!s && !(s = *next)) return NULL; s += strspn(s, sep); if (!*s) { *next = NULL; return NULL; } char *t = s; s += strcspn(s, sep); if (*s) *s++ = 0; else s = NULL; *next = s; return t; }   // to see the crash on the PC
#else
API char *w_strtok_s(char *s, const char *sep, char **next) { if (!sep || !next || (!s && !*next)) return NULL; if (!s) s = *next; s += strspn(s, sep); char *t = s; s += strcspn(s, sep); int end = s == t; if (*s) *s++ = 0; *next = s; return end ? NULL : t; }
#endif
API const wch *w_wcschr(const wch *s, wch c) { for (;; s++) { if (*s == c) return s; if (!*s) return NULL; } }
API int w__wcsicmp(const wch *a, const wch *b) { int c, d; do { c = low(*a++); d = low(*b++); } while (c && c == d); return c - d; }
API int w__wcsnicmp(const wch *a, const wch *b, size_t n) { int c, d; if (!n) return 0; do { c = low(*a++); d = low(*b++); } while (--n && c && c == d); return c - d; }
API int w_wcscoll(const wch *a, const wch *b) { while (*a && *a == *b) a++, b++; return *a < *b ? -1 : *a > *b; }
API int w__wcsicoll(const wch *a, const wch *b) { return w__wcsicmp(a, b); }
API int w_lstrcmpA(const char *a, const char *b) { return w_strcmp(a, b); }
API int w_lstrlenA(const char *s) { return s ? (int)strlen(s) : 0; }
API int w_lstrlenW(const wch *s) { int n = 0; if (s) while (s[n]) n++; return n; }

// numbers
static uint64_t whole(const char *s, char **end, int base, uint64_t max, uint64_t min, int is_signed)   // max for +, min (as a positive number) for -
{
    const char *p = s; while (w_isspace((uint8_t)*p)) p++; int neg = *p == '-'; if (*p == '-' || *p == '+') p++;
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] | 32) == 'x') { p += 2; base = 16; } else if (!base) base = *p == '0' ? 8 : 10;
    uint64_t v = 0; int any = 0, over = 0;
    for (;; p++) { int c = (uint8_t)*p, d = di(c) ? c - '0' : up(c) || lo(c) ? low(c) - 'a' + 10 : 99; if (d >= base) break; any = 1; if (v > (~0ull - d) / base) over = 1; v = v * base + d; }
    if (end) *end = (char *)(any ? p : s); if (!any) return 0;
    uint64_t lim = neg && is_signed ? min : max; if (over || v > lim) return neg && is_signed ? 0 - min : max;
    return neg ? 0 - v : v;
}
API int32_t w_strtol(const char *s, char **e, int b) { return (int32_t)whole(s, e, b, 0x7fffffff, 0x80000000u, 1); }
API uint32_t w_strtoul(const char *s, char **e, int b) { return (uint32_t)whole(s, e, b, 0xffffffffu, 0, 0); }
API int64_t w__strtoi64(const char *s, char **e, int b) { return (int64_t)whole(s, e, b, INT64_MAX, 1ull << 63, 1); }
API uint64_t w__strtoui64(const char *s, char **e, int b) { return whole(s, e, b, ~0ull, 0, 0); }
API int w_atoi(const char *s) { return w_strtol(s, NULL, 10); }
API int32_t w_atol(const char *s) { return w_strtol(s, NULL, 10); }
API int w__wtoi(const wch *s) { char b[64]; int i = 0; while (*s == ' ' || (*s >= 9 && *s <= 13)) s++; for (; i < 63 && s[i] && s[i] < 128; i++) b[i] = (char)s[i]; b[i] = 0; return w_atoi(b); }
API double w_strtod(const char *s, char **e)   // no hexadecimal, "inf" or "nan" in Microsoft's 2012 library; d stands for e
{
    const char *p = s; while (w_isspace((uint8_t)*p)) p++; const char *b = p; if (*p == '-' || *p == '+') p++; int any = 0;
    while (di(*p)) p++, any = 1; if (*p == '.') { p++; while (di(*p)) p++, any = 1; } if (!any) { if (e) *e = (char *)s; return 0; }
    const char *q = p; int x = 0; if ((*p | 32) == 'e' || (*p | 32) == 'd') { q++; if (*q == '-' || *q == '+') q++; if (di(*q)) { x = 1; while (di(*q)) q++; } } if (!x) q = p;
    char t[512]; size_t n = q - b; double v; if (n < sizeof t) { memcpy(t, b, n); t[n] = 0; char *d = x ? t + (p - b) : NULL; if (d) *d = 'e'; v = strtod(t, NULL); } else v = strtod(b, NULL);
    if (e) *e = (char *)q; return v;
}
API double w_atof(const char *s) { return w_strtod(s, NULL); }
static int digits(uint64_t v, int neg, char *d, size_t n, int base) { char t[66]; int k = 0; if (!d || !n) return EINVAL_; *d = 0; if (base < 2 || base > 36) return EINVAL_; do { int x = v % base; t[k++] = x < 10 ? '0' + x : 'a' + x - 10; v /= base; } while (v); if (neg) t[k++] = '-'; if ((size_t)k >= n) return ERANGE_; while (k) *d++ = t[--k]; *d = 0; return 0; }
API int w__itoa_s(int v, char *d, size_t n, int base) { int neg = base == 10 && v < 0; return digits(neg ? 0u - (uint32_t)v : (uint32_t)v, neg, d, n, base); }
API char *w__itoa(int v, char *d, int base) { w__itoa_s(v, d, 34, base); return d; }
API int w__itow_s(int v, wch *d, size_t n, int base) { char t[40]; int r = w__itoa_s(v, t, n < 40 ? n : 40, base); if (d && n) { int i = 0; do d[i] = t[i]; while (!r && t[i++]); if (r) *d = 0; } return r; }
static __thread uint32_t seed = 1;
API int w_rand(void) { return (seed = seed * 214013u + 2531011u) >> 16 & 0x7fff; }
API void w_srand(unsigned s) { seed = s; }
#define D1(N) API double w_##N(double x) { return N(x); }
#define F1(N) API float w_##N(float x) { return N(x); }
D1(acos) D1(asin) D1(atan) D1(ceil) D1(cos) D1(exp) D1(floor) D1(log) D1(log10) D1(sin) D1(sqrt) D1(tan)
F1(acosf) F1(asinf) F1(atanf) F1(ceilf) F1(cosf) F1(coshf) F1(expf) F1(floorf) F1(log10f) F1(logf) F1(sinf) F1(sinhf) F1(sqrtf) F1(tanf) F1(tanhf)
API double w_atan2(double y, double x) { return atan2(y, x); }
API double w_fmod(double x, double y) { return fmod(x, y); }
API double w_pow(double x, double y) { return pow(x, y); }
API double w_ldexp(double x, int e) { return ldexp(x, e); }
API double w_frexp(double x, int *e) { return frexp(x, e); }
API double w_modf(double x, double *i) { return modf(x, i); }
API float w_atan2f(float y, float x) { return atan2f(y, x); }
API float w_fmodf(float x, float y) { return fmodf(x, y); }
API float w_powf(float x, float y) { return powf(x, y); }
API float w_modff(float x, float *i) { return modff(x, i); }
API int w__finite(double x) { return isfinite(x) ? 1 : 0; }
API int w__isnan(double x) { return isnan(x) ? 1 : 0; }
API uint64_t w_div(int a, int b) { return (uint32_t)(a / b) | (uint64_t)(uint32_t)(a % b) << 32; }

// sorting, step for step as Microsoft's library does it: elements that compare equal end up in the same order
typedef API int (*cmp)(const void *, const void *);
static void swap(char *a, char *b, size_t w) { if (a != b) while (w--) { char t = *a; *a++ = *b; *b++ = t; } }
API void w_qsort(void *base, size_t num, size_t w, cmp c)
{
    if (num < 2 || !w) return; char *los[64], *his[64], *l = base, *h = l + w * (num - 1); int sp = 0;
    for (;;) {
        size_t size = (h - l) / w + 1;
        if (size <= 8) { char *e = h; while (e > l) { char *max = l; for (char *p = l + w; p <= e; p += w) if (c(p, max) > 0) max = p; swap(max, e, w); e -= w; } }
        else {
            char *m = l + size / 2 * w, *a = l, *b = h;
            if (c(l, m) > 0) swap(l, m, w); if (c(l, h) > 0) swap(l, h, w); if (c(m, h) > 0) swap(m, h, w);
            for (;;) {
                if (m > a) do a += w; while (a < m && c(a, m) <= 0);
                if (m <= a) do a += w; while (a <= h && c(a, m) <= 0);
                do b -= w; while (b > m && c(b, m) > 0);
                if (b < a) break; swap(a, b, w); if (m == b) m = a;
            }
            b += w; if (m < b) do b -= w; while (b > m && c(b, m) == 0); if (m >= b) do b -= w; while (b > l && c(b, m) == 0);
            if (b - l >= h - a) { if (l < b) los[sp] = l, his[sp++] = b; if (a < h) { l = a; continue; } }
            else { if (a < h) los[sp] = a, his[sp++] = h; if (l < b) { h = b; continue; } }
        }
        if (!sp) return; sp--; l = los[sp]; h = his[sp];
    }
}
API void *w_bsearch(const void *key, const void *base, size_t num, size_t w, cmp c)
{
    char *l = (char *)base, *h = l + (num - 1) * w; if (!num) return NULL;
    while (l <= h) { size_t half = num / 2; if (half) { char *m = l + (num & 1 ? half : half - 1) * w; int r = c(key, m); if (!r) return m; if (r < 0) { h = m - w; num = num & 1 ? half : half - 1; } else { l = m + w; num = half; } } else return num ? c(key, l) ? NULL : l : NULL; }
    return NULL;
}
GUARDED(qsort) GUARDED(bsearch)

// dynamic_cast, from the class descriptions in the exe (or in our own objects: the base address comes from the description itself)
typedef struct { uint32_t sig, off, cd, type, chd, self; } col; typedef struct { uint32_t sig, attr, n, bases; } chd; typedef struct { uint32_t type, contained; int32_t mdisp, pdisp, vdisp; uint32_t attr, chd; } bcd;
// f4_decomp puts classes in namespaces of its own (f4m_<address>, f4anon), one per file: those do not count when names are compared.
static const char *skip(const char *s) { for (;;) if (!strncmp(s, "f4m_", 4) && strchr(s, '@')) s = strchr(s, '@') + 1; else if (!strncmp(s, "f4anon@", 7)) s += 7; else return s; }
int f4_same_type(const char *a, const char *b) { if (a == b) return 1; for (a += 16, b += 16;; a++, b++) { a = skip(a); b = skip(b); if (*a != *b) return 0; if (!*a) return 1; } }
#define same_type f4_same_type
#ifdef __aarch64__   // in the exe's data offsets count from its start, in our own objects from the field itself (tools/build.py)
#define AT(f) ((uint64_t)&(f) - (uint64_t)f4_image < F4_SIZE ? (const char *)f4_image + (f) : (const char *)&(f) + (int32_t)(f))
#else
#define AT(f) ((const char *)F4_BASE + (f))
#endif
static intptr_t sub_at(const char *obj, const bcd *b) { intptr_t o = b->mdisp; if (b->pdisp >= 0) o += b->pdisp + *(const int32_t *)(*(const char *const *)(obj + b->pdisp) + b->vdisp); return o; }
API void *w___RTDynamicCast(void *in, int32_t vfdelta, void *src, void *dst, int32_t is_ref)
{
    if (!in) return NULL;
    const col *l = ((const col **)*(void ***)in)[-1];
    char *obj = (char *)in - l->off; if (l->cd) obj -= *(int32_t *)((char *)in - l->cd);
    const chd *h = (const chd *)AT(l->chd); const uint32_t *arr = (const uint32_t *)AT(h->bases); intptr_t at = (char *)in - vfdelta - obj; const bcd *down = NULL, *side = NULL; int src_public = 0, many = 0;
    for (uint32_t i = 0; i < h->n; i++) {
        const bcd *t = (const bcd *)AT(arr[i]); if (!same_type(AT(t->type), dst)) continue;
        for (uint32_t k = i + 1; k <= i + t->contained && k < h->n; k++) {
            const bcd *s = (const bcd *)AT(arr[k]); if (!same_type(AT(s->type), src) || sub_at(obj, s) != at) continue;
            if (!(s->attr & 5) && !(t->attr & 0x40 && 0)) { if (!down) down = t; }   // the source is a public base of this one: down to it
        }
        if (same_type(AT(t->type), src) && sub_at(obj, t) == at) down = down ? down : t;
        if (!(t->attr & 3)) { if (side && sub_at(obj, side) != sub_at(obj, t)) many = 1; side = t; }   // private or ambiguous ones do not count
    }
    for (uint32_t i = 0; i < h->n; i++) { const bcd *s = (const bcd *)AT(arr[i]); if (same_type(AT(s->type), src) && sub_at(obj, s) == at && !(s->attr & 1)) src_public = 1; }
    const bcd *r = down ? down : side && !many && src_public ? side : NULL; if (!r) { if (is_ref) { f4_log("a cast to %s is not possible\n", (char *)dst + 16); f4_stop(); } return NULL; }
    return obj + sub_at(obj, r);
}
API int w_type_info_equal(const void *a, const void *b) { return same_type(a, b); }
API void w__purecall(void) { f4_log("a pure virtual function was called\n"); f4_stop(); }
API void w_abort(void) { f4_log("the game called abort\n"); f4_stop(); }
API void *w_EncodePointer(void *p) { return p; }
API void *w_DecodePointer(void *p) { return p; }

// what is to run at the end: kept, and run by f4_run_atexit
typedef API void (*endfn)(void);
static endfn *ends; static uint32_t end_count, end_room;
void f4_big_lock(void); void f4_big_unlock(void);
static int keep(endfn f) { if (end_count == end_room) { uint32_t n = end_room ? end_room * 2 : 1024; void *p = realloc(ends, n * sizeof *ends); if (!p) return -1; ends = p; end_room = n; } ends[end_count++] = f; return 0; }
API int w_atexit(endfn f) { if (f4_testing) return 0; f4_big_lock(); int r = keep(f); f4_big_unlock(); return r; }   // several threads come here: statics inside functions
void f4_run_atexit(void) { for (;;) { f4_big_lock(); endfn f = end_count ? ends[--end_count] : NULL; int more = f != NULL; f4_big_unlock(); if (!more) return; f(); } }
API endfn w__onexit(endfn f) { return w_atexit(f) ? NULL : f; }
API endfn w___dllonexit(endfn f, void ***from, void ***to) { return w_atexit(f) ? NULL : f; }
API void w__lock(int n) { }     // around the list above only; the game's own locks are Windows'
API void w__unlock(int n) { }
