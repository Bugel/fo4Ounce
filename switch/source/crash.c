// Crashes on the Switch 2. Homebrew runs inside the process of a game (kaiHEN), and the system reports a crash to the start address of that process, which is
// the game's own code; libnx's handler is never asked. Nintendo's library in that process (nnSdk) passes a crash on to a function set with
// nn::os::SetUserExceptionHandler, so that is looked up in the library's own symbol table and called. Then __libnx_exception_handler gets the crash after all.
#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
void __libnx_exception_handler(ThreadExceptionDump *x);
static char said[2048]; static size_t said_n;
static void say(const char *f, ...) { va_list a; va_start(a, f); int n = vsnprintf(said + said_n, sizeof said - said_n, f, a); va_end(a); if (n > 0 && said_n + n < sizeof said) said_n += n; }
const char *f4_crash_report(void) { return said; }   // what the search found, for the log
extern char __start__;
typedef struct { u32 name; u8 info, other; u16 shndx; u64 value, size; } Sym;
static void *lookup(u64 base, u64 end, const char *want, int *syms)   // in one module: MOD0 -> .dynamic -> symbols
{
    u32 off = *(u32 *)(base + 4); if (off & 3 || base + off + 28 > end) return NULL;
    MemoryInfo mi; u32 pi; u64 m = base + off; if (R_FAILED(svcQueryMemory(&mi, &pi, m)) || !(mi.perm & Perm_R) || *(u32 *)m != 0x30444f4d) return NULL;
    u64 dyn = m + *(s32 *)(m + 4); if (R_FAILED(svcQueryMemory(&mi, &pi, dyn)) || !(mi.perm & Perm_R)) return NULL;
    u64 sym = 0, str = 0, strsz = 0, hash = 0, gnu = 0;
    for (u64 *d = (u64 *)dyn; (u64)(d + 2) <= mi.addr + mi.size && d[0]; d += 2) switch (d[0]) { case 4: hash = d[1]; break; case 5: str = d[1]; break; case 6: sym = d[1]; break; case 10: strsz = d[1]; break; case 0x6ffffef5: gnu = d[1]; break; }
    if (!sym || !str) return NULL;
    if (sym < base) sym += base, str += base, hash = hash ? hash + base : 0;   // not yet relocated: offsets
    if (R_FAILED(svcQueryMemory(&mi, &pi, sym)) || !(mi.perm & Perm_R)) return NULL;
    u32 n = hash ? ((u32 *)hash)[1] : str > sym ? (u32)((str - sym) / sizeof(Sym)) : 0; *syms = n;
    for (u32 i = 0; i < n; i++) { Sym *s = (Sym *)sym + i; if ((u64)(s + 1) > mi.addr + mi.size) break; if (s->value && s->name < strsz && !strcmp((char *)str + s->name, want)) return (void *)(base + s->value); }
    return NULL;
}
static int busy;
static void handler(void *info)   // nn::os::UserExceptionInfo has the layout of libnx's ThreadExceptionDump
{
    if (__atomic_exchange_n(&busy, 1, __ATOMIC_SEQ_CST)) for (;;) svcSleepThread(1000000000);
    __libnx_exception_handler((ThreadExceptionDump *)info); svcExitProcess();
}
int f4_catch_crashes(void)   // 1 when the handler is set
{
    typedef void (*Set)(void (*)(void *), void *, size_t, void *); static u8 stack[0x20000] __attribute__((aligned(4096))); Set set = NULL; int modules = 0;
    for (u64 a = 0;;) {
        MemoryInfo mi; u32 pi; if (R_FAILED(svcQueryMemory(&mi, &pi, a))) break; u64 next = mi.addr + mi.size;
        if (mi.perm == Perm_X) say("  %#lx +%#lx: code that cannot be read, type %#x\n", mi.addr, mi.size, mi.type);
        if (mi.perm == Perm_Rx && mi.size > 0x1000) {
            int n = 0; void *f = NULL; if (mi.addr != (u64)&__start__) f = lookup(mi.addr, mi.addr + mi.size, "_ZN2nn2os23SetUserExceptionHandlerEPFvPNS0_17UserExceptionInfoEEPvmS2_", &n);
            modules++; say("  %#lx +%#lx type %#x: %d symbols%s\n", mi.addr, mi.size, mi.type, n, f ? ", SetUserExceptionHandler is here" : ""); if (f && !set) set = (Set)f;
        }
        if (next <= a) break; a = next;
    }
    say("  %d modules; crash handler: %s\n", modules, set ? "set" : "not found"); if (!set) return 0;
    set(handler, stack, sizeof stack, NULL); return 1;   // no place for the information: it is put on the stack given here
}
