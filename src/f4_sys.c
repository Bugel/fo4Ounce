// The rest of the system: time, what kind of PC this is, modules, messages for a debugger, and the start and the end of the program.
#ifndef __SWITCH__
#define _GNU_SOURCE
#endif
#include "f4_thread.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef __SWITCH__
#include <unistd.h>
#endif
typedef uint16_t wch;
#define CPUS 6

// ---- time
API int w_QueryPerformanceCounter(int64_t *v) { *v = f4_now_ns() / 100; return 1; }            // 10 MHz, as Windows 10 has it
API int w_QueryPerformanceFrequency(int64_t *v) { *v = 10000000; return 1; }
API uint64_t w_GetTickCount64(void) { return f4_now_ns() / 1000000; }
API uint32_t w_timeGetTime(void) { return (uint32_t)(f4_now_ns() / 1000000); }
static int64_t since_1601(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return (t.tv_sec + 11644473600ll) * 10000000 + t.tv_nsec / 100; }
API void w_GetSystemTimeAsFileTime(uint32_t *v) { int64_t t = since_1601(); v[0] = (uint32_t)t; v[1] = t >> 32; }
API uint32_t w_timeBeginPeriod(uint32_t ms) { return ms ? 0 : 97; }        // the timers here are exact without it
API uint32_t w_timeEndPeriod(uint32_t ms) { return ms ? 0 : 97; }
API uint32_t w_timeGetDevCaps(uint32_t *caps, uint32_t size) { if (!caps || size < 8) return 97; caps[0] = 1; caps[1] = 1000000; return 0; }
// Microsoft's C++ library
typedef struct { int64_t sec; int32_t nsec; } xtime;
API int64_t w__Xtime_get_ticks(void) { return since_1601() - 116444736000000000ll; }           // 100 ns since 1970
API int w_xtime_get(xtime *x, int type) { if (type != 1) return 0; int64_t t = w__Xtime_get_ticks(); x->sec = t / 10000000; x->nsec = (int32_t)(t % 10000000 * 100); return 1; }
API int32_t w__Xtime_diff_to_millis2(const xtime *a, const xtime *b) { int64_t d = (a->sec - b->sec) * 1000000000ll + a->nsec - b->nsec; return d <= 0 ? 0 : (int32_t)((d + 999999) / 1000000); }
API void w__Thrd_sleep(const xtime *until) { xtime now; w_xtime_get(&now, 1); int64_t d = (until->sec - now.sec) * 1000000000ll + until->nsec - now.nsec; f4_pause(d > 0 ? d : -1); }
// ?_Random_device@std@@YAIXZ is w_random_device
API uint32_t w_random_device(void)
{
#ifdef __SWITCH__
    return (uint32_t)randomGet64();
#else
    uint32_t v = (uint32_t)f4_now_ns(); getentropy(&v, 4); return v;
#endif
}

// ---- the PC: six cores of a 64-bit Intel, Windows 7 with service pack 1 (the least the game asks for)
typedef struct { uint16_t arch, r; uint32_t page; void *low, *high; uint64_t mask; uint32_t n, type, grain; uint16_t level, rev; } system_info;
API void w_GetSystemInfo(system_info *s) { *s = (system_info){9, 0, 4096, (void *)0x10000, (void *)0x7fffffeffff, (1u << CPUS) - 1, CPUS, 8664, 65536, 6, 0x1a05}; }
API int w_IsProcessorFeaturePresent(uint32_t f) { return f == 3 || f == 6 || f == 7 || f == 8 || f == 10 || f == 13 || f == 14 || f == 12; }   // up to SSE3; no fast fail (23): its reports go through the exception filter
typedef struct { uint64_t mask; uint32_t what, pad; union { struct { uint8_t level, ways; uint16_t line; uint32_t size, type; } cache; uint8_t flags; uint32_t node; uint64_t room[2]; } u; } cpu_info;
_Static_assert(sizeof(cpu_info) == 32, "SYSTEM_LOGICAL_PROCESSOR_INFORMATION");
static API int logical_processors(cpu_info *b, uint32_t *size)
{
    enum { N = CPUS * 3 + 3 }; if (!size) { f4_set_error(87); return 0; } if (!b || *size < N * sizeof *b) { *size = N * sizeof *b; f4_set_error(122); return 0; }
    memset(b, 0, N * sizeof *b); *size = N * sizeof *b;
    for (int i = 0; i < CPUS; i++, b += 3) { b[0].mask = b[1].mask = b[2].mask = 1ull << i; b[1].what = b[2].what = 2; b[1].u.cache.level = b[2].u.cache.level = 1; b[1].u.cache.ways = 4; b[2].u.cache.ways = 4; b[1].u.cache.line = b[2].u.cache.line = 64; b[1].u.cache.size = b[2].u.cache.size = 65536; b[1].u.cache.type = 1; b[2].u.cache.type = 2; }
    for (int i = 0; i < 3; i++) b[i].mask = (1u << CPUS) - 1;
    b[0].what = 2; b[0].u.cache.level = 3; b[0].u.cache.ways = 16; b[0].u.cache.line = 64; b[0].u.cache.size = 4 << 20; b[1].what = 3; b[2].what = 1; return 1;
}
typedef struct { uint32_t size, major, minor, build, platform; wch pack[128]; uint16_t sp_major, sp_minor, suite; uint8_t product, r; } version;
API uint64_t w_VerSetConditionMask(uint64_t mask, uint32_t type, uint8_t how) { how &= 7; for (int i = 0; i < 8; i++) if (type >> i & 1) return type ? mask | (uint64_t)how << 3 * i | 1ull << 63 : mask; return mask; }
API int w_VerifyVersionInfoW(const version *v, uint32_t types, uint64_t mask)
{
    // which: 1 minor, 2 major, 4 build, 8 platform, 0x10 service pack minor, 0x20 service pack major, 0x40 suite, 0x80 product
    const uint32_t have[8] = {1, 6, 7601, 2, 0, 1, 0x100, 1}, want[8] = {v->minor, v->major, v->build, v->platform, v->sp_minor, v->sp_major, v->suite, v->product}; int ok = 1;
#define HOW(i) (mask >> 3 * (i) & 7)
#define TEST(i) (HOW(i) == 1 ? have[i] == want[i] : HOW(i) == 2 ? have[i] > want[i] : HOW(i) == 3 ? have[i] >= want[i] : HOW(i) == 4 ? have[i] < want[i] : HOW(i) == 5 ? have[i] <= want[i] : 0)
    static const int order[4] = {1, 0, 5, 4}; int last = -1;              // the four numbers are one long number: the first that differs decides
    for (int k = 0; k < 4; k++) if (types >> order[k] & 1) { last = order[k]; if (have[last] != want[last]) break; }
    if (last >= 0) ok = TEST(last);
    if (types & 4) ok &= TEST(2); if (types & 8) ok &= TEST(3); if (types & 0x80) ok &= TEST(7);
    if (types & 0x40) ok &= HOW(6) == 6 ? (have[6] & want[6]) == want[6] : HOW(6) == 7 ? (have[6] & want[6]) != 0 : 0;
    if (!ok) f4_set_error(1150); return ok;
}

// ---- modules. The game loads by name what only some PCs have; those are not there. A layer of ours that has functions to offer calls f4_export.
typedef struct module { struct module *next; char name[64]; struct { const char *name; void *fn; } f[64]; int n; } module;
static module kernel = {NULL, "kernel32", {{"GetLogicalProcessorInformation", logical_processors}, {"InitializeCriticalSectionAndSpinCount", NULL}}, 2}, xaudio = {&kernel, "xaudio2_7"}, *modules = &xaudio;   // XAudio2 is only loaded to see that it is there (f4_audio.c makes it, by way of CoCreateInstance)
API int w_InitializeCriticalSectionAndSpinCount(void *p, uint32_t spin);
static module *module_named(const char *path)
{
    char n[64]; const char *s = path; for (const char *p = path; *p; p++) if (*p == '\\' || *p == '/') s = p + 1;
    int i = 0; for (; i < 63 && s[i]; i++) n[i] = s[i] >= 'A' && s[i] <= 'Z' ? s[i] + 32 : s[i]; n[i] = 0; if (i > 4 && !strcmp(n + i - 4, ".dll")) n[i - 4] = 0;
    for (module *m = modules; m; m = m->next) if (!strcmp(m->name, n)) return m; return NULL;
}
void f4_export(const char *dll, const char *name, void *fn)   // dll without path and .dll, in small letters; before the game starts
{
    module *m = module_named(dll); if (!m) { m = calloc(1, sizeof *m); if (!m) return; strncpy(m->name, dll, 63); m->next = modules; modules = m; } if (m->n < 64) { m->f[m->n].name = name; m->f[m->n++].fn = fn; }
}
static void *find_module(const char *name, const char *who) { if (!name) return f4_image; module *m = module_named(name); if (m) return m; f4_log("%s: %s is not here\n", who, name); f4_set_error(126); return NULL; }
static void *find_module_w(const wch *name, const char *who) { char b[260]; int i = 0; if (!name) return f4_image; for (; i < 259 && name[i]; i++) b[i] = (char)name[i]; b[i] = 0; return find_module(b, who); }
API void *w_GetModuleHandleA(const char *name) { return find_module(name, "GetModuleHandle"); }
API void *w_GetModuleHandleW(const wch *name) { return find_module_w(name, "GetModuleHandle"); }
API void *w_LoadLibraryA(const char *name) { return find_module(name, "LoadLibrary"); }
API void *w_LoadLibraryExW(const wch *name, void *file, uint32_t flags) { return find_module_w(name, "LoadLibrary"); }
API int w_FreeLibrary(void *m) { return 1; }
API void *w_GetProcAddress(void *h, const char *name)
{
    kernel.f[1].fn = w_InitializeCriticalSectionAndSpinCount;
    if ((uintptr_t)name >= 65536) for (module *m = modules; m; m = m->next) if (m == h) for (int i = 0; i < m->n; i++) if (!strcmp(m->f[i].name, name)) return m->f[i].fn;
    if ((uintptr_t)name < 65536) f4_log("GetProcAddress: number %u is not here\n", (uint32_t)(uintptr_t)name); else f4_log("GetProcAddress: %s is not here\n", name); f4_set_error(127); return NULL;
}
API void *w_GetCurrentProcess(void) { return (void *)(intptr_t)-1; }
API int w_CreateProcessA(void) { f4_log("the game wanted to start another program\n"); f4_set_error(2); return 0; }   // there is nothing to start; the crash reporter and links to web pages
API int w_CreateProcessW(void) { return w_CreateProcessA(); }
API int w_SetHandleInformation(void *h, uint32_t mask, uint32_t flags) { return 1; }              // only matters to programs one starts

// ---- for a debugger
API int w_IsDebuggerPresent(void) { return 0; }
API void w_OutputDebugStringA(const char *s) { if (s) f4_log("debug: %s%s", s, *s && s[strlen(s) - 1] == '\n' ? "" : "\n"); }
API void w_OutputDebugStringW(const wch *s) { char b[1024]; int i = 0; if (!s) return; for (; i < 1023 && s[i]; i++) b[i] = s[i] < 128 ? (char)s[i] : '?'; b[i] = 0; w_OutputDebugStringA(b); }
API void w_DebugBreak(void) { f4_log("DebugBreak, called from %p\n", __builtin_return_address(0)); f4_stop(); }
API uint16_t w_RtlCaptureStackBackTrace(uint32_t skip, uint32_t n, void **to, uint32_t *hash) { if (hash) *hash = 0; return 0; }   // STUB: no return addresses; only the game's reports about itself use them
API uint32_t w_SetErrorMode(uint32_t m) { static uint32_t mode; return __atomic_exchange_n(&mode, m, __ATOMIC_SEQ_CST); }
void *f4_unhandled;                                                       // the filter for exceptions nobody catches: int32 filter(EXCEPTION_POINTERS *), called by the exception code
API void *w_SetUnhandledExceptionFilter(void *f) { return __atomic_exchange_n(&f4_unhandled, f, __ATOMIC_SEQ_CST); }

// ---- the start: the exe's own entry (142937000, 142937014) and its initializers call these
extern char *v__acmdln; int f4_start_at; extern int f4_testing;            // f4_start_at: which of the initializers runs, for a report of a crash
typedef API void (*call)(void); typedef API int (*call_e)(void);
#ifdef __aarch64__
// 142aee8f0 is written as giving back an __m128, which on ARM goes to where x0 points: every initializer gets a place for that
static void run_one(call f) { static __thread _Alignas(16) char room[256]; register void *x0 __asm__("x0") = room, *x8 __asm__("x8") = room; __asm__ volatile("blr %2" : "+r"(x0), "+r"(x8) : "r"(f) : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30", "memory", "cc",
    "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31"); }
#else
static void run_one(call f) { f(); }
#endif
int f4_skip_missing; void f4_missing_code(void);                          // while some initializers are not built for ARM yet: go on without them, and say how many
int (*f4_skip_this)(int);                                                 // for the PC harness
API void w__initterm(call *a, call *z) { call *from = a; int skipped = 0; for (; a < z; a++) if (*a) { if (f4_skip_this && f4_skip_this((int)(a - from))) continue; if (f4_skip_missing && (void *)*a == (void *)f4_missing_code) { skipped++; continue; } f4_start_at = (int)(a - from); run_one(*a); } f4_start_at = -1; if (skipped) f4_log("%d initializers are not built for ARM yet and were left out\n", skipped); }
API int w__initterm_e(call_e *a, call_e *z) { for (; a < z; a++) if (*a) { int r = (*a)(); if (r) return r; } return 0; }
API int w___getmainargs(int *argc, char ***argv, char ***env, int wild, void *info) { static char *v[2], *e[1]; v[0] = v__acmdln; *argc = 1; *argv = v; *env = e; return 0; }
API void w___set_app_type(int t) { }
API void w___setusermatherr(void *f) { }                                  // called for sqrt(-1) and the like; the exe's own does nothing
API int w__configthreadlocale(int t) { static int now = 2; int was = now; if (t) now = t; return was; }
API uint16_t w___crtGetShowWindowMode(void) { return 10; }                // SW_SHOWDEFAULT
API int w__XcptFilter(uint32_t code, void *info) { f4_log("exception %#x reached the end of the program\n", code); return 0; }
API void w__amsg_exit(int n) { f4_log("the C library gave up: message %d\n", n); f4_exit_process(255); }
// ?terminate@@YAXXZ is w_terminate
API void w_terminate(void) { f4_log("terminate: an exception that nobody catches\n"); f4_stop(); }
API void w___crt_debugger_hook(int n) { }
API int32_t w___crtUnhandledException(void *x) { f4_log("an unhandled exception\n"); return f4_unhandled ? ((API int32_t (*)(void *))f4_unhandled)(x) : 0; }
API void w___crtTerminateProcess(uint32_t code) { f4_log("the game ended itself: %#x\n", code); f4_exit_process((int)code); }
API void w___crtCaptureCurrentContext(void *x) { }                        // the x86 registers of the caller, for a report nobody reads here
API void w___crtCapturePreviousContext(void *x) { }
API void *w___crtSetUnhandledExceptionFilter(void *f) { return w_SetUnhandledExceptionFilter(f); }

// ---- the end
__attribute__((weak)) void f4_exit_process(int code)                      // ends the app at once, whatever the other threads do
{
    f4_log("the game ends with code %d\n", code); fflush(NULL);
#ifdef __SWITCH__
    svcExitProcess(); __builtin_unreachable();
#else
    _exit(code);
#endif
}
__attribute__((weak)) void f4_stdio_end(void);                            // f4_stdio.c: what is not written yet of open files and INI files
static void leave(int code) { if (f4_stdio_end) f4_stdio_end(); f4_exit_process(code); }
API void w_ExitProcess(uint32_t code) { leave((int)code); }
API void w__exit(int code) { leave(code); }
API void w__cexit(void) { f4_run_atexit(); if (f4_stdio_end) f4_stdio_end(); }
API void w_exit(int code) { static volatile uint32_t once; if (__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) f4_exit_process(code); w__cexit(); leave(code); }
