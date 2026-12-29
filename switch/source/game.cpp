// fo4.nro: starts Fallout 4. The game's own start (its initializers, then WinMain) runs in a thread with a large stack; the main thread keeps the system's
// message loop going. Everything goes to sdmc:/switch/fo4/fo4.log (the run before it: fo4_old.log): what the start does, and, when it ends badly, where, with
// the game functions on the way there. tools/show.py explains an address.
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <pthread.h>
#include <string>
#include "effect_vs.h"
#include "prefs.h"
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include <switch.h>
#include <switch2/memory/heap.h>
#include "../../src/f4_port.h"

extern "C" {
u32 __nx_exception_ignoredebug = 1;   // without it the system ends the app before the handler is asked
alignas(16) u8 __nx_exception_stack[0x20000]; u64 __nx_exception_stack_size = sizeof __nx_exception_stack; extern char __start__;
int f4_catch_crashes(void); const char *f4_crash_report(void);   // crash.c
void w__initterm(void *, void *); int w__initterm_e(void *, void *); extern int f4_start_at;   // f4_sys.c
}
static FILE *g_log; static Mutex g_lock; static std::atomic<int> g_state{0}; static std::atomic<bool> g_dying{false}; static int g_gpu_stage; static u64 g_begin;
static double now() { return armTicksToNs(armGetSystemTick() - g_begin) / 1e9; }
extern "C" void f4_log(const char *fmt, ...)
{
    if (!g_log) return;
    va_list a; va_start(a, fmt); mutexLock(&g_lock); vfprintf(g_log, fmt, a); fflush(g_log); mutexUnlock(&g_lock); va_end(a);
}

// ---- where: the game function an address belongs to
struct Fn { u64 at; u32 rva; };
static std::vector<Fn> g_fns;
static void table()
{
    g_fns.reserve(f4_function_count);
    for (u32 i = 0; i < f4_function_count; i++) if (f4_functions[i].rel) g_fns.push_back({(u64)((char *)&f4_functions[i].rel + f4_functions[i].rel), f4_functions[i].rva});
    std::sort(g_fns.begin(), g_fns.end(), [](const Fn &a, const Fn &b) { return a.at < b.at; });
}
static bool where(u64 p, char *t, size_t n)   // true when it lies in the game's code
{
    auto i = std::upper_bound(g_fns.begin(), g_fns.end(), p, [](u64 v, const Fn &f) { return v < f.at; });
    bool game = i != g_fns.begin() && p - (i - 1)->at < 0x40000 && (i != g_fns.end() || p - (i - 1)->at < 0x4000);
    if (game) snprintf(t, n, "game %#llx+%#lx", F4_BASE + (unsigned long long)(i - 1)->rva, p - (i - 1)->at); else snprintf(t, n, "nro+%#lx", p - (u64)&__start__);
    return game;
}
static bool readable(u64 p)
{
    MemoryInfo mi; u32 pi; return !(p & 7) && R_SUCCEEDED(svcQueryMemory(&mi, &pi, p)) && mi.perm & Perm_R && p + 16 <= mi.addr + mi.size;
}
static void way(u64 pc, u64 lr, u64 fp, u64 sp)   // straight into the log: the lock may be held by the thread that died
{
    char t[96]; where(pc, t, sizeof t); fprintf(g_log, "   at   %s\n", t); where(lr, t, sizeof t); fprintf(g_log, "   from %s\n", t);
    for (int i = 0; i < 48 && fp > 0x1000 && readable(fp); i++) { u64 *f = (u64 *)fp; where(f[1], t, sizeof t); fprintf(g_log, "   from %s\n", t); if (f[0] <= fp) break; fp = f[0]; }
    fprintf(g_log, "   return addresses of the game on the stack:");   // functions without a frame pointer do not show above
    int k = 0; for (u64 p = sp & ~7ull; k < 40 && p < sp + 0x4000 && readable(p); p += 8) if (where(*(u64 *)p, t, sizeof t) && !(*(u64 *)p & 3)) fprintf(g_log, "%s %s", k++ % 5 ? "" : "\n     ", t + 5);
    fprintf(g_log, "\n"); fflush(g_log);
}
static void last_words()   // only one thread gets to say something
{
    if (g_dying.exchange(true)) for (;;) svcSleepThread(1000000000);
    if (!g_log) svcExitProcess();
}
extern "C" void __libnx_exception_handler(ThreadExceptionDump *x)
{
    last_words();
    fprintf(g_log, "\nCRASH %#x after %.1f s: address %#lx, thread %#lx, initializer %d\n", x->error_desc, now(), x->far.x, (u64)armGetTls(), f4_start_at);
    way(x->pc.x, x->lr.x, x->fp.x, x->sp.x);
    for (int i = 0; i < 29; i++) { u64 v = x->cpu_gprs[i].x, o = v - (u64)f4_image; fprintf(g_log, "x%-2d=%016lx", i, v); if (o < F4_SIZE) fprintf(g_log, " (data %#llx)", F4_BASE + (unsigned long long)o); fprintf(g_log, i % 3 == 2 ? "\n" : "  "); }
    fprintf(g_log, "\n"); fclose(g_log); svcExitProcess();
}
extern "C" void diagAbortWithResult(Result r)
{
    last_words(); fprintf(g_log, "\nlibnx gave up after %.1f s: result %#x\n", now(), r); way((u64)__builtin_return_address(0), 0, (u64)__builtin_frame_address(0), (u64)__builtin_frame_address(0));
    fclose(g_log); svcExitProcess();
}
extern "C" void f4_stop(void)   // something is missing, or the game called abort: the line before this one says what
{
    last_words(); fprintf(g_log, "\nstopped after %.1f s, initializer %d\n", now(), f4_start_at); way((u64)__builtin_return_address(0), 0, (u64)__builtin_frame_address(0), (u64)__builtin_frame_address(0));
    fclose(g_log); svcExitProcess();
}
static std::atomic<bool> g_exit_locked; static void let_exit() { if (g_exit_locked.exchange(false)) appletUnlockExit(); }   // see main: closing from the HOME menu waits until this
extern "C" void f4_exit_process(int code)
{
    if (!g_dying) let_exit();
    last_words(); fprintf(g_log, "\nthe game ended itself with code %d after %.1f s\n", code, now()); way((u64)__builtin_return_address(0), 0, (u64)__builtin_frame_address(0), (u64)__builtin_frame_address(0));
    fclose(g_log); svcExitProcess();
}

// ---- the watcher: twenty times a second it writes to fo4_where.log where every thread of the game is, over the last note. When the app is closed without a
// word (which is what happens when a crash does not reach us), the last note is what remains.
static struct { std::atomic<u32> handle; u32 id; } g_seen[96]; static std::atomic<u32> g_frame;
extern "C" void f4_watch(u32 id, u32 handle, int begins)
{
    for (auto &s : g_seen) { u32 none = begins ? 0 : handle; if (s.handle.compare_exchange_strong(none, begins ? handle : 0)) { s.id = id; return; } }
}
static u32 g_clock_mhz(); static u32 g_gpu_mhz(); static u32 g_ram_mhz(); static void keep_gpu(); static std::atomic<int> g_heat{-1};   // the chip's temperature, -1: not known
extern "C" { extern volatile uint64_t f4_wait_us, f4_gpu_idle_us, f4_cs_idle_us; extern volatile uint32_t f4_frames; extern size_t f4_vm_committed, f4_vm_reserved; void f4_rescue_init(void); extern int f4_place_in_red; void f4_rescue_state(int *, int *); extern int f4_pool_on; }
#define AT(a) (f4_image + ((a) - F4_BASE))
static int g_fsr; static float g_scale = 1.0f;
extern "C" void ouncevk_profile_record_ns(void) __attribute__((weak));
extern "C" { extern int f4_fsr_failed, f4_fsr_count; void f4_draw_scale(float); void f4_ini_force(const char *); extern int f4_no_shot, f4_hide_saves, f4_want_w, f4_want_h; const char *f4_option(const char *, const char *); }
// ways to start: when a start does not live for a minute, the next one takes the next way (sdmc:/switch/fo4/user/way2: "<way> <lived>"). A way that lived stays.
//   0: everything   1: the main menu shows no picture of the save   2: saves are not listed   3: as 2, and ranges as blocks of their own, driver's shader cache off
static int g_way;
static void way_note(int lived) { FILE *f = fopen("sdmc:/switch/fo4/user/way_force", "w"); if (f) { fprintf(f, "%d %d\n", g_way, lived); fclose(f); } }
static void way_pick() { int w = 0, lived = 1; FILE *f = fopen("sdmc:/switch/fo4/user/way_force", "r"); if (f) { if (fscanf(f, "%d %d", &w, &lived) != 2 || w < 0 || w > 3) w = 0, lived = 1; fclose(f); } (void)lived; g_way = w; }   // only by hand: a file user/way_force with "2 1" gives way 2
static double share(int i, u64 now_, double secs) { static u64 was[3]; double r = (now_ - was[i]) / (secs * 1e4); was[i] = now_; return r; }   // of the last seconds, in per cent
static void watcher(void *)
{
    FILE *f = fopen("sdmc:/switch/fo4/fo4_where.log", "w"); static char b[24576]; if (f) setvbuf(f, nullptr, _IONBF, 0); int slot = 0; bool lived = false; static u64 way_[96][14]; if (!f) return;
    for (;;)
    {
        // twenty times a second while the game starts, later too, while crashes are looked for: each look holds all threads for a moment
        svcSleepThread(now() < 15 ? 15000000 : 50000000); if (g_dying) return;
        (void)lived;
        if (g_fsr) { static int mark; const char *f = "sdmc:/switch/fo4/user/fsr_try"; if (!mark && f4_fsr_count) { mark = 1; if (FILE *k = fopen(f, "w")) fclose(k); f4_log("%.2f s  FSR 3 begins\n", now()); } if (mark == 1 && f4_fsr_count > 300) { mark = 2; remove(f); f4_log("%.2f s  FSR 3: 300 pictures made\n", now()); }
            static bool bad; if (f4_fsr_failed && !bad) { bad = true; f4_log("FSR 3 can't be used here (see above): the world at the full size\n"); } }
        { static double last; static u32 was; double t = now(); if (t - last >= 10) { u32 f = f4_frames; int no, gave; f4_rescue_state(&no, &gave); f4_log("%.0f s  %.1f pictures a second, %lu MB free, ranges %zu of %zu MB used, processor %u MHz, chip %u MHz, memory %u MHz, %d C, %d blocks refused; the game waits %.0f%%, the chip idles %.0f%%, the drawing thread idles %.0f%%; FSR %d, scale %.2f\n", t, (f - was) / (t - last), heapGetFreeSize() >> 20, f4_vm_committed >> 20, f4_vm_reserved >> 20, g_clock_mhz(), g_gpu_mhz(), g_ram_mhz(), g_heat.load(), no, share(0, f4_wait_us, t - last), share(1, f4_gpu_idle_us, t - last), share(2, f4_cs_idle_us, t - last), f4_fsr_count, *(float *)AT(0x143850cb8)); last = t; was = f; } }
        int n = snprintf(b, sizeof b, "%.2f s, initializer %d\n", now(), f4_start_at);
        for (int i = 0; i < 96; i++)
        {
            u32 h = g_seen[i].handle; if (!h) continue; ThreadContext c; int k = 0; u64 *w = way_[i];
            if (R_FAILED(svcSetThreadActivity(h, ThreadActivity_Paused))) continue;
            if (R_SUCCEEDED(svcGetThreadContext3(&c, h))) { w[k++] = c.pc.x; w[k++] = c.lr; for (u64 fp = c.fp; k < 14 && fp > 0x1000 && readable(fp); fp = *(u64 *)fp) { w[k++] = ((u64 *)fp)[1]; if (*(u64 *)fp <= fp) break; } }
            svcSetThreadActivity(h, ThreadActivity_Runnable);
            if (n < (int)sizeof b - 1200) { n += snprintf(b + n, sizeof b - n, "%u:", g_seen[i].id); for (int j = 0; j < k; j++) { char t[96]; bool g = where(w[j], t, sizeof t); n += snprintf(b + n, sizeof b - n, " %s", g ? t + 5 : t); } n += snprintf(b + n, sizeof b - n, "\n"); }
        }
        n += snprintf(b + n, sizeof b - n, "-- end\n"); memset(b + n, ' ', sizeof b - n - 1); b[sizeof b - 1] = '\n';   // two places in turn: a look cut off by the end of the app leaves the one before whole
        fseek(f, slot * (long)sizeof b, SEEK_SET); fwrite(b, 1, sizeof b, f); slot ^= 1;
    }
}

// ---- last words: whatever ends the app without a word (the driver, DXVK, the C++ library, libnx) says so first
static void last_words(const char *what, u64 n)
{
    static std::atomic<int> said; if (said++ > 3) return; f4_log("%.2f s  THE APP IS ENDED BY %s (%#lx), called from:\n", now(), what, n);
    u64 fp = (u64)__builtin_frame_address(0); for (int i = 0; i < 24 && fp > 0x1000 && readable(fp); i++) { char t[96]; where(((u64 *)fp)[1], t, sizeof t); f4_log("  %s\n", t); u64 up = *(u64 *)fp; if (up <= fp) break; fp = up; }
}
// hold the game's threads so that the report about the graphics chip is finished before one of them stumbles over the lost device
static void hold_game()
{
    static std::atomic<int> done; if (done++) return; g_dying = true; u32 me = threadGetCurHandle(); mutexLock(&g_lock); int n = 0;   // nobody may be stopped while writing to the log
    for (auto &s : g_seen) { u32 h = s.handle; if (h && h != me && R_SUCCEEDED(svcSetThreadActivity(h, ThreadActivity_Paused))) n++; }
    mutexUnlock(&g_lock); svcSleepThread(30000000);   // the watcher stops at g_dying, but may have let one go on that it was looking at: once more
    mutexLock(&g_lock); for (auto &s : g_seen) { u32 h = s.handle; if (h && h != me && R_SUCCEEDED(svcSetThreadActivity(h, ThreadActivity_Paused))) n++; } mutexUnlock(&g_lock); f4_log("%d threads held; the report follows\n", n);
}
extern "C" {
void __real_abort(void); void __real___assert_func(const char *, int, const char *, const char *); void __real_exit(int); void __real__exit(int); Result __real_svcBreak(u32, uintptr_t, uintptr_t); void __real_diagAbortWithResult(Result); void __real_fatalThrow(Result);
Result __real_nvIoctl(u32, u32, void *);
Result __wrap_nvIoctl(u32 fd, u32 request, void *p)   // the driver asks after every batch whether the channel had an error; it does not say which
{
    Result r = __real_nvIoctl(fd, request, p); static std::atomic<int> told;
    if (request == 0xc0104817 && p) { NvNotification *n = (NvNotification *)p; if ((R_FAILED(r) || n->info32 || n->info16 || n->status) && told++ < 6) {
        f4_log("%.2f s  THE GRAPHICS CHIP: result %#x, error %u (31 = memory fault, 13 = drawing error, 8 = too long, 32 = command stream), %#x, status %#x\n", now(), r, n->info32, n->info16, n->status);
        NvError e = {}; Result q = nvioctlChannel_GetErrorInfo(fd, &e); f4_log("  details %#x: type %u:", q, e.type); for (int i = 0; i < 31; i++) f4_log(" %x", e.info[i]); f4_log("\n");
        static std::atomic<int> once; if (!once++) { FILE *k = fopen("sdmc:/switch/fo4/user/gpu_stage", "w"); if (k) { fprintf(k, "%d\n", g_gpu_stage < 3 ? g_gpu_stage + 1 : 3); fclose(k); } }
        const char *m = getenv("DXVK_DEBUG"); if (m && !strcmp(m, "hang")) hold_game(); } }
    return r;
}
void __wrap_abort(void) { last_words("abort", 0); __real_abort(); for (;;); }
void __wrap___assert_func(const char *f, int l, const char *fn, const char *e) { f4_log("assertion: %s:%d %s: %s\n", f, l, fn ? fn : "", e); last_words("an assertion", l); __real___assert_func(f, l, fn, e); for (;;); }
void __wrap_exit(int c) { last_words("exit", c); __real_exit(c); for (;;); }
void __wrap__exit(int c) { last_words("_exit", c); __real__exit(c); for (;;); }
Result __wrap_svcBreak(u32 r, uintptr_t a, uintptr_t b) { last_words("svcBreak", r); return __real_svcBreak(r, a, b); }
void __wrap_diagAbortWithResult(Result r) { last_words("diagAbortWithResult", r); __real_diagAbortWithResult(r); for (;;); }
void __wrap_fatalThrow(Result r) { last_words("fatalThrow", r); __real_fatalThrow(r); for (;;); }
}

// ---- the game
static void *run(void *)
{
    f4_loaded r;
    if (f4_load("sdmc:/switch/fo4/Fallout4.exe", &r)) { f4_log("Fallout4.exe: %s (%d of %d fingerprints)\n", r.error, r.probes_ok, r.probes); g_state = 2; return nullptr; }
    f4_log("%.2f s  Fallout4.exe loaded; %u of %u functions, %u pointers to missing ones\n", now(), f4_listed_count - f4_missing_count, f4_listed_count, r.to_missing + r.to_inside);
    if (g_fsr) { f4_draw_scale(g_scale); f4_log("the world is drawn at %.4f of the picture\n", *(float *)AT(0x143850cc0)); }   // only now: loading the exe puts its own values there
    table(); f4_watch(1, threadGetCurHandle(), 1); { static Thread w; if (R_SUCCEEDED(threadCreate(&w, watcher, nullptr, nullptr, 0x40000, 0x2b, 5))) threadStart(&w); }
    int e = w__initterm_e(AT(0x142c48858), AT(0x142c48880)); if (e) { f4_log("the first initializers gave %d\n", e); g_state = 2; return nullptr; }
    w__initterm(AT(0x142c18670), AT(0x142c48850)); f4_log("%.2f s  all 24635 initializers ran, %lu MB free; WinMain\n", now(), heapGetFreeSize() >> 20);
    int code = ((int (*)(void *, void *, char *, int))f4_native(0x140d35930))(f4_image, nullptr, (char *)"", 10);
    f4_log("%.2f s  WinMain gave %d\n", now(), code); g_state = 1; return nullptr;
}
// ---- the processor's clock, as in the FNV port (host_window_switch2.cpp): an app starts at about 1100 MHz; the highest rate the console offers (1702 MHz there) has to be asked for. The session stays open,
// closing it lets the clock fall back.
// The graphics chip limits the game in the hands. The system gives it 561 MHz there, 1007 in the dock. No voltages, nothing kept: the session ends with the app.
// 1389 MHz, the highest the console offers, is what auto means. Only a chip at 80 C brings it down to 1007, and at 70 C it goes up again.
// What counts without a line in fo4_options.txt: neither above what the dock has unless its player asks for it.
#define GPU_CLOCK "1007"
#define RAM_CLOCK "off"
static ClkrstSession g_clock; static bool g_clock_open; static u32 g_clock_want; static std::atomic<u32> g_clock_now;
static u32 g_clock_mhz() { return g_clock_now / 1000000; }
static void raise_clock()
{
    Result r = clkrstInitialize(); if (R_FAILED(r)) { f4_log("processor clock: no service (%#x), it stays as it is\n", r); return; }
    r = clkrstOpenSession(&g_clock, PcvModuleId_CpuBus, 3); if (R_FAILED(r)) { f4_log("processor clock: no session (%#x), it stays as it is\n", r); clkrstExit(); return; }
    g_clock_open = true; u32 before = 0, after = 0, rates[32]; s32 n = 0; PcvClockRatesListType type = PcvClockRatesListType_Invalid; clkrstGetClockRate(&g_clock, &before);
    if (R_SUCCEEDED(clkrstGetPossibleClockRates(&g_clock, rates, 32, &type, &n))) for (s32 i = 0; i < n; i++) if (rates[i] > g_clock_want) g_clock_want = rates[i];
    if (!g_clock_want) g_clock_want = 1700000000u;
    r = clkrstSetClockRate(&g_clock, g_clock_want); clkrstGetClockRate(&g_clock, &after); g_clock_now = after;
    f4_log("processor clock: %u -> %u MHz (asked for %u, %s%d rates offered)\n", before / 1000000, after / 1000000, g_clock_want / 1000000, R_FAILED(r) ? "refused, " : "", n);
}
static void keep_clock()   // the HOME menu, docking and undocking set it back: looked at once a second
{
    if (!g_clock_open) return; u32 now_ = 0; if (R_FAILED(clkrstGetClockRate(&g_clock, &now_))) return; g_clock_now = now_; if (now_ == g_clock_want) return;
    static int told; clkrstSetClockRate(&g_clock, g_clock_want); u32 after = 0; clkrstGetClockRate(&g_clock, &after); g_clock_now = after; if (told++ < 20) f4_log("%.0f s  processor clock set again: %u -> %u MHz\n", now(), now_ / 1000000, after / 1000000);
}
static ClkrstSession g_gpu; static bool g_gpu_open; static u32 g_gpu_want; static std::atomic<u32> g_gpu_now;
static u32 g_gpu_mhz() { return g_gpu_now / 1000000; }
static const u32 g_gpu_dock = 1007250000u; static u32 g_gpu_full; static TsSession g_ts; static bool g_ts_open;   // g_gpu_full: where it goes back to after a hot spell
static void heat_open()
{
    Result r = tsInitialize(); if (R_SUCCEEDED(r)) { r = tsOpenSession(&g_ts, TsDeviceCode_LocationExternal); g_ts_open = R_SUCCEEDED(r); } float t = 0; if (g_ts_open) { r = tsSessionGetTemperature(&g_ts, &t); if (R_FAILED(r) || t < 1 || t > 130) { tsSessionClose(&g_ts); g_ts_open = false; } }
    if (g_ts_open) { g_heat = (int)t; f4_log("the chip's temperature: %d C\n", (int)t); } else f4_log("the chip's temperature can't be read (%#x)\n", r);
}
static void raise_gpu()   // fo4_options.txt: gpu_clock = auto | off | <MHz>; auto is 1389
{
    heat_open(); const char *o = f4_option("gpu_clock", GPU_CLOCK); if (!strcmp(o, "off")) { f4_log("graphics clock: left as it is (gpu_clock = off)\n"); return; }
    if (!g_clock_open && R_FAILED(clkrstInitialize())) { f4_log("graphics clock: no service, it stays as it is\n"); return; }
    Result r = clkrstOpenSession(&g_gpu, PcvModuleId_GPU, 3); if (R_FAILED(r)) { f4_log("graphics clock: no session (%#x), it stays as it is\n", r); return; }
    u32 before = 0, after = 0, rates[32] = {}, most = 0; s32 n = 0; PcvClockRatesListType type = PcvClockRatesListType_Invalid; clkrstGetClockRate(&g_gpu, &before);
    clkrstGetPossibleClockRates(&g_gpu, rates, 32, &type, &n); char list[260] = ""; size_t k = 0; for (s32 i = 0; i < n && i < 32; i++) { if (rates[i] > most) most = rates[i]; if (k < sizeof list - 8) k += snprintf(list + k, sizeof list - k, " %u", rates[i] / 1000000); }
    f4_log("graphics clock: %u MHz now; offered (list type %d):%s\n", before / 1000000, (int)type, n ? list : " nothing"); g_gpu_now = before;
    int mhz = !strcmp(o, "auto") ? 1389 : atoi(o); u32 top = g_gpu_dock; if (mhz >= 300 && mhz <= 1007) { u32 t = mhz * 1000000u + 999999u; if (t < top) top = t; }
    if (mhz > 1007)
    {
        u32 want = mhz > 2000 ? most : mhz * 1000000u + 999999u; if (want > most) want = most;   // never more than the console itself offers
        if (want > g_gpu_dock)
        {
            r = clkrstSetClockRate(&g_gpu, want); clkrstGetClockRate(&g_gpu, &after); f4_log("graphics clock: asked for %u MHz (more than in the dock): %s%u MHz\n", want / 1000000, R_FAILED(r) ? "refused, " : "", after / 1000000);
            if (R_SUCCEEDED(r) && after > g_gpu_dock && after <= most) { g_gpu_full = g_gpu_want = g_gpu_now = after; g_gpu_open = true; return; }
            clkrstSetClockRate(&g_gpu, before); f4_log("graphics clock: that is not to be had, so as usual\n");
        }
    }
    if (before >= top) { clkrstCloseSession(&g_gpu); return; }   // the dock has it already
    u32 tries[40]; int m = 0; if (type == PcvClockRatesListType_Discrete) { for (u32 below = top + 1;;) { u32 best = 0; for (s32 i = 0; i < n && i < 32; i++) if (rates[i] < below && rates[i] > best) best = rates[i]; if (best <= before) break; tries[m++] = below = best; } }
    else for (u32 t : {1007250000u, 921600000u, 844800000u, 768000000u, 691200000u, 614400000u}) if (t <= top && t > before) tries[m++] = t;
    for (int i = 0; i < m; i++) { r = clkrstSetClockRate(&g_gpu, tries[i]); clkrstGetClockRate(&g_gpu, &after); f4_log("graphics clock: asked for %u MHz: %s%u MHz\n", tries[i] / 1000000, R_FAILED(r) ? "refused, " : "", after / 1000000); if (after > before && after <= g_gpu_dock) { g_gpu_want = after; g_gpu_open = true; break; } }
    if (after > g_gpu_dock) { clkrstSetClockRate(&g_gpu, before); clkrstGetClockRate(&g_gpu, &after); }
    g_gpu_now = after; if (!g_gpu_open) { f4_log("graphics clock: it stays at %u MHz\n", after / 1000000); clkrstCloseSession(&g_gpu); }
}
static void gpu_to(u32 hz, const char *why)
{
    clkrstSetClockRate(&g_gpu, hz); u32 after = 0; clkrstGetClockRate(&g_gpu, &after); g_gpu_want = after < hz && after > hz / 20 * 19 ? after : hz; g_gpu_now = after; f4_log("%.0f s  graphics clock: %s: now %u MHz\n", now(), why, after / 1000000);
}
static void keep_gpu()   // set again after sleep, the HOME menu and the dock, however often
{
    static double looked, again, pause; static int hot, often; static double since; double t = now();
    if (t - looked >= 2) { looked = t; float c = 0; if (g_ts_open) { if (R_SUCCEEDED(tsSessionGetTemperature(&g_ts, &c)) && c > 0) g_heat = (int)c; else g_heat = -1; }
        if (g_gpu_open && g_gpu_full) { int h = g_heat; hot = h >= 80 ? hot + 1 : 0; char w[80]; snprintf(w, sizeof w, "the chip is at %d C", h); if (hot >= 2 && g_gpu_want > g_gpu_dock) gpu_to(g_gpu_dock, w); else if (h > 0 && h <= 70 && g_gpu_want < g_gpu_full) gpu_to(g_gpu_full, w); } }
    if (!g_gpu_open || t < pause) return; u32 now_ = 0; if (R_FAILED(clkrstGetClockRate(&g_gpu, &now_))) return; g_gpu_now = now_;
    if (now_ >= g_gpu_want) { if (again && t >= again) { again = 0; clkrstSetClockRate(&g_gpu, 561000000u); gpu_to(g_gpu_want, "asked for once more, five seconds later"); } return; }   // after sleep the chip was at half its speed with the right number: a try
    if (t - since > 60) { since = t; often = 0; } if (++often > 20) { often = 0; since = t; pause = t + 30; f4_log("%.0f s  graphics clock: the system took it back 20 times in a minute, asked for again in 30 s\n", t); return; }
    clkrstSetClockRate(&g_gpu, g_gpu_want); u32 after = 0; clkrstGetClockRate(&g_gpu, &after); g_gpu_now = after; again = t + 5; f4_log("%.0f s  graphics clock set again: %u -> %u MHz\n", t, now_ / 1000000, after / 1000000);
}
// The memory: 2133 MHz in the hands, 3200 in the dock; auto asks for 4266, then 3750, then 3200, never more than the console says its memory can do. Only a refusal leads to the next one: memory that is not stable is not noticed. Same rules as for the graphics chip: set again after sleep,
// HOME and the dock, 3200 while the chip is at 80 C, how the last run ended does not count, nothing stays after the app.
static ClkrstSession g_ram; static bool g_ram_open; static u32 g_ram_want, g_ram_full; static std::atomic<u32> g_ram_now; static const u32 g_ram_dock = 3200000000u;
static u32 g_ram_mhz() { return g_ram_now / 1000000; }
static u32 ram_set(u32 hz) { Result r = clkrstSetClockRate(&g_ram, hz); u32 after = 0; clkrstGetClockRate(&g_ram, &after); g_ram_now = after; f4_log("%.0f s  memory clock: asked for %u MHz: %s%u MHz\n", now(), hz / 1000000, R_FAILED(r) ? "refused, " : "", after / 1000000); return after; }
static void raise_ram()   // fo4_options.txt: ram_clock = auto | off | <MHz>; after raise_clock() and raise_gpu()
{
    const char *o = f4_option("ram_clock", RAM_CLOCK); bool off = !strcmp(o, "off"); if (!g_clock_open && R_FAILED(clkrstInitialize())) { f4_log("memory clock: no service, it stays as it is\n"); return; }
    Result r = clkrstOpenSession(&g_ram, PcvModuleId_EMC, 3); if (R_FAILED(r)) { f4_log("memory clock: no session (%#x), it stays as it is\n", r); return; }
    u32 before = 0, rates[32] = {}, most = 0; s32 n = 0; PcvClockRatesListType type = PcvClockRatesListType_Invalid; clkrstGetClockRate(&g_ram, &before); g_ram_now = before; if (R_FAILED(clkrstGetPossibleClockRates(&g_ram, rates, 32, &type, &n))) n = 0;
    char list[260] = ""; size_t k = 0; for (s32 i = 0; i < n && i < 32; i++) { if (rates[i] > most) most = rates[i]; if (k < sizeof list - 8) k += snprintf(list + k, sizeof list - k, " %u", rates[i] / 1000000); }
    f4_log("memory clock: %u MHz now; offered (list type %d):%s\n", before / 1000000, (int)type, n ? list : " nothing"); if (off) { f4_log("memory clock: left as it is (ram_clock = off)\n"); clkrstCloseSession(&g_ram); return; }
    u32 mhz = !strcmp(o, "auto") ? 4266 : (u32)atoi(o); if (mhz < 1600 || mhz > 4266) { f4_log("memory clock: ram_clock = %s is not between 1600 and 4266, taken as auto\n", o); mhz = 4266; } if (!most) most = g_ram_dock;   // nothing said: no more than in the dock
    static const u32 steps[] = {4266000000u, 3750000000u, 3200000000u, 2750000000u}; u32 limit = mhz * 1000000u; if (limit > most) limit = most;   // the steps Sky-OC knows; a list of single rates counts more
    for (int i = 0; i < 4; i++)
    {
        u32 t = steps[i]; if (t > limit || t <= before) continue; if (type == PcvClockRatesListType_Discrete) { bool there = false; for (s32 j = 0; j < n && j < 32; j++) there |= rates[j] == t; if (!there) continue; }
        u32 after = ram_set(t); if (after > before && after <= limit) { g_ram_full = g_ram_want = after; g_ram_open = true; return; }
        if (after != before) ram_set(before);   // rounded to more than was asked for, or to less than before
    }
    f4_log("memory clock: it stays at %u MHz\n", g_ram_mhz()); clkrstCloseSession(&g_ram);
}
static void keep_ram()   // once a second
{
    if (!g_ram_open) return; static int hot, often; static double since, pause; double t = now(); int h = g_heat; hot = h >= 80 ? hot + 1 : 0;
    if (hot >= 4 && g_ram_want > g_ram_dock) { f4_log("%.0f s  memory clock: the chip is at %d C\n", t, h); g_ram_want = g_ram_dock; ram_set(g_ram_want); } else if (h > 0 && h <= 70 && g_ram_want < g_ram_full) { f4_log("%.0f s  memory clock: the chip is at %d C again\n", t, h); g_ram_want = g_ram_full; ram_set(g_ram_want); }
    if (t < pause) return; u32 now_ = 0; if (R_FAILED(clkrstGetClockRate(&g_ram, &now_))) return; g_ram_now = now_; if (now_ >= g_ram_want) return;
    if (t - since > 60) { since = t; often = 0; } if (++often > 20) { often = 0; since = t; pause = t + 30; f4_log("%.0f s  memory clock: the system took it back 20 times in a minute, asked for again in 30 s\n", t); return; }
    f4_log("%.0f s  memory clock: the system set it to %u MHz\n", t, now_ / 1000000); ram_set(g_ram_want);
}
static void look_at_power()   // only read: battery, charger and what the system says of its voltage, whenever one of them changes (is the chip slower without a charger?)
{
    static int open; static double looked = -100; static u32 was = ~0u; double t = now(); if (t - looked < 5 || open < 0) return; looked = t;
    if (!open) { Result r = psmInitialize(); open = R_SUCCEEDED(r) ? 1 : -1; if (open < 0) { f4_log("battery and charger can't be read (%#x)\n", r); return; } }
    u32 pc = 0; PsmChargerType c = PsmChargerType_Unconnected; PsmBatteryVoltageState v = PsmBatteryVoltageState_Normal; bool enough = false; Result a = psmGetBatteryChargePercentage(&pc), b = psmGetChargerType(&c), d = psmGetBatteryVoltageState(&v), e = psmIsEnoughPowerSupplied(&enough);
    u32 is = pc / 5 << 16 | (u32)c << 8 | (u32)v << 4 | enough; if (is == was) return; was = is;
    f4_log("%.0f s  battery %u %%, charger %d (0 none, 1 full, 2 low, 3 not supported), enough power %d, voltage state %d (3 normal, 2 no boost)%s\n", t, pc, (int)c, enough, (int)v, R_FAILED(a) || R_FAILED(b) || R_FAILED(d) || R_FAILED(e) ? "; not all of it could be read" : "");
}
int main()
{
    g_begin = armGetSystemTick(); mutexInit(&g_lock); mkdir("sdmc:/switch/fo4/user", 0777); mkdir("sdmc:/switch/fo4/cache", 0777); mkdir("sdmc:/switch/fo4/cache/mesa", 0777);
    for (const char *k : {"fo4", "fo4_where"}) { char x[80], y[80]; for (int i = 6; i >= 1; i--) { if (i > 1) snprintf(x, sizeof x, "sdmc:/switch/fo4/%s_old%d.log", k, i - 1); else snprintf(x, sizeof x, "sdmc:/switch/fo4/%s.log", k); snprintf(y, sizeof y, "sdmc:/switch/fo4/%s_old%d.log", k, i); remove(y); rename(x, y); } }
    way_pick(); f4_pool_on = g_way != 3; f4_no_shot = g_way == 1; f4_hide_saves = g_way >= 2; if (g_way == 3) setenv("MESA_SHADER_CACHE_DISABLE", "true", 1);
    if (freopen("sdmc:/switch/fo4/fo4_err.log", "w", stderr)) setvbuf(stderr, nullptr, _IONBF, 0);   // what the driver and the C library say
     g_log = fopen("sdmc:/switch/fo4/fo4.log", "w");
    setenv("MESA_SHADER_CACHE_DIR", "sdmc:/switch/fo4/cache/mesa", 1); setenv("DXVK_SHADER_CACHE_PATH", "sdmc:/switch/fo4/cache", 1); setenv("DXVK_SHADER_CACHE", "0", 1);   // off: a start that read it back stood still at its lock. The driver keeps its own
    setenv("DXVK_CONFIG", "dxgi.maxDeviceMemory = 2048; dxvk.enableMemoryDefrag = False", 1);   // no moving of graphics memory while the game runs: the device was lost with it
    // what is tried against the graphics chip's failures (error 13 in the vault): each run that ends with one moves on (user/gpu_stage). A stage that holds stays.
    int stage = 0; { FILE *k = fopen("sdmc:/switch/fo4/user/gpu_stage", "r"); if (k) { if (fscanf(k, "%d", &stage) != 1 || stage < 0) stage = 0; if (stage > 3) stage = 3; fclose(k); } } g_gpu_stage = stage;
    static const char *const nvk[5] = {"errors,full_arena_flush,full_cmd_flush,full_push_desc", "errors,full_arena_flush,full_cmd_flush,full_push_desc,no_cbuf,no_compression", "errors", "errors", "errors"};
    setenv("NVK_DEBUG", nvk[stage], 1); if (stage == 1) setenv("DXVK_CONFIG", "dxgi.maxDeviceMemory = 2048; dxvk.enableMemoryDefrag = False; dxvk.enableGraphicsPipelineLibrary = False", 1);
    // which driver is linked in (Makefile DRIVER=new): only the one of 23 November has this function. It skips hidden surfaces (ZCULL) and compresses the drawn-into pictures; fo4_options.txt: zcull = off, compression = off
    { bool fresh = ouncevk_profile_record_ns != nullptr; const char *z = f4_option("zcull", "on"), *c = f4_option("compression", "on"); setenv("F4_ZCULL", z, 1); if (!strcmp(c, "off")) setenv("NVK_DEBUG", (std::string(getenv("NVK_DEBUG")) + ",no_compression").c_str(), 1);
      f4_log("graphics driver of %s\n", fresh ? "23 November" : "17 November"); if (fresh) f4_log("zcull = %s, compression = %s\n", z, c); }
    {   // effects that upset the graphics chip before: named in the last log ("F4 EFFECT TO LEAVE OUT"), kept in user/effects_out.txt, left out from then on
        static char out[1200]; size_t n = snprintf(out, sizeof out, "580947c4,6aaa1a18"); char l[600], v[16]; const char *kept = "sdmc:/switch/fo4/user/effects_out.txt";
        if (FILE *k = fopen(kept, "r")) { while (fgets(l, sizeof l, k)) if (sscanf(l, "%8[0-9a-f]", v) == 1 && strlen(v) == 8 && !strstr(out, v) && n + 10 < sizeof out) n += snprintf(out + n, sizeof out - n, ",%s", v); fclose(k); }
        if (FILE *k = fopen("sdmc:/switch/fo4/fo4_old1.log", "r")) { while (fgets(l, sizeof l, k)) { char *p = strstr(l, "F4 EFFECT TO LEAVE OUT: ");
            if (p && sscanf(p + 24, "%8[0-9a-f]", v) == 1 && strlen(v) == 8 && !strstr(out, v) && n + 10 < sizeof out) { n += snprintf(out + n, sizeof out - n, ",%s", v); if (FILE *w = fopen(kept, "a")) { fprintf(w, "%s\n", v); fclose(w); } f4_log("a new effect is left out: %s\n", v); } } fclose(k); }
        // fo4_options.txt: effects = off (the ones that crash the graphics chip are left out) | on | wait (everything before them is finished first) | simple (their quickly built shaders only)
        const char *fx = f4_option("effects", "off"); if (strcmp(fx, "off")) { setenv("F4_FX_VS", out, 1); if (!strcmp(fx, "wait")) setenv("F4_FX", "barrier", 1); if (!strcmp(fx, "simple")) setenv("F4_PIPE", "base", 1); f4_log("effects that crashed before are drawn (effects = %s): %s\n", fx, out); }
        else if (stage >= 2) { setenv("F4_SKIP_VS", out, 1); f4_log("effects left out: %s\n", out); } setenv("F4_EFFECT_VS", effect_vs, 1); } if (stage >= 3) setenv("DXVK_DEBUG", "hang", 1);
    f4_log("graphics stage %d: driver %s%s%s\n", stage, nvk[stage], stage == 1 ? ", whole pipelines" : stage == 2 || stage == 3 ? ", two effects left out" : "", stage >= 3 ? ", steps noted" : "");
    // pictures a second, graphics memory and shaders in the corner: only with a file sdmc:/switch/fo4/hud (the log has the numbers too)
    if (!access("sdmc:/switch/fo4/hud", F_OK)) setenv("DXVK_HUD", "fps,memory,compiler", 0);
    {   // fo4_options.txt: mods = on | off. The game's list of plugins is moved aside and back; nothing is deleted
        const char *on = "sdmc:/switch/fo4/user/AppData/Local/Fallout4/Plugins.txt", *off = "sdmc:/switch/fo4/user/AppData/Local/Fallout4/Plugins_off.txt"; bool want = strcmp(f4_option("mods", "on"), "off"), have = !access(on, F_OK), aside = !access(off, F_OK);
        if (!want && have) { if (aside) remove(off); rename(on, off); have = false; } else if (want && !have && aside) { rename(off, on); have = true; } f4_log("mods: %s\n", have ? "the plugins of Plugins.txt" : "none");
        // detail = medium | lean | full: how far things are drawn; fewer draws a picture than with the settings files (about a third of them are the sun's shadows). Only for this run, the files stay as they are.
        // medium: objects, items and full models nearly as far as in the files (4.5, 2.5, 3500, 2000), the shadows stay short (they cost most and are seen least)
        const char *detail = f4_option("detail", "medium"); bool lean = !strcmp(detail, "lean"), full = !strcmp(detail, "full");
        if (!full) f4_ini_force(lean ? "Display/fDirShadowDistance=2000.0;Display/fShadowDistance=2000.0;LOD/fLODFadeOutMultObjects=3.0;LOD/fLODFadeOutMultItems=1.5;Display/fMeshLODLevel1FadeDist=2500.0;Display/fMeshLODLevel2FadeDist=1400.0"
                                     : "Display/fDirShadowDistance=2000.0;Display/fShadowDistance=2000.0;LOD/fLODFadeOutMultObjects=4.0;LOD/fLODFadeOutMultItems=2.2;Display/fMeshLODLevel1FadeDist=3200.0;Display/fMeshLODLevel2FadeDist=1800.0");
        f4_log("detail: %s\n", full ? "full" : lean ? "lean" : "medium");
    }
    {   // the picture's size: 1920x1080 in the dock, 1600x900 in the hands.
        // fo4_options.txt: resolution = auto | 720 | 900 | 1080 | file (what Fallout4Prefs.ini says)
        const char *o = f4_option("resolution", "auto"); int h = atoi(o); bool dock = appletGetOperationMode() == AppletOperationMode_Console;
        if (!h && strcmp(o, "file")) h = dock ? 1080 : 900; if (h >= 480 && h <= 1080) { f4_want_h = h; f4_want_w = (h * 16 / 9 + 1) & ~1; }
        // FSR 3: the world at 1280x720, the picture and the menus at 1920x1080. fo4_options.txt: fsr = auto (in the hands) | on | off. A start that ended before FSR had made 600 pictures leaves user/fsr_try: the next is without
        const char *fsr = f4_option("fsr", "auto"), *sharp = f4_option("fsr_sharp", "0.5"), *mark = "sdmc:/switch/fo4/user/fsr_try"; bool use = !strcmp(fsr, "3") || !strcmp(fsr, "on"), died = !access(mark, F_OK);
        if (use && died) { remove(mark); f4_log("FSR 3: off for this start, the last one ended early with it\n"); use = false; }
        if (use) { f4_want_w = 1920; f4_want_h = 1080;
            // fsr_mode = performance (the world at 960x540) | balanced (1132x637) | quality (1280x720). The game's controller clears the low 14 bits of the scale: these have none. Finer textures go with it, as AMD advises (half of it)
            const char *mode = f4_option("fsr_mode", "performance"); g_scale = !strcmp(mode, "quality") ? 0.6669921875f : !strcmp(mode, "balanced") ? 0.58984375f : 0.5f;
            setenv("DXVK_CONFIG", (std::string(getenv("DXVK_CONFIG")) + (g_scale > 0.6f ? "; d3d11.samplerLodBias = -0.3" : "; d3d11.samplerLodBias = -0.5")).c_str(), 1);
            setenv("F4_FSR", "1", 1); setenv("F4_FSR_SHARP", sharp, 1); g_fsr = 1; }
        f4_log("%s; picture %d x %d (resolution = %s); FSR 3 %s (fsr = %s)\n", dock ? "in the dock" : "handheld", f4_want_w, f4_want_h, o, use ? (g_scale > 0.6f ? "on, the world at 1280 x 720" : g_scale > 0.55f ? "on, the world at 1132 x 637" : "on, the world at 960 x 540") : "off", fsr);
        // FSR 1 (auto): everything is drawn at the picture's size and enlarged to the screen at the very end
        if (!use && strcmp(fsr, "off")) { setenv("F4_FSR1", "1", 1); setenv("F4_FSR1_SHARP", f4_option("fsr1_sharp", "0.2"), 1); f4_log("FSR 1 enlarges the picture to the screen's size\n"); }
        setenv("F4_TIMES", f4_option("times", "60,30"), 1);   // what the chip's time goes to: 60 pictures every 30 seconds
    }
    // the settings of the first start; later the game's own file stays as the player leaves it. Delete user/prefs_1 to get these again
    if (access("sdmc:/switch/fo4/user/prefs_1", F_OK))
    {
        static const char *const d[] = {"Documents", "Documents/My Games", "Documents/My Games/Fallout4"}; char t[200]; for (auto x : d) { snprintf(t, sizeof t, "sdmc:/switch/fo4/user/%s", x); mkdir(t, 0777); }
        FILE *f = fopen("sdmc:/switch/fo4/user/Documents/My Games/Fallout4/Fallout4Prefs.ini", "wb"); bool ok = f;
        if (f) { for (auto x : g_prefs) for (const char *c = x; *c; c++) { if (*c == '\n') fputc('\r', f); fputc(*c, f); } ok = !fclose(f); }
        if (ok) { f = fopen("sdmc:/switch/fo4/user/prefs_1", "w"); if (f) fclose(f); } f4_log("settings for the Switch %s\n", ok ? "written" : "could NOT be written");
    }
    u64 total = 0; svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0); f4_log("Fallout 4 for Switch 2, " __DATE__ " " __TIME__ "; %lu MB for the app\n", total >> 20);
    f4_log("way %d: %s\n", g_way, g_way == 0 ? "everything" : g_way == 1 ? "no picture of the save in the menu" : g_way == 2 ? "saves are not listed" : "saves are not listed, old memory layout, no shader cache"); raise_clock(); raise_gpu(); raise_ram(); f4_rescue_init();
    { f4_log("placing in red: %s\n", f4_place_in_red ? "on" : "off"); }
    { int ok = f4_catch_crashes(); f4_log("%scrashes %s\n", f4_crash_report(), ok ? "are logged" : "cannot be logged"); }
    if (total < 6ull << 30) f4_log("too little memory: start hbmenu by holding R while opening a game\n");
    else
    {
        g_exit_locked = R_SUCCEEDED(appletLockExit()); if (!g_exit_locked) f4_log("closing from the HOME menu can't be waited for\n");   // up to 15 seconds, then the system closes it anyway
        pthread_attr_t at; pthread_attr_init(&at); size_t size = 32u << 20; void *stack = aligned_alloc(4096, size); pthread_t th; int e = stack ? pthread_attr_setstack(&at, stack, size) : -1;
        if (!e) e = pthread_create(&th, &at, run, nullptr);
        if (e) f4_log("no thread for the game (%d)\n", e);
        else for (int i = 1; !g_state; i++) {
            static u32 seen; static int still; if (u32 f = f4_frames; f != seen) seen = f, still = 0; else still++;   // turns without a new picture; none pass while the HOME menu is open
            if (!appletMainLoop()) { bool stuck = still > 600; f4_log("%.2f s  closed from the HOME menu%s\n", now(), stuck ? ", without a picture for ten seconds before" : ""); break; }   // reached only thanks to the lock above
            svcSleepThread(16000000); if (i % 60 == 0) { keep_clock(); keep_ram(); } keep_gpu(); look_at_power(); }   // focus and the wish to close reach the game through f4_window.c's hook
        for (int i = 0; !e && !g_state && i < 300; i++) svcSleepThread(16000000);   // asked to close: five seconds for the game to do it itself
        f4_log("%.2f s  end (%d)\n", now(), g_state.load()); let_exit();
    }
    if (g_log) fclose(g_log);
    g_log = nullptr; svcExitProcess();   // the game's threads may still run
}
