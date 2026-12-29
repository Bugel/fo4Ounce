// printf and its family with the behaviour of Microsoft's 2012 library: long is 4 bytes, wchar_t is 2, %I64d, three-digit exponents, 1.#INF, and 17 correct
// digits followed by zeros. Compared with the real msvcr110.dll by tests/format.c.
#define _GNU_SOURCE
#include "f4_text.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define EINVAL_ 22
#define ERANGE_ 34
void f4_bad_parameter(const char *where) { f4_log("a call to %s with arguments Windows does not accept (from %p)\n", where, __builtin_return_address(0)); }

// ---- where the text goes
static void full(f4_sink *s) { if (s->flush) { s->flush(s, s->base, s->at - s->base); s->at = s->base; } }
static void put1(f4_sink *s, unsigned c)
{
    s->total++; size_t w = s->wide ? 2 : 1;
    if ((size_t)(s->end - s->at) < w) { full(s); if ((size_t)(s->end - s->at) < w) return; }
    if (s->wide) { wch v = (wch)c; memcpy(s->at, &v, 2); } else *s->at = (char)c; s->at += w;
}
static void puts_(f4_sink *s, const char *p, size_t n)
{
    if (s->wide) { while (n--) put1(s, (uint8_t)*p++); return; }
    s->total += n; while (n) { size_t k = s->end - s->at; if (!k) { full(s); k = s->end - s->at; if (!k) return; } if (k > n) k = n; memcpy(s->at, p, k); s->at += k; p += k; n -= k; }
}
static void pad(f4_sink *s, int c, int64_t n)
{
    if (n <= 0) return; if (s->wide) { while (n--) put1(s, c); return; }
    s->total += n; while (n) { int64_t k = s->end - s->at; if (!k) { full(s); k = s->end - s->at; if (!k) return; } if (k > n) k = n; memset(s->at, c, k); s->at += k; n -= k; }
}
static void putw_(f4_sink *s, const wch *p, size_t n) { while (n--) { if (!s->wide && *p > 255) { s->failed = 1; ERR(42); return; } put1(s, *p++); } }   // the "C" locale has 256 characters

// ---- floating point
int f4_digits17(double x, char d[18], int *decpt)
{
    uint64_t b; memcpy(&b, &x, 8); int e = b >> 52 & 2047; uint64_t m = b & 0xfffffffffffffull; if (e) m |= 1ull << 52; else e = 1; e -= 1075;
    memset(d, '0', 17); d[17] = 0; *decpt = 0; if (!m) return 0;
    char t[64]; int n = 0, more = 0, at;   // t: the digits, more: something follows them, at: the place of the decimal point
    if (e >= 0 && e <= 70) { unsigned __int128 v = (unsigned __int128)m << e; char r[48]; int k = 0; while (v) { r[k++] = '0' + (int)(v % 10); v /= 10; } at = k; while (k && n < 19) t[n++] = r[--k]; while (k) more |= r[--k] != '0'; }
    else if (e < 0 && e >= -120) {
        uint64_t w = e > -64 ? m >> -e : 0; unsigned __int128 f = (unsigned __int128)m & (((unsigned __int128)1 << -e) - 1); char r[24]; int k = 0;
        while (w) { r[k++] = '0' + (int)(w % 10); w /= 10; } at = k; while (k) t[n++] = r[--k];
        while (f && n < 19) { f *= 10; int c = (int)(f >> -e); f &= ((unsigned __int128)1 << -e) - 1; if (!n && !c) at--; else t[n++] = '0' + c; }
        more = f != 0;
    } else {
        char q[80]; snprintf(q, sizeof q, "%.50e", fabs(x)); t[n++] = q[0]; for (int i = 2; n < 40; i++) t[n++] = q[i]; at = atoi(strchr(q, 'e') + 1) + 1; more = 1; int z = 1; for (int i = n; i < 51; i++) z &= q[i + 1] == '0';
        if (z) { more = 0; while (n > 18 && t[n - 1] == '0') n--; }
    }
    while (n < 18) t[n++] = '0';
    memcpy(d, t, 17); int up = t[17] > '5'; if (t[17] == '5') { up = more; for (int i = 18; i < n; i++) up |= t[i] != '0'; }   // exactly half goes down (in the original it goes by the error of its 96-bit multiplications, mostly down)
    if (up) { int i = 16; while (i >= 0 && d[i] == '9') d[i--] = '0'; if (i >= 0) d[i]++; else { d[0] = '1'; at++; } }
    *decpt = at; return 1;
}
// The first n digits of d in out, rounded by the digit after them; decpt grows when a digit is gained.
static void cut(const char *d, int64_t n, char *out, int *decpt)
{
    if (n < 0) { *out = 0; return; } out[0] = '0'; char *p = out + 1; int64_t left = n; while (left > 0) { *p++ = *d ? *d++ : '0'; left--; } *p = 0;
    if (*d >= '5') { char *q = p - 1; while (*q == '9') *q-- = '0'; ++*q; }
    if (out[0] == '1') { ++*decpt; out[n > 0 ? n : 1] = 0; } else memmove(out, out + 1, n + 1);
}
static int hexfloat(double x, int prec, int upper, int alt, char *o)   // the part after the sign
{
    uint64_t b; memcpy(&b, &x, 8); int e = b >> 52 & 2047; uint64_t m = b & 0xfffffffffffffull; char *s = o; const char *h = upper ? "0123456789ABCDEF" : "0123456789abcdef"; int lead = e != 0;
    if (!e) e = m ? 1 - 1023 : 0; else e -= 1023;
    if (prec < 13) { int sh = 4 * (13 - prec); uint64_t cutoff = m >> (sh - 4) & 15; uint64_t v = ((uint64_t)lead << 52 | m); v >>= sh; if (cutoff > 8) v++; v <<= sh; lead = (int)(v >> 52); m = v & 0xfffffffffffffull; }
    *o++ = '0'; *o++ = upper ? 'X' : 'x'; *o++ = '0' + lead; if (prec > 0 || alt) *o++ = '.';
    for (int i = 0; i < prec; i++) *o++ = i < 13 ? h[m >> (48 - 4 * i) & 15] : '0';
    *o++ = upper ? 'P' : 'p'; *o++ = e < 0 ? '-' : '+'; o += sprintf(o, "%d", e < 0 ? -e : e); return (int)(o - s);
}
static char *real(double x, int conv, int prec, int alt, char *buf, size_t room, int *len)   // without the sign; buf, or memory to free
{
    int low = conv | 32, upper = conv != low; char dig[24]; int dp; size_t need = 400 + (size_t)prec * 2; char *o = buf; if (need * 2 > room) { o = malloc(need * 2); if (!o) { *len = 0; return buf; } } char *t = o + need;
    if (low == 'a' && isfinite(x)) { *len = hexfloat(x, prec, upper, alt, o); return o; }
    if (isinf(x)) strcpy(dig, "1#INF"), dp = 1; else if (isnan(x)) { uint64_t b; memcpy(&b, &x, 8); strcpy(dig, b == 0xfff8000000000000ull ? "1#IND" : b >> 51 & 1 ? "1#QNAN" : "1#SNAN"); dp = 1; } else f4_digits17(x, dig, &dp);
    int zero = x == 0, hex = low == 'a'; char *p = o; if (hex) low = 'e', *p++ = '0', *p++ = upper ? 'X' : 'x';   // only for infinity and NaN
    int crop = low == 'g' && !alt, e = low == 'e'; int64_t nd = prec;   // nd: digits after the point
    if (low == 'g') { if (!prec) prec = 1; cut(dig, prec, t, &dp); int mag = dp - 1; e = mag < -4 || mag >= prec; nd = e ? prec - 1 : (int64_t)prec - dp; if (nd < 0) nd = 0; size_t k = strlen(t); while ((int64_t)k < prec) t[k++] = '0'; t[k] = 0; }
    else cut(dig, e ? (int64_t)prec + 1 : (int64_t)prec + dp, t, &dp);
    const char *q = t; size_t have = strlen(t);
#define DIGIT() (have ? have--, *q++ : '0')
    if (e) { *p++ = DIGIT(); if (nd > 0 || alt) *p++ = '.'; for (int64_t i = 0; i < nd; i++) *p++ = DIGIT(); }
    else {
        if (dp <= 0) *p++ = '0'; else for (int i = 0; i < dp; i++) *p++ = DIGIT();
        if (nd > 0 || alt) *p++ = '.'; for (int64_t i = 0; i < nd; i++) *p++ = dp < 0 && i < -(int64_t)dp ? '0' : DIGIT();
    }
    if (crop && nd > 0) { while (p[-1] == '0') p--; if (p[-1] == '.') p--; }
    if (hex) *p++ = upper ? 'P' : 'p', *p++ = '+', *p++ = '0';
    else if (e) { int v = zero ? 0 : dp - 1; *p++ = upper ? 'E' : 'e'; *p++ = v < 0 ? '-' : '+'; if (v < 0) v = -v; if (v >= 1000) *p++ = '0' + v / 1000; *p++ = '0' + v / 100 % 10; *p++ = '0' + v / 10 % 10; *p++ = '0' + v % 10; }
    *len = (int)(p - o); return o;
}

// ---- the format
static unsigned get(const void *f, int wide, size_t i) { return wide ? ((const wch *)f)[i] : ((const uint8_t *)f)[i]; }
int f4_vformat(f4_sink *s, const void *fmt, int fw, const char *va)
{
    size_t i = 0; unsigned c; enum { S_, H_, L_, LL_, W_ };
    if (!fmt) { f4_bad_parameter("printf (no format)"); ERR(EINVAL_); return -1; }
    for (;;) {
        if (!fw) { const char *p = (const char *)fmt + i; const char *q = strchrnul(p, '%'); if (q != p) puts_(s, p, q - p); i += q - p; }
        c = get(fmt, fw, i); if (!c) break; if (c != '%') { put1(s, c); i++; continue; } i++;
        int left = 0, plus = 0, space = 0, alt = 0, zero = 0, size = S_; int64_t width = 0; int prec = -1;
        for (;; i++) { c = get(fmt, fw, i); if (c == '-') left = 1; else if (c == '+') plus = 1; else if (c == ' ') space = 1; else if (c == '#') alt = 1; else if (c == '0') zero = 1; else break; }
        if (c == '*') { width = (int32_t)f4_arg(&va); if (width < 0) left = 1, width = -width; c = get(fmt, fw, ++i); } else while (c >= '0' && c <= '9') { width = (int32_t)(width * 10 + c - '0'); c = get(fmt, fw, ++i); }
        if (c == '.') { prec = 0; c = get(fmt, fw, ++i); if (c == '*') { prec = (int32_t)f4_arg(&va); if (prec < 0) prec = -1; c = get(fmt, fw, ++i); } else while (c >= '0' && c <= '9') { prec = prec * 10 + (c - '0'); c = get(fmt, fw, ++i); } }
        for (;;) {
            if (c == 'h') size = H_; else if (c == 'w') size = W_; else if (c == 'l') { if (get(fmt, fw, i + 1) == 'l') size = LL_, i++; else size = L_; } else if (c == 'L') ;
            else if (c == 'I') { unsigned a = get(fmt, fw, i + 1), b = a ? get(fmt, fw, i + 2) : 0; if (a == '6' && b == '4') size = LL_, i += 2; else if (a == '3' && b == '2') size = S_, i += 2; else if (a && strchr("diouxX", a) && a < 128) size = LL_; else break; }
            else break;
            c = get(fmt, fw, ++i);
        }
        if (!c) { break; } i++;
        char small[2048], sign = 0; const char *text = NULL; int n = 0; char *mem = NULL;
        switch (c) {
        case 'c': case 'C': {
            unsigned v = (unsigned)f4_arg(&va); int w = size == H_ ? 0 : size == L_ || size == W_ ? 1 : (c == 'C') != fw; v &= w ? 0xffff : 0xff;
            if (!left) pad(s, zero ? '0' : ' ', width - 1); if (w && !s->wide && v > 255) { ERR(42); if (!left) {} } else put1(s, v); if (left) pad(s, ' ', width - 1); continue; }
        case 'Z': { struct { uint16_t len, max; const void *b; } z = {0}; const void *p; uint64_t a = f4_arg(&va); if (a) memcpy(&z, (void *)a, 16); p = z.b; int w = size == L_ || size == W_; if (!p) { p = "(null)"; z.len = 6; w = 0; } n = w ? z.len / 2 : z.len;
            if (!left) pad(s, zero ? '0' : ' ', width - n); if (w) putw_(s, p, n); else puts_(s, p, n); if (left) pad(s, ' ', width - n); break; }
        case 's': case 'S': {
            const void *p = (const void *)f4_arg(&va); int w = size == H_ ? 0 : size == L_ || size == W_ ? 1 : (c == 'S') != fw; size_t max = prec < 0 ? 0x7fffffff : (size_t)prec, k = 0; if (!p) p = "(null)", w = 0;
            if (w) { const wch *q = p; while (k < max && q[k]) k++; } else k = strnlen(p, max);
            if (!left) pad(s, zero ? '0' : ' ', width - (int64_t)k); if (w) putw_(s, p, k); else puts_(s, p, k); if (left && !s->failed) pad(s, ' ', width - (int64_t)k); break; }
        case 'n': f4_arg(&va); f4_bad_parameter("printf with %n"); ERR(EINVAL_); return -1;
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'p': {
            uint64_t v = f4_arg(&va); int base = c == 'o' ? 8 : c == 'x' || c == 'X' || c == 'p' ? 16 : 10, sg = c == 'd' || c == 'i'; const char *h = c == 'x' ? "0123456789abcdef" : "0123456789ABCDEF"; char pre[2]; int np = 0, neg = 0;
            if (c == 'p') { prec = 16; size = LL_; }
            if (size == H_) v = sg ? (uint64_t)(int64_t)(int16_t)v : (uint16_t)v; else if (size != LL_) v = sg ? (uint64_t)(int64_t)(int32_t)v : (uint32_t)v;
            if (sg && (int64_t)v < 0) neg = 1, v = 0 - v; if (prec >= 0) zero = 0; else prec = 1; if (left) zero = 0;
            char *e = small + sizeof small, *q = e; int nz = v != 0; while (v) { *--q = h[v % base]; v /= base; } n = (int)(e - q);
            int64_t z = prec - n; if (z < 0) z = 0; if (base == 8 && alt && !z && (!n || *q != '0')) z = 1;
            if (alt && base == 16 && nz) pre[np++] = '0', pre[np++] = c == 'x' ? 'x' : 'X'; if (sg) { if (neg) pre[np++] = '-'; else if (plus) pre[np++] = '+'; else if (space) pre[np++] = ' '; }
            int64_t p = width - n - z - np; if (!left && !zero) pad(s, ' ', p); puts_(s, pre, np); if (zero) pad(s, '0', p); pad(s, '0', z); puts_(s, q, n); if (left) pad(s, ' ', p); continue; }
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A': {
            uint64_t v = f4_arg(&va); double x; memcpy(&x, &v, 8); if (prec < 0) prec = 6; if (v >> 63) sign = '-'; else if (plus) sign = '+'; else if (space) sign = ' ';
            text = real(x, c == 'F' ? 'f' : c, prec, alt, small, sizeof small, &n); if (text != small) mem = (char *)text; int64_t p = width - n - !!sign;
            if (left) zero = 0; if (!left && !zero) pad(s, ' ', p); if (sign) put1(s, sign); if (zero) pad(s, '0', p); puts_(s, text, n); if (left) pad(s, ' ', p); free(mem); break; }
        default: put1(s, c); 
        }
        if (s->failed) return -1;
    }
    if (s->flush) full(s); return s->total > 0x7fffffff ? -1 : (int)s->total;
}

// ---- into memory
static int into(void *buf, size_t n, const void *f, int wide, const char *va, int64_t *want) { f4_sink s = {0}; size_t w = wide ? 2 : 1; s.wide = wide; s.base = s.at = buf; s.end = (char *)buf + (n > (size_t)PTRDIFF_MAX / 2 ? (size_t)PTRDIFF_MAX / 2 - ((size_t)buf >> 1) : n * w); int r = f4_vformat(&s, f, wide, va); *want = r < 0 ? -1 : s.total; return r; }
#define END(b, n, i) do { if ((size_t)(i) < (n)) (b)[i] = 0; } while (0)
API int w__vsnprintf(char *b, size_t n, const char *f, const char *va) { int64_t t; if (!f || (!b && n)) { f4_bad_parameter("_vsnprintf"); ERR(EINVAL_); return -1; } int r = into(b, n, f, 0, va, &t); if (!b) return r; if (r < 0) { if (n) b[0] = 0; return -1; } if ((size_t)t >= n) ERR(ERANGE_); if ((size_t)t > n) return -1; END(b, n, t); return r; }
API int w__vsnprintf_l(char *b, size_t n, const char *f, void *loc, const char *va) { return w__vsnprintf(b, n, f, va); }
API int w_vsprintf(char *b, const char *f, const char *va) { return w__vsnprintf(b, 0x7fffffff, f, va); }
API int w__vsprintf_l(char *b, const char *f, void *loc, const char *va) { return w_vsprintf(b, f, va); }
API int w_vsprintf_s(char *b, size_t n, const char *f, const char *va)
{
    int64_t t; if (!f || !b || !n) { f4_bad_parameter("vsprintf_s"); ERR(EINVAL_); return -1; } int r = into(b, n, f, 0, va, &t);
    if (r < 0) { b[0] = 0; return -1; } if ((size_t)t >= n) { b[0] = 0; f4_bad_parameter("vsprintf_s (the text does not fit)"); ERR(ERANGE_); return -1; } b[t] = 0; return r;
}
API int w__vsnprintf_s(char *b, size_t n, size_t count, const char *f, const char *va)
{
    int64_t t; if (!f) { f4_bad_parameter("_vsnprintf_s"); ERR(EINVAL_); return -1; } if (!count && !b && !n) return 0; if (!b || !n) { f4_bad_parameter("_vsnprintf_s"); ERR(EINVAL_); return -1; }
    int r = into(b, n, f, 0, va, &t); if (r < 0) { b[0] = 0; return -1; }
    if (count != TRUNCATE_ && count < n) { if ((size_t)t <= count) { b[t] = 0; return r; } b[count] = 0; return -1; }
    if ((size_t)t < n) { b[t] = 0; return r; } if (count == TRUNCATE_) { b[n - 1] = 0; return -1; } b[0] = 0; f4_bad_parameter("_vsnprintf_s (the text does not fit)"); ERR(ERANGE_); return -1;
}
API int w__vswprintf_c_l(wch *b, size_t n, const wch *f, void *loc, const char *va) { int64_t t; if (!f || !b || !n) { f4_bad_parameter("_vswprintf_c"); ERR(EINVAL_); return -1; } int r = into(b, n, f, 1, va, &t); if (r < 0) { b[0] = 0; return -1; } if ((size_t)t >= n) { b[n - 1] = 0; ERR(ERANGE_); return -1; } b[t] = 0; return r; }
API int w_sprintf(void); F4_VARIADIC(sprintf, 2, w_vsprintf)
API int w_sprintf_s(void); F4_VARIADIC(sprintf_s, 3, w_vsprintf_s)
API int w__snprintf(void); F4_VARIADIC(_snprintf, 3, w__vsnprintf)
