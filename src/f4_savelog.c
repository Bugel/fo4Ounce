// The way of the save list, step by step into the log, and two ways round it.
// The game's functions are wrapped at link time (WRAP_GAME in switch/Makefile and tools/host.sh).
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
void f4_log(const char *f, ...);
int f4_no_shot, f4_hide_saves;   // 1: the menu is told that a save has no picture; no save is found at all
static int told;
#define SAY(...) do { if (told < 120) { told++; f4_log("save list: " __VA_ARGS__); } } while (0)
uint64_t __real_f_140ceeb90(void *, uint64_t); uint32_t __real_f_140cdab70(void *, uint32_t);
// A wrapper must hand on what the function returns: one of 140cda3e0 that did not (it gives the bytes read, though the source says void) makes every save look corrupt.
uint64_t __wrap_f_140ceeb90(void *a, uint64_t id) { SAY("being built\n"); uint64_t r = __real_f_140ceeb90(a, id); SAY("built, %u saves\n", *(uint32_t *)((char *)a + 0x18)); return r; }
uint32_t __wrap_f_140cdab70(void *e, uint32_t kind) { uint32_t h = __real_f_140cdab70(e, kind); SAY("a picture of height %u%s\n", h, f4_no_shot ? ", left out" : ""); return f4_no_shot ? 0 : h; }
// loading: what the game's own steps say in the end
uint64_t __real_f_140ced6f0(void *, void *, uint64_t, uint64_t, uint64_t, uint64_t); uint8_t __real_f_140cde9f0(void *, void *, bool, void *); bool __real_f_140cdad50(void *);
uint64_t __wrap_f_140ced6f0(void *m, void *name, uint64_t c, uint64_t d, uint64_t e, uint64_t f) { f4_log("load: %.120s\n", name ? (char *)name : "?"); uint64_t r = __real_f_140ced6f0(m, name, c, d, e, f); f4_log("load: %s\n", r & 255 ? "done" : "FAILED"); return r; }
uint8_t __wrap_f_140cde9f0(void *g, void *file, bool any, void *missing) { uint8_t r = __real_f_140cde9f0(g, file, any, missing); f4_log("load: the contents are %s\n", r ? "read" : "REFUSED"); return r; }
bool __wrap_f_140cdad50(void *e) { bool r = __real_f_140cdad50(e); static int n; if (r && n++ < 20) f4_log("load: the menu calls this save corrupt: %.120s\n", *(char **)e ? *(char **)e : "?"); return r; }
// the scripts' part of a save (GameVM::LoadGameImpl, 141376bd0): one part that fails makes the game say "The save game is corrupt and cannot be loaded" and go back to the title
typedef uint64_t u_;
void f_141b41ca0(void *); void f_141b41e60(void *); const char *f_141b41fe0(void *);
void __real_f_14270a8f0(void *, void *, int); uint8_t __real_f_141376bd0(void *, void *, uint8_t *);
static volatile int loading_scripts;
void __wrap_f_14270a8f0(void *log, void *msg, int how)   // every message of the script system; its text is made on demand (slot 1)
{
    static int n, early; if ((loading_scripts && early++ < 60) || (how >= 2 && n++ < 60)) { void *s = NULL; f_141b41ca0(&s); (*(void (***)(void *, void *))msg)[1](msg, &s); const char *t = f_141b41fe0(&s); f4_log("scripts (%d): %.220s\n", how, t ? t : ""); f_141b41e60(&s); }
    __real_f_14270a8f0(log, msg, how);
}
uint8_t __wrap_f_141376bd0(void *vm, void *from, uint8_t *fatal) { loading_scripts++; uint8_t r = __real_f_141376bd0(vm, from, fatal); loading_scripts--; f4_log("load: scripts %s%s\n", r ? "read" : "NOT WHOLE", *fatal ? ", FATAL" : ""); return r; }
#define A1 u_ a
#define A2 A1, u_ b
#define A3 A2, u_ c
#define A4 A3, u_ d
#define A5 A4, u_ e
#define A6 A5, u_ f
#define P1 a
#define P2 P1, b
#define P3 P2, c
#define P4 P3, d
#define P5 P4, e
#define P6 P5, f
#define PART(F, N, VALID) uint8_t __real_f_##F(A##N); uint8_t __wrap_f_##F(A##N) { uint8_t *ok = (uint8_t *)(VALID); int was = ok ? *ok : 1; uint8_t r = __real_f_##F(P##N); if (loading_scripts && (!r || (ok && was && !*ok))) f4_log("load: scripts, part %s %s\n", #F, r ? "is not whole" : "FAILED"); return r; }
PART(14146d2a0, 4, d)
PART(1413771f0, 3, c)
PART(1413773f0, 5, e)
PART(141330490, 6, f)
PART(141353d30, 4, d)
PART(141474b60, 6, f)
PART(141326e10, 5, e)
PART(141312e60, 4, d)
PART(1412ea9b0, 6, f)
PART(14147a800, 5, e)
PART(141336ca0, 6, f)
PART(14147fa10, 4, d)
PART(14146c130, 4, d)
PART(1413e70a0, 1, 0)
PART(1412cb710, 4, d)
PART(141340230, 2, 0)
PART(14134a690, 2, 0)
PART(141356070, 2, 0)
