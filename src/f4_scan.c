// scanf and its family as Microsoft's 2012 library does it: long is 4 bytes, wchar_t 2, %I64d; the _s functions take the size of a buffer after its address.
// Compared with the real msvcr110.dll by tests/scan.c.
#define _GNU_SOURCE
#include "f4_text.h"
#include <stdlib.h>
#define ENOMEM_ 12
#define EINVAL_ 22
static int gap(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static int digit(int c) { return c >= '0' && c <= '9'; }
static int hexa(int c) { return digit(c) || ((c | 32) >= 'a' && (c | 32) <= 'f'); }
int f4_vscan(f4_source *s, const void *fmt, int fw, int secure, const char *va)
{
    int count = 0, match = 0, c = 0; int64_t n = 0; size_t i = 0;   // n: characters read; c: the last one looked at
#define F(k) ((unsigned)(fw ? ((const wch *)fmt)[k] : ((const uint8_t *)fmt)[k]))
#define NEXT() (n++, c = s->next(s))
#define BACK() do { n--; if (c != -1) s->back(s, c); } while (0)
    if (!fmt) { f4_bad_parameter("scanf (no format)"); ERR(EINVAL_); return -1; }
    for (unsigned f; (f = F(i)); ) {
        if (gap(f) && f < 256) { while (gap(NEXT())) ; BACK(); while (gap(F(i)) && F(i) < 256) i++; continue; }   // Windows goes on at the end of the text here
        if (f != '%' || F(i + 1) == '%') { if (f == '%') i++; i++; if (NEXT() != (int)f) { BACK(); break; } goto next; }
        i++; int skip = 0, wset = 0, width = 0, size = 0, wide = 0, big = 0; unsigned k;   // size: -1 h, 0, 1 l; wide: 1 w or l, -1 h
        for (;; i++) {
            k = F(i); if (digit(k)) { wset = 1; width = width * 10 + k - '0'; continue; }
            if (k == 'F' || k == 'N') continue; if (k == 'h') { size--; wide--; continue; } if (k == 'w') { wide++; continue; } if (k == 'L') { size++; continue; } if (k == '*') { skip++; continue; }
            if (k == 'l') { if (F(i + 1) == 'l') i++, big = 1; else size++, wide++; continue; }
            if (k == 'I') { if (F(i + 1) == '6' && F(i + 2) == '4') { i += 2; big = 1; continue; } if (F(i + 1) == '3' && F(i + 2) == '2') { i += 2; continue; } unsigned q = F(i + 1); if (q == 'd' || q == 'i' || q == 'o' || q == 'x' || q == 'X') { big = 1; continue; } }
            break;
        }
        void *p = skip ? NULL : (void *)f4_arg(&va); if (!k) break; unsigned conv = k >= 'A' && k <= 'Z' ? k + 32 : k; i++;
        if (!wide) wide = (k == 'S' || k == 'C') ? (fw ? -1 : 1) : (fw ? 1 : -1);
        if (conv != 'n') { if (conv != 'c' && conv != '[') { while (gap(NEXT())) ; } else NEXT(); if (c == -1) { n--; break; } }
        if (wset && !width) { BACK(); break; }
        if (conv == 'c' || conv == 's' || conv == '[') {
            size_t room = ~(size_t)0; if (secure && !skip) { room = (uint32_t)f4_arg(&va); if (!room) { if (wide > 0) *(wch *)p = 0; else *(char *)p = 0; ERR(ENOMEM_); break; } }
            uint8_t set[8192]; int not = 0; char *o = p; size_t have = 0; int got = 0;
            if (conv == 'c') { if (!wset) wset = 1, width = 1; }
            if (conv == '[') {
                memset(set, 0, fw ? sizeof set : 32); if (F(i) == '^') not = 1, i++; unsigned last = 0; if (F(i) == ']') { set[']' >> 3] |= 1 << (']' & 7); last = ']'; i++; }
                for (; F(i) && F(i) != ']'; i++) { unsigned a = F(i); if (a != '-' || !last || F(i + 1) == ']') set[a >> 3] |= 1 << (a & 7), last = a; else { unsigned b = F(++i); if (last > b) { unsigned t = last; last = b; b = t; } for (unsigned x = last; x <= b; x++) set[x >> 3] |= 1 << (x & 7); last = 0; } }
                if (!F(i)) { BACK(); break; } i++;
            }
            size_t limit = room; if (conv != 'c') limit--;   // the place for the end of the text
            for (;;) {
                if (wset && !width) { break; } if (c == -1) break; if (conv == 's' && gap(c)) break; if (conv == '[' && (((c >> 3) < (fw ? 8192 : 32) ? set[c >> 3] >> (c & 7) & 1 : 0) == not)) break;
                if (wset) width--; got = 1;
                if (!skip) { if (have >= limit) { if (wide > 0) *(wch *)p = 0; else *(char *)p = 0; ERR(ENOMEM_); goto end; } if (wide > 0) { wch v = (wch)c; memcpy(o + 2 * have, &v, 2); } else o[have] = (char)c; have++; }
                if (wset && !width) { c = 0; n++; goto whole; } NEXT();
            }
            BACK(); goto taken; whole: n--; taken:
            if (!got) break;
            if (!skip) { count++; if (conv != 'c') { if (wide > 0) { wch z = 0; memcpy(o + 2 * have, &z, 2); } else o[have] = 0; } }
            match++; goto next;
        }
        if (conv == 'n') { if (skip) { match++; goto next; } if (big) *(int64_t *)p = n; else if (size < 0) *(int16_t *)p = (int16_t)n; else *(int32_t *)p = (int32_t)n; match++; goto next; }
        if (!wset) width = 0x7fffffff;
        if (conv == 'd' || conv == 'u' || conv == 'i' || conv == 'o' || conv == 'x' || conv == 'p') {
            int neg = 0, base = conv == 'o' ? 8 : conv == 'x' || conv == 'p' ? 16 : 10, started = 0, done = 0; uint64_t v = 0; if (conv == 'p') big = 1;
            if (c == '-' || c == '+') { neg = c == '-'; if (!--width && wset) done = 1; else NEXT(); }
            if ((conv == 'i' || conv == 'x') && c == '0') {
                NEXT(); if (c == 'x' || c == 'X') { NEXT(); if (wset) { width -= 2; if (width < 1) done = 1; } base = 16; }
                else { started = 1; if (conv != 'x') { if (wset && !--width) done = 2; base = 8;   // the character after a lone 0 is lost, as in the original
                    } else { BACK(); c = '0'; } }
            }
            while (!done) { int d = digit(c) ? c - '0' : base == 16 && hexa(c) ? (c | 32) - 'a' + 10 : 99; if (d >= base) break; started++; v = v * base + d; if (wset && !--width) { done = 2; break; } NEXT(); }
            if (done != 2) BACK(); if (neg) v = 0 - v; if (!started) break; if (skip) { match++; goto next; } count++; match++;
            if (big) *(uint64_t *)p = v; else if (size < 0) *(uint16_t *)p = (uint16_t)v; else *(uint32_t *)p = (uint32_t)v; goto next;
        }
        if (conv == 'e' || conv == 'f' || conv == 'g') {
            char small[400], *b = small; size_t k = 0, room = sizeof small; int started = 0;
#define KEEP(x) do { if (k + 2 > room) { char *q = malloc(room * 2); if (!q) goto end; memcpy(q, b, k); if (b != small) free(b); b = q; room *= 2; } b[k++] = (x); } while (0)
            if (c == '-' || c == '+') { if (c == '-') KEEP('-'); width--; NEXT(); }
            while (digit(c) && width-- > 0) { started++; KEEP(c); NEXT(); }
            if (c == '.' && width-- > 0) { NEXT(); KEEP('.'); while (digit(c) && width-- > 0) { started++; KEEP(c); NEXT(); } }
            if (started && (c == 'e' || c == 'E') && width-- > 0) { int at = (int)k, any = 0; KEEP('e'); NEXT(); if (c == '-' || c == '+') { if (width-- > 0) { if (c == '-') KEEP('-'); NEXT(); } else width++; } while (digit(c) && width-- > 0) { any = 1; KEEP(c); NEXT(); } if (!any) k = at; }
            BACK(); b[k] = 0; if (!started) { if (b != small) free(b); break; }
            if (!skip) { count++; if (size > 0) *(double *)p = strtod(b, NULL); else *(float *)p = strtof(b, NULL); } if (b != small) free(b); match++; goto next;
        }
        BACK(); break;   // not a conversion
    next:
        if (c == -1 && !(F(i) == '%' && F(i + 1) == 'n')) break;
    }
end:
    return c == -1 && !count && !match ? -1 : count;
}
static int next8(f4_source *s) { if (!s->left) return -1; s->left--; const uint8_t *p = s->at; s->at = p + 1; return *p; }
static int next16(f4_source *s) { if (!s->left) return -1; s->left--; const wch *p = s->at; s->at = p + 1; return *p; }
static void back8(f4_source *s, int c) { s->left++; s->at = (const uint8_t *)s->at - 1; }
static void back16(f4_source *s, int c) { s->left++; s->at = (const wch *)s->at - 1; }
static int text(const char *t, const char *f, int secure, const char *va) { if (!t || !f) { f4_bad_parameter("sscanf"); ERR(EINVAL_); return -1; } f4_source s = {next8, back8, t, (int64_t)strlen(t)}; return f4_vscan(&s, f, 0, secure, va); }
int f4_vsscanf(const char *t, const char *f, const char *va) { return text(t, f, 0, va); }
int f4_vsscanf_s(const char *t, const char *f, const char *va) { return text(t, f, 1, va); }
int f4_vswscanf_s(const wch *t, const wch *f, const char *va) { if (!t || !f) { f4_bad_parameter("swscanf_s"); ERR(EINVAL_); return -1; } int64_t n = 0; while (t[n]) n++; f4_source s = {next16, back16, t, n}; return f4_vscan(&s, f, 1, 1, va); }
API int w_sscanf(void); F4_VARIADIC(sscanf, 2, f4_vsscanf)
API int w_sscanf_s(void); F4_VARIADIC(sscanf_s, 2, f4_vsscanf_s)
API int w_swscanf_s(void); F4_VARIADIC(swscanf_s, 2, f4_vswscanf_s)
