// Time: Windows' (100 ns since 1601), the C library's (seconds since 1970, struct tm as Microsoft has it) and what <chrono> and <thread> of msvcp110 need.
#define _GNU_SOURCE
#include "f4_fs.h"
#include "f4_text.h"
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#define EINVAL_ 22
typedef struct { uint16_t year, month, dow, day, hour, minute, second, ms; } systime;
typedef struct { int32_t sec, min, hour, mday, mon, year, wday, yday, isdst; } mstm;
typedef struct { int64_t sec; int32_t nsec; } xtime;
int64_t f4_now(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return t.tv_sec * 10000000ll + t.tv_nsec / 100 + F4_EPOCH; }
int64_t f4_zone(int64_t s, int *summer)
{
#ifdef __SWITCH__
    TimeCalendarTime c; TimeCalendarAdditionalInfo i; if (s < 0 || R_FAILED(timeToCalendarTimeWithMyRule(s, &c, &i))) { if (summer) *summer = 0; return 0; } if (summer) *summer = i.DST != 0; return i.offset;
#else
    time_t t = s; struct tm m; if (!localtime_r(&t, &m)) { if (summer) *summer = 0; return 0; } if (summer) *summer = m.tm_isdst > 0; return m.tm_gmtoff;
#endif
}
static int64_t days(int64_t y, int m, int d) { y -= m <= 2; int64_t e = (y >= 0 ? y : y - 399) / 400; int64_t o = y - e * 400, n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return e * 146097 + o * 365 + o / 4 - o / 100 + n - 719468; }   // since 1970; m from 1
static void date(int64_t z, int *y, int *m, int *d) { z += 719468; int64_t e = (z >= 0 ? z : z - 146096) / 146097; int64_t o = z - e * 146097, a = (o - o / 1460 + o / 36524 - o / 146096) / 365, n = o - (365 * a + a / 4 - a / 100), p = (5 * n + 2) / 153; *d = (int)(n - (153 * p + 2) / 5 + 1); *m = (int)(p < 10 ? p + 3 : p - 9); *y = (int)(a + e * 400 + (*m <= 2)); }
static int64_t fdiv(int64_t a, int64_t b) { return a / b - (a % b < 0); }
static void split(int64_t s, mstm *t) { int64_t d = fdiv(s, 86400); int r = (int)(s - d * 86400), y, m, day; date(d, &y, &m, &day); t->sec = r % 60; t->min = r / 60 % 60; t->hour = r / 3600; t->mday = day; t->mon = m - 1; t->year = y - 1900; t->wday = (int)(((d + 4) % 7 + 7) % 7); t->yday = (int)(d - days(y, 1, 1)); t->isdst = 0; }

// ---- kernel32
static void to_system(int64_t ft, systime *o) { mstm t; int64_t s = ft / 10000000; split(s - F4_EPOCH / 10000000, &t); *o = (systime){t.year + 1900, t.mon + 1, t.wday, t.mday, t.hour, t.min, t.sec, (uint16_t)(ft / 10000 % 1000)}; }
API int w_FileTimeToSystemTime(const int64_t *ft, systime *o) { int64_t t; memcpy(&t, ft, 8); if (t < 0) { f4_set_error(E_PARAM); return 0; } to_system(t, o); return 1; }
API int w_SystemTimeToFileTime(const systime *s, int64_t *ft)
{
    static const uint8_t len[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; int y = s->year; int leap = (y % 4 == 0 && y % 100) || y % 400 == 0; if (y < 1601 || y > 30827 || s->month < 1 || s->month > 12 || s->day < 1 || s->day > len[s->month - 1] + (s->month == 2 && leap) || s->hour > 23 || s->minute > 59 || s->second > 59 || s->ms > 999) { f4_set_error(E_PARAM); return 0; }
    int64_t t = ((days(y, s->month, s->day) * 86400 + s->hour * 3600 + s->minute * 60 + s->second) * 1000 + s->ms) * 10000 + F4_EPOCH; memcpy(ft, &t, 8); return 1;
}
API int32_t w_CompareFileTime(const uint64_t *a, const uint64_t *b) { uint64_t x, y; memcpy(&x, a, 8); memcpy(&y, b, 8); return x < y ? -1 : x > y; }
static int64_t zone_now(void) { return f4_zone((f4_now() - F4_EPOCH) / 10000000, NULL) * 10000000; }   // Windows uses the present offset for every time here
API int w_FileTimeToLocalFileTime(const int64_t *ft, int64_t *o) { int64_t t; memcpy(&t, ft, 8); t += zone_now(); memcpy(o, &t, 8); return 1; }
API int w_LocalFileTimeToFileTime(const int64_t *ft, int64_t *o) { int64_t t; memcpy(&t, ft, 8); t -= zone_now(); memcpy(o, &t, 8); return 1; }
API void w_GetSystemTimeAsFileTime(int64_t *o) { int64_t t = f4_now(); memcpy(o, &t, 8); }
API void w_GetLocalTime(systime *o) { to_system(f4_now() + zone_now(), o); }
API int w_SystemTimeToTzSpecificLocalTime(const int32_t *zone, const systime *utc, systime *o) { int64_t t; if (!w_SystemTimeToFileTime(utc, &t)) return 0; if (zone) t -= zone[0] * 600000000ll; else t += f4_zone((t - F4_EPOCH) / 10000000, NULL) * 10000000; to_system(t, o); return 1; }   // a zone given by the caller: without its summer time; the game gives none
API uint32_t w_GetTimeZoneInformation(int32_t *o)
{
    int64_t now = (f4_now() - F4_EPOCH) / 10000000; int s, any = 0; int64_t off = f4_zone(now, &s); for (int i = 0; i < 12; i++) { int k; f4_zone(now + i * 30 * 86400ll, &k); any |= k; } memset(o, 0, 172); o[0] = (int32_t)-(off - (s ? 3600 : 0)) / 60; const char *n = "Local"; for (int i = 0; n[i]; i++) ((wch *)(o + 1))[i] = ((wch *)(o + 22))[i] = n[i]; if (any) o[42] = -60; return any ? s ? 2 : 1 : 0;
}

// ---- the C library
API int64_t w__time64(int64_t *o) { int64_t t = time(NULL); if (o) *o = t; return t; }
API double w__difftime64(int64_t a, int64_t b) { return (double)(a - b); }
API int32_t w_clock(void) { static int64_t first; struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); int64_t n = t.tv_sec * 1000ll + t.tv_nsec / 1000000; if (!first) first = n; return (int32_t)(n - first); }   // Microsoft's counts time that passed, in ms
API int32_t w__ftime64_s(uint8_t *o) { int64_t n = f4_now() - F4_EPOCH, s = n / 10000000; int d; int64_t off = f4_zone(s, &d); uint16_t ms = (uint16_t)(n / 10000 % 1000); int16_t z = (int16_t)(-(off - (d ? 3600 : 0)) / 60), f = d; memcpy(o, &s, 8); memcpy(o + 8, &ms, 2); memcpy(o + 10, &z, 2); memcpy(o + 12, &f, 2); return 0; }
API void w__ftime64(uint8_t *o) { w__ftime64_s(o); }
#define LAST 32535215999ll   /* 3000-12-31 23:59:59, as far as Microsoft's goes */
API int w__gmtime64_s(mstm *o, const int64_t *t) { if (!o) { f4_bad_parameter("_gmtime64_s"); return ERR(EINVAL_); } memset(o, 0xff, sizeof *o); if (!t) { f4_bad_parameter("_gmtime64_s"); return ERR(EINVAL_); } if (*t < -43200 || *t > LAST + 14 * 3600) return ERR(EINVAL_); split(*t, o); return 0; }
API int w__localtime64_s(mstm *o, const int64_t *t) { if (!o) { f4_bad_parameter("_localtime64_s"); return ERR(EINVAL_); } memset(o, 0xff, sizeof *o); if (!t) { f4_bad_parameter("_localtime64_s"); return ERR(EINVAL_); } if (*t < 0 || *t > LAST) return ERR(EINVAL_); int d; int64_t off = f4_zone(*t, &d); split(*t + off, o); o->isdst = d; return 0; }
API mstm *w__gmtime64(const int64_t *t) { static __thread mstm m; return w__gmtime64_s(&m, t) ? NULL : &m; }
API int64_t w__mktime64(mstm *t)
{
    if (!t) { f4_bad_parameter("_mktime64"); ERR(EINVAL_); return -1; } int64_t mon = t->mon, y = t->year + 1900ll + fdiv(mon, 12); mon -= fdiv(mon, 12) * 12; if (y < 1969 || y > 3001) { ERR(EINVAL_); return -1; }
    int64_t s = days(y, (int)mon + 1, 1) * 86400 + (t->mday - 1ll) * 86400 + t->hour * 3600ll + t->min * 60ll + t->sec; int d, e; int64_t off = f4_zone(s, &d), u = s - off; int64_t o2 = f4_zone(u, &e); if (o2 != off) { u = s - o2; int64_t o3 = f4_zone(u, &e); if (o3 != o2) u = s - (o2 < o3 ? o2 : o3), f4_zone(u, &e); }
    if (t->isdst > 0 && !e) u -= 3600; else if (!t->isdst && e) u += 3600; if (u < 0 || u > LAST) { ERR(EINVAL_); return -1; } mstm r; w__localtime64_s(&r, &u); *t = r; return u;
}
static const char *const dayn[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"}, *const monn[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static int two(char *o, int v, int bare, int width) { return bare ? sprintf(o, "%d", v) : sprintf(o, "%0*d", width, v); }
API size_t w_strftime(char *b, size_t n, const char *f, const mstm *t)
{
    if (!b || !n || !f) { f4_bad_parameter("strftime"); if (b && n) *b = 0; ERR(EINVAL_); return 0; } size_t k = 0;
#define NEED(ok) do { if (!t || !(ok)) { f4_bad_parameter("strftime"); *b = 0; ERR(EINVAL_); return 0; } } while (0)
    for (; *f; f++) {
        char o[128]; int l = 1, bare = 0; if (*f != '%') o[0] = *f; else {
            if (*++f == '#') bare = 1, f++; int h = t ? t->hour % 12 ? t->hour % 12 : 12 : 0;
#define DAY NEED(t->wday >= 0 && t->wday < 7)
#define MON NEED(t->mon >= 0 && t->mon < 12)
#define CLOCK_ NEED(t->hour >= 0 && t->hour < 24 && t->min >= 0 && t->min < 60 && t->sec >= 0 && t->sec < 60)
            switch (*f) {
            case 'a': DAY; l = sprintf(o, "%.3s", dayn[t->wday]); break; case 'A': DAY; l = sprintf(o, "%s", dayn[t->wday]); break; case 'b': MON; l = sprintf(o, "%.3s", monn[t->mon]); break; case 'B': MON; l = sprintf(o, "%s", monn[t->mon]); break;
            case 'c': MON; DAY; CLOCK_; l = bare ? sprintf(o, "%s, %s %02d, %d ", dayn[t->wday], monn[t->mon], t->mday, t->year + 1900) : sprintf(o, "%02d/%02d/%02d ", t->mon + 1, t->mday, t->year % 100); l += sprintf(o + l, "%02d:%02d:%02d", t->hour, t->min, t->sec); break;
            case 'd': NEED(t->mday >= 1 && t->mday <= 31); l = two(o, t->mday, bare, 2); break; case 'H': NEED(t->hour >= 0 && t->hour < 24); l = two(o, t->hour, bare, 2); break; case 'I': NEED(t->hour >= 0 && t->hour < 24); l = two(o, h, bare, 2); break; case 'j': NEED(t->yday >= 0 && t->yday < 366); l = two(o, t->yday + 1, bare, 3); break;
            case 'm': MON; l = two(o, t->mon + 1, bare, 2); break; case 'M': NEED(t->min >= 0 && t->min < 60); l = two(o, t->min, bare, 2); break; case 'p': NEED(t->hour >= 0 && t->hour < 24); l = sprintf(o, t->hour < 12 ? "AM" : "PM"); break; case 'S': NEED(t->sec >= 0 && t->sec < 60); l = two(o, t->sec, bare, 2); break;
            case 'U': DAY; l = two(o, (t->yday + 7 - t->wday) / 7, bare, 2); break; case 'w': DAY; l = sprintf(o, "%d", t->wday); break; case 'W': DAY; l = two(o, (t->yday + 7 - (t->wday + 6) % 7) / 7, bare, 2); break;
            case 'x': MON; DAY; l = bare ? sprintf(o, "%s, %s %02d, %d", dayn[t->wday], monn[t->mon], t->mday, t->year + 1900) : sprintf(o, "%02d/%02d/%02d", t->mon + 1, t->mday, t->year % 100); break; case 'X': CLOCK_; l = sprintf(o, "%02d:%02d:%02d", t->hour, t->min, t->sec); break;
            case 'y': NEED(t->year >= 0); l = two(o, t->year % 100, bare, 2); break; case 'Y': NEED(t->year >= 0 && t->year <= 8099); l = sprintf(o, "%d", t->year + 1900); break; case 'z': case 'Z': NEED(1); l = 0; break;   // the zone's name: Windows' long names are not known here
            case '%': o[0] = '%'; break; default: f4_bad_parameter("strftime (format)"); *b = 0; ERR(EINVAL_); return 0; }
        }
        if (k + l >= n) { *b = 0; ERR(34); return 0; } memcpy(b + k, o, l); k += l;
    }
    b[k] = 0; return k;
}

// ---- msvcp110
API int64_t w__Xtime_get_ticks(void) { return f4_now() - F4_EPOCH; }
API int w_xtime_get(xtime *o, int kind) { if (o && kind == 1) { int64_t t = f4_now() - F4_EPOCH; o->sec = t / 10000000; o->nsec = (int32_t)(t % 10000000 * 100); return kind; } return 0; }
API int32_t w__Xtime_diff_to_millis2(const xtime *a, const xtime *b) { int64_t s = a->sec - b->sec, n = (int64_t)a->nsec - b->nsec; while (n < 0) n += 1000000000, s--; while (n >= 1000000000) n -= 1000000000, s++; if (s < 0) return 0; return (int32_t)(s * 1000 + (n + 999999) / 1000000); }
API void w__Thrd_sleep(const xtime *until) { xtime now; for (;;) { w_xtime_get(&now, 1); int32_t ms = w__Xtime_diff_to_millis2(until, &now); if (ms <= 0) return; struct timespec t = {ms / 1000, ms % 1000 * 1000000}; nanosleep(&t, NULL); } }
// Another file may have these; then they win.
#pragma weak w_QueryPerformanceCounter
#pragma weak w_QueryPerformanceFrequency
#pragma weak w_GetTickCount64
API int w_QueryPerformanceCounter(int64_t *o) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); *o = t.tv_sec * 10000000ll + t.tv_nsec / 100; return 1; }
API int w_QueryPerformanceFrequency(int64_t *o) { *o = 10000000; return 1; }
API uint64_t w_GetTickCount64(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }
