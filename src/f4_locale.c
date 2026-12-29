// Code pages (1252, UTF-8), the C locale's wide characters, error texts, and the few questions about country and language. wchar_t is 2 bytes.
#define _GNU_SOURCE
#include "f4_fs.h"
#include "f4_text.h"
#include <stdio.h>
#include <stdlib.h>
#define EINVAL_ 22
#define EILSEQ_ 42
#define ERANGE_ 34
static const uint16_t high[32] = {0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x8d, 0x17d, 0x8f, 0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178};
static int64_t len16(const wch *s) { int64_t n = 0; while (s[n]) n++; return n; }
static int fail(uint32_t e) { f4_set_error(e); return 0; }
static int page(uint32_t cp) { return cp == 65001 ? 2 : cp == 0 || cp == 1 || cp == 3 || cp == 1252 || cp == 28591 || cp == 20127 || cp == 437 || cp == 850 ? 1 : 0; }   // 1: Western, 2: UTF-8
API int w_MultiByteToWideChar(uint32_t cp, uint32_t flags, const char *s, int n, wch *d, int dn)
{
    int p = page(cp), k = 0; if (!s || !n || dn < 0 || (dn && !d)) return fail(87); if (!p) { f4_log("MultiByteToWideChar: code page %u is not known\n", cp); return fail(87); } int64_t left = n < 0 ? (int64_t)strlen(s) + 1 : n; const uint8_t *q = (const uint8_t *)s, *e = q + left;
#define OUT(v) do { if (dn) { if (k >= dn) return fail(122); d[k] = (wch)(v); } k++; } while (0)
    while (q < e) {
        unsigned c = *q++; if (p == 1) { OUT(c >= 0x80 && c < 0xa0 ? high[c - 0x80] : c); continue; } if (c < 0x80) { OUT(c); continue; }
        int m = c >= 0xc2 && c < 0xe0 ? 1 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : 0, i = 0; unsigned v = c & (0x3f >> m); for (; i < m && q + i < e && (q[i] & 0xc0) == 0x80; i++) { unsigned t = q[i]; if (!i && ((c == 0xe0 && t < 0xa0) || (c == 0xed && t >= 0xa0) || (c == 0xf0 && t < 0x90) || (c == 0xf4 && t >= 0x90))) break; v = v << 6 | (t & 63); }
        if (!m || i < m) { if (flags & 8) return fail(1113); OUT(0xfffd); q += i; continue; } q += m; if (v >= 0x10000) { OUT(0xd800 | (v - 0x10000) >> 10); OUT(0xdc00 | (v & 0x3ff)); } else OUT(v);
    }
    return k;
}
// What 1252 has in place of characters it lacks ("best fit"), as the PC gave it
static const struct { uint16_t c; uint8_t b; } near_[] = {
    {0x100,65},{0x101,97},{0x102,65},{0x103,97},{0x104,65},{0x105,97},{0x106,67},{0x107,99},{0x108,67},{0x109,99},{0x10a,67},{0x10b,99},{0x10c,67},
    {0x10d,99},{0x10e,68},{0x10f,100},{0x110,208},{0x111,100},{0x112,69},{0x113,101},{0x114,69},{0x115,101},{0x116,69},{0x117,101},{0x118,69},{0x119,101},
    {0x11a,69},{0x11b,101},{0x11c,71},{0x11d,103},{0x11e,71},{0x11f,103},{0x120,71},{0x121,103},{0x122,71},{0x123,103},{0x124,72},{0x125,104},{0x126,72},
    {0x127,104},{0x128,73},{0x129,105},{0x12a,73},{0x12b,105},{0x12c,73},{0x12d,105},{0x12e,73},{0x12f,105},{0x130,73},{0x131,105},{0x134,74},{0x135,106},
    {0x136,75},{0x137,107},{0x139,76},{0x13a,108},{0x13b,76},{0x13c,108},{0x13d,76},{0x13e,108},{0x141,76},{0x142,108},{0x143,78},{0x144,110},{0x145,78},
    {0x146,110},{0x147,78},{0x148,110},{0x14c,79},{0x14d,111},{0x14e,79},{0x14f,111},{0x150,79},{0x151,111},{0x154,82},{0x155,114},{0x156,82},{0x157,114},
    {0x158,82},{0x159,114},{0x15a,83},{0x15b,115},{0x15c,83},{0x15d,115},{0x15e,83},{0x15f,115},{0x162,84},{0x163,116},{0x164,84},{0x165,116},{0x166,84},
    {0x167,116},{0x168,85},{0x169,117},{0x16a,85},{0x16b,117},{0x16c,85},{0x16d,117},{0x16e,85},{0x16f,117},{0x170,85},{0x171,117},{0x172,85},{0x173,117},
    {0x174,87},{0x175,119},{0x176,89},{0x177,121},{0x179,90},{0x17a,122},{0x17b,90},{0x17c,122},{0x180,98},{0x189,208},{0x191,131},{0x197,73},{0x19a,108},
    {0x19f,79},{0x1a0,79},{0x1a1,111},{0x1ab,116},{0x1ae,84},{0x1af,85},{0x1b0,117},{0x1b6,122},{0x1c0,124},{0x1c3,33},{0x1cd,65},{0x1ce,97},{0x1cf,73},
    {0x1d0,105},{0x1d1,79},{0x1d2,111},{0x1d3,85},{0x1d4,117},{0x1d5,85},{0x1d6,117},{0x1d7,85},{0x1d8,117},{0x1d9,85},{0x1da,117},{0x1db,85},{0x1dc,117},
    {0x1de,65},{0x1df,97},{0x1e4,71},{0x1e5,103},{0x1e6,71},{0x1e7,103},{0x1e8,75},{0x1e9,107},{0x1ea,79},{0x1eb,111},{0x1ec,79},{0x1ed,111},{0x1f0,106},
    {0x261,103},{0x2b9,39},{0x2ba,34},{0x2bc,39},{0x2c4,94},{0x2c8,39},{0x2c9,175},{0x2ca,180},{0x2cb,96},{0x2cd,95},{0x2da,176},{0x300,96},{0x301,180},
    {0x302,94},{0x303,126},{0x304,175},{0x305,175},{0x308,168},{0x30a,176},{0x30e,34},{0x327,184},{0x331,95},{0x332,95},{0x37e,59},{0x393,71},{0x398,84},
    {0x3a3,83},{0x3a6,70},{0x3a9,79},{0x3b1,97},{0x3b2,223},{0x3b4,100},{0x3b5,101},{0x3bc,181},{0x3c0,112},{0x3c3,115},{0x3c4,116},{0x3c6,102},
    {0x4bb,104},{0x589,58},{0x66a,37},{0x2000,32},{0x2001,32},{0x2002,32},{0x2003,32},{0x2004,32},{0x2005,32},{0x2006,32},{0x2010,45},{0x2011,45},
    {0x2017,61},{0x2024,183},{0x2032,39},{0x2035,96},{0x2044,47},{0x2070,176},{0x2074,52},{0x2075,53},{0x2076,54},{0x2077,55},{0x2078,56},{0x207f,110},
    {0x2080,48},{0x2081,49},{0x2082,50},{0x2083,51},{0x2084,52},{0x2085,53},{0x2086,54},{0x2087,55},{0x2088,56},{0x2089,57},{0x20a1,162},{0x20a4,163},
    {0x20a7,80},{0x2102,67},{0x2107,69},{0x210a,103},{0x210b,72},{0x210c,72},{0x210d,72},{0x210e,104},{0x2110,73},{0x2111,73},{0x2112,76},{0x2113,108},
    {0x2115,78},{0x2118,80},{0x2119,80},{0x211a,81},{0x211b,82},{0x211c,82},{0x211d,82},{0x2124,90},{0x2128,90},{0x212a,75},{0x212b,197},{0x212c,66},
    {0x212d,67},{0x212e,101},{0x212f,101},{0x2130,69},{0x2131,70},{0x2133,77},{0x2134,111},{0x2205,216},{0x2212,45},{0x2213,177},{0x2215,47},{0x2216,92},
    {0x2217,42},{0x2218,176},{0x2219,183},{0x221a,118},{0x221e,56},{0x2223,124},{0x2229,110},{0x2236,58},{0x223c,126},{0x2248,152},{0x2261,61},
    {0x2264,61},{0x2265,61},{0x226a,171},{0x226b,187},{0x22c5,183},{0x2302,166},{0x2303,94},{0x2310,172},{0x2320,40},{0x2321,41},{0x2329,60},{0x232a,62},
    {0x2500,45},{0x2502,166},{0x250c,43},{0x2510,43},{0x2514,43},{0x2518,43},{0x251c,43},{0x2524,166},{0x252c,45},{0x2534,45},{0x253c,43},{0x2550,45},
    {0x2551,166},{0x2552,43},{0x2553,43},{0x2554,43},{0x2555,43},{0x2556,43},{0x2557,43},{0x2558,43},{0x2559,43},{0x255a,43},{0x255b,43},{0x255c,43},
    {0x255d,43},{0x255e,166},{0x255f,166},{0x2560,166},{0x2561,166},{0x2562,166},{0x2563,166},{0x2564,45},{0x2565,45},{0x2566,45},{0x2567,45},{0x2568,45},
    {0x2569,45},{0x256a,43},{0x256b,43},{0x256c,43},{0x2580,175},{0x2584,95},{0x2588,166},{0x258c,166},{0x2590,166},{0x2591,166},{0x2592,166},
    {0x2593,166},{0x25a0,166},{0x263c,164},{0x2758,124},{0x3000,32},{0x3008,60},{0x3009,62},{0x300a,171},{0x300b,187},{0x301a,91},{0x301b,93},
    {0x30fb,183},{0xff01,33},{0xff02,34},{0xff03,35},{0xff04,36},{0xff05,37},{0xff06,38},{0xff07,39},{0xff08,40},{0xff09,41},{0xff0a,42},{0xff0b,43},
    {0xff0c,44},{0xff0d,45},{0xff0e,46},{0xff0f,47},{0xff10,48},{0xff11,49},{0xff12,50},{0xff13,51},{0xff14,52},{0xff15,53},{0xff16,54},{0xff17,55},
    {0xff18,56},{0xff19,57},{0xff1a,58},{0xff1b,59},{0xff1c,60},{0xff1d,61},{0xff1e,62},{0xff20,64},{0xff21,65},{0xff22,66},{0xff23,67},{0xff24,68},
    {0xff25,69},{0xff26,70},{0xff27,71},{0xff28,72},{0xff29,73},{0xff2a,74},{0xff2b,75},{0xff2c,76},{0xff2d,77},{0xff2e,78},{0xff2f,79},{0xff30,80},
    {0xff31,81},{0xff32,82},{0xff33,83},{0xff34,84},{0xff35,85},{0xff36,86},{0xff37,87},{0xff38,88},{0xff39,89},{0xff3a,90},{0xff3b,91},{0xff3c,92},
    {0xff3d,93},{0xff3e,94},{0xff3f,95},{0xff40,96},{0xff41,97},{0xff42,98},{0xff43,99},{0xff44,100},{0xff45,101},{0xff46,102},{0xff47,103},{0xff48,104},
    {0xff49,105},{0xff4a,106},{0xff4b,107},{0xff4c,108},{0xff4d,109},{0xff4e,110},{0xff4f,111},{0xff50,112},{0xff51,113},{0xff52,114},{0xff53,115},
    {0xff54,116},{0xff55,117},{0xff56,118},{0xff57,119},{0xff58,120},{0xff59,121},{0xff5a,122},{0xff5b,123},{0xff5c,124},{0xff5d,125},{0xff5e,126},};
static int to1252(unsigned c, int exact)
{
    if (c < 0x80 || (c >= 0xa0 && c < 0x100)) return c; for (int i = 0; i < 32; i++) if (high[i] == c) return 0x80 + i; if (exact) return -1;
    int l = 0, h = sizeof near_ / sizeof *near_; while (l < h) { int m = (l + h) / 2; if (near_[m].c < c) l = m + 1; else h = m; } return l < (int)(sizeof near_ / sizeof *near_) && near_[l].c == c ? near_[l].b : -1;
}
API int w_WideCharToMultiByte(uint32_t cp, uint32_t flags, const wch *s, int n, char *d, int dn, const char *def, int *used)
{
    int p = page(cp), k = 0; if (!s || !n || dn < 0 || (dn && !d) || (p == 2 && (def || used))) return fail(87); if (!p) { f4_log("WideCharToMultiByte: code page %u is not known\n", cp); return fail(87); } int64_t left = n < 0 ? len16(s) + 1 : n; if (used) *used = 0;
#undef OUT
#define OUT(v) do { if (dn) { if (k >= dn) return fail(122); d[k] = (char)(v); } k++; } while (0)
    for (int64_t i = 0; i < left; i++) {
        unsigned c = s[i]; if (p == 1) { int b = to1252(c, flags & 0x400); if (b < 0) { if (used) *used = 1; b = def ? (uint8_t)*def : '?'; } OUT(b); continue; }
        if (c >= 0xd800 && c < 0xe000) { if (c < 0xdc00 && i + 1 < left && s[i + 1] >= 0xdc00 && s[i + 1] < 0xe000) c = 0x10000 + ((c - 0xd800) << 10) + (s[++i] - 0xdc00); else { if (flags & 0x80) return fail(1113); c = 0xfffd; } }
        uint8_t t[4]; int m = 0; if (c < 0x80) t[m++] = c; else if (c < 0x800) t[m++] = 0xc0 | c >> 6, t[m++] = 0x80 | (c & 63); else if (c < 0x10000) t[m++] = 0xe0 | c >> 12, t[m++] = 0x80 | (c >> 6 & 63), t[m++] = 0x80 | (c & 63); else t[m++] = 0xf0 | c >> 18, t[m++] = 0x80 | (c >> 12 & 63), t[m++] = 0x80 | (c >> 6 & 63), t[m++] = 0x80 | (c & 63);
        if (dn && k + m > dn) return fail(122); for (int j = 0; j < m; j++) OUT(t[j]);
    }
    return k;
}

// ---- the C locale: a character is a byte is a wchar_t up to 255
API size_t w_mbstowcs(wch *d, const char *s, size_t n) { if (!s) { f4_bad_parameter("mbstowcs"); ERR(EINVAL_); return -1; } if (!d) return strlen(s); size_t i = 0; for (; i < n; i++) if (!(d[i] = (uint8_t)s[i])) break; return i; }
API size_t w_wcstombs(char *d, const wch *s, size_t n) { if (!s) { f4_bad_parameter("wcstombs"); ERR(EINVAL_); return -1; } size_t i = 0; for (; !d || i < n; i++) { if (s[i] > 255) { ERR(EILSEQ_); return -1; } if (d) d[i] = (char)s[i]; if (!s[i]) break; } return i; }
API int w_mbsrtowcs_s(size_t *done, wch *d, size_t dn, const char **s, size_t n, void *state)
{
    if (done) *done = -1; if ((!d) != (!dn) || !s || !*s) { f4_bad_parameter("mbsrtowcs_s"); if (d && dn) *d = 0; return ERR(EINVAL_); } size_t l = strlen(*s); if (!d) { if (done) *done = l + 1; return 0; } size_t want = l < n ? l : n; if (n == TRUNCATE_ && want >= dn) want = dn - 1, l = want; else if (want >= dn) { *d = 0; f4_bad_parameter("mbsrtowcs_s (the text does not fit)"); return ERR(ERANGE_); }
    for (size_t i = 0; i < want; i++) d[i] = (uint8_t)(*s)[i]; d[want] = 0; int cut = n == TRUNCATE_ && (*s)[want]; if (done) *done = want + 1; *s = (*s)[want] || want == n ? *s + want : NULL; return cut ? 80 : 0;
}
API int w_wcsrtombs_s(size_t *done, char *d, size_t dn, const wch **s, size_t n, void *state)
{
    if (done) *done = -1; if ((!d) != (!dn) || !s || !*s) { f4_bad_parameter("wcsrtombs_s"); if (d && dn) *d = 0; return ERR(EINVAL_); } size_t l = 0; for (; (*s)[l] && (!d || l < n); l++) if ((*s)[l] > 255) { if (d) *d = 0; return ERR(EILSEQ_); } if (!d) { if (done) *done = l + 1; return 0; } size_t want = l; if (n == TRUNCATE_ && want >= dn) want = dn - 1; else if (want >= dn) { *d = 0; f4_bad_parameter("wcsrtombs_s (the text does not fit)"); return ERR(ERANGE_); }
    for (size_t i = 0; i < want; i++) d[i] = (char)(*s)[i]; d[want] = 0; int cut = n == TRUNCATE_ && (*s)[want]; if (done) *done = want + 1; *s = (*s)[want] || want == n ? *s + want : NULL; return cut ? 80 : 0;
}
API wch *w_wcstok(wch *s, const wch *sep) { static __thread wch *at; if (!s) s = at; if (!s) return NULL; const wch *q; for (; *s; s++) { for (q = sep; *q && *q != *s; q++) ; if (!*q) break; } if (!*s) { at = s; return NULL; } wch *r = s; for (; *s; s++) { for (q = sep; *q && *q != *s; q++) ; if (*q) { *s++ = 0; break; } } at = s; return r; }
static wch wempty[1], wpoint[2] = {'.'}; static struct { char *c[10]; char n[8]; wch *w[8]; } conv = {{".", "", "", "", "", "", "", "", "", ""}, {127, 127, 127, 127, 127, 127, 127, 127}, {wpoint, wempty, wempty, wempty, wempty, wempty, wempty, wempty}};
API void *w_localeconv(void) { return &conv; }
API const char *w_setlocale(int what, const char *l) { if (what < 0 || what > 5) { f4_bad_parameter("setlocale"); ERR(EINVAL_); return NULL; } return !l || !*l || !strcmp(l, "C") ? "C" : NULL; }   // there is only the C locale; Lua's os.setlocale is the one caller
static uint64_t the_locale[2];
API void *w__create_locale(int what, const char *l) { return !l ? NULL : the_locale; }
API int w__configthreadlocale(int how) { return how < -1 || how > 2 ? -1 : 2; }
extern double w_strtod(const char *, char **); extern int64_t w__strtoi64(const char *, char **, int); extern uint64_t w__strtoui64(const char *, char **, int);
API double w__strtod_l(const char *s, char **e, void *loc) { return w_strtod(s, e); }
API int64_t w__strtoi64_l(const char *s, char **e, int base, void *loc) { return w__strtoi64(s, e, base); }
API uint64_t w__strtoui64_l(const char *s, char **e, int base, void *loc) { return w__strtoui64(s, e, base); }
typedef API int (*cmp_s)(void *, const void *, const void *);
API void *w_bsearch_s(const void *key, const void *base, size_t n, size_t w, cmp_s c, void *ctx) { const char *l = base; if (!n) return NULL; const char *h = l + (n - 1) * w; while (l <= h) { size_t half = n / 2; if (!half) return n && !c(ctx, key, l) ? (void *)l : NULL; const char *m = l + (n & 1 ? half : half - 1) * w; int r = c(ctx, key, m); if (!r) return (void *)m; if (r < 0) h = m - w, n = n & 1 ? half : half - 1; else l = m + w, n = half; } return NULL; }

// ---- country and language: the United States, English
API int w_GetLocaleInfoA(uint32_t loc, uint32_t what, char *o, int n) { const char *t; switch (what & 0xffff) { case 0x1004: t = "1252"; break; case 0xb: t = "437"; break; case 0x1001: case 0x2: t = "English"; break; case 0x1002: case 6: t = "United States"; break; case 0x59: t = "en"; break; case 0x5a: t = "US"; break; case 3: t = "ENU"; break; case 0xe: t = "."; break; case 0xf: t = ","; break; case 1: t = "0409"; break; default: f4_log("GetLocaleInfoA: %#x is not known\n", what); return fail(1004); } int k = (int)strlen(t) + 1; if (!n) return k; if (n < k) return fail(122); memcpy(o, t, k); return k; }
API int32_t w_GetUserGeoID(uint32_t kind) { return 244; }
API int w_GetGeoInfoW(int32_t id, uint32_t what, wch *o, int n, uint16_t lang) { const char *t = id != 244 ? NULL : what == 4 ? "US" : what == 5 ? "USA" : what == 8 ? "United States" : NULL; if (!t) return fail(87); int k = (int)strlen(t) + 1; if (!n) return k; if (n < k) return fail(122); for (int i = 0; i < k; i++) o[i] = t[i]; return k; }

// ---- error texts
static const struct { uint32_t e; const char *t; } sys[] = {{0, "The operation completed successfully."}, {1, "Incorrect function."}, {2, "The system cannot find the file specified."}, {3, "The system cannot find the path specified."}, {4, "The system cannot open the file."}, {5, "Access is denied."}, {6, "The handle is invalid."}, {8, "Not enough storage is available to process this command."}, {13, "The data is invalid."}, {14, "Not enough storage is available to complete this operation."}, {15, "The system cannot find the drive specified."}, {18, "There are no more files."}, {19, "The media is write protected."}, {21, "The device is not ready."}, {32, "The process cannot access the file because it is being used by another process."}, {33, "The process cannot access the file because another process has locked a portion of the file."}, {38, "Reached the end of the file."}, {50, "The request is not supported."}, {80, "The file exists."}, {87, "The parameter is incorrect."}, {112, "There is not enough space on the disk."}, {122, "The data area passed to a system call is too small."}, {123, "The filename, directory name, or volume label syntax is incorrect."}, {126, "The specified module could not be found."}, {127, "The specified procedure could not be found."}, {145, "The directory is not empty."}, {183, "Cannot create a file when that file already exists."}, {258, "The wait operation timed out."}, {997, "Overlapped I/O operation is in progress."}, {1117, "The request could not be performed because of an I/O device error."}, {0x80004005, "Unspecified error"}, {0x8007000e, "Not enough storage is available to complete this operation."}, {0x80070057, "The parameter is incorrect."}};
const char *f4_error_text(uint32_t e) { if (e >> 16 == 0x8007 && (e & 0xffff) != 0xe && (e & 0xffff) != 0x57) e &= 0xffff; for (size_t i = 0; i < sizeof sys / sizeof *sys; i++) if (sys[i].e == e) return sys[i].t; return NULL; }
API uint32_t w_FormatMessageA(uint32_t flags, const void *src, uint32_t id, uint32_t lang, char *out, uint32_t n, const char *const *args)
{
    const char *t = NULL; char num[64]; if (flags & 0x100) *(char **)out = NULL; if (flags & 0x400) t = src; else if (flags & 0x1000) t = f4_error_text(id); if (!t) return fail(317); size_t room = strlen(t) * 2 + 1024, k = 0; char *b = malloc(room); if (!b) return fail(8);
#define PUT(c) do { if (k + 2 > room) { char *q_ = realloc(b, room *= 2); if (!q_) { free(b); return fail(8); } b = q_; } b[k++] = (c); } while (0)
    for (const char *p = t; *p; p++) {
        if (*p != '%') { if (flags & 0xff && (*p == '\r' || *p == '\n')) { if (k && b[k - 1] != ' ') PUT(' '); while (p[1] == '\r' || p[1] == '\n') p++; continue; } PUT(*p); continue; } char c = p[1]; if (!c) break;
        if (c >= '1' && c <= '9') { if (flags & 0x200 || !args) { PUT('%'); continue; } int i = c - '0'; p++; if (p[1] >= '0' && p[1] <= '9') i = i * 10 + *++p - '0'; const char *form = NULL; char f[24] = "%"; if (p[1] == '!') { const char *e = strchr(p + 2, '!'); if (e && e - p < 20) { memcpy(f + 1, p + 2, e - p - 2); f[e - p - 1] = 0; form = f; p = e; } }
            const char *a = flags & 0x2000 ? args[i - 1] : *(const char *const *)(*(const char *const *)args + 8 * (i - 1)); if (form && !strchr(form, 's')) { extern int w__vsnprintf(char *, size_t, const char *, const char *); w__vsnprintf(num, sizeof num, form, (const char *)&a); a = num; } if (!a) a = "(null)"; while (*a) PUT(*a++); continue; }
        if (flags & 0x200) { PUT('%'); continue; } p++; if (c == '0') break; if (c == 'n') { PUT('\r'); PUT('\n'); } else if (c == 'r') PUT('\r'); else if (c == 't') PUT('\t'); else PUT(c);
    }
    if (!(flags & 0x400)) { if (flags & 0xff) PUT(' '); else { PUT('\r'); PUT('\n'); } } b[k] = 0; if (!k) { free(b); return 0; }
    if (flags & 0x100) { if (k + 1 < n) { char *q = realloc(b, n); if (q) b = q; } *(char **)out = b; return (uint32_t)k; }   // LocalFree is to be free()
    if (k >= n) { free(b); return fail(122); } memcpy(out, b, k + 1); free(b); return (uint32_t)k;
}
